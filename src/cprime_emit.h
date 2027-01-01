// cprime - the byte sink and the module it fills.
//
// The backend is one function surface: cprime_stmt() decides what to emit at the
// point of parse and the encoder writes the bytes; the object writer that turns
// those bytes into a loadable image has no opinion about the language
// (architecture.md, section 6).
//
// A module is a handful of sections, a symbol table keyed by name, and a
// relocation list.  Nothing here allocates outside the arena, and nothing here
// re-walks a function: bytes go down in the order they are selected.

struct CprimeBuf {
  u8* p;
  u64 cap;
  u64 n;
  int overflow;
  CprimeArena* arena;    // where a grown buffer comes from
  u8  zero_only;         // sparse .bss: bytes are known zero, not allocated
};

static int cprime_ci_eq(cstr a, cstr b) {
  for (u64 i = 0;; i++) {
    char x = a[i], y = b[i];
    if (x >= 'A' && x <= 'Z') x = (char)(x + ('a' - 'A'));
    if (y >= 'A' && y <= 'Z') y = (char)(y + ('a' - 'A'));
    if (x != y) return 0;
    if (!x) return 1;
  }
}

static void cprime_buf_init(CprimeBuf* b, CprimeArena* a, u8* mem, u64 cap) {
  b->p = mem;
  b->cap = cap;
  b->n = 0;
  b->overflow = 0;
  b->arena = a;
  b->zero_only = 0;
}

// The sink grows in the arena: a function body can be any length, so it cannot
// have a fixed ceiling and it must never move once a relocation has been
// recorded against it.
static void cprime_buf_grow(CprimeBuf* b) {
  if (!b->arena) { b->overflow = 1; return; }
  if (b->zero_only) {
    // A non-zero emitter reached the sparse BSS buffer.  Materialize its
    // zero-filled prefix now; the arena pages already contain those zeros.
    u64 cap = b->n * 2;
    if (cap < (1u << 20)) cap = 1u << 20;
    u8* mem = (u8*)cprime_alloc(b->arena, cap, 16);
    if (!mem) { b->overflow = 1; return; }
    b->p = mem;
    b->cap = cap;
    b->zero_only = 0;
    return;
  }
  u64 cap = b->cap ? b->cap * 2 : (1u << 20);
  u8* mem = (u8*)cprime_alloc(b->arena, cap, 16);
  if (!mem) { b->overflow = 1; return; }
  for (u64 i = 0; i < b->n; i++) mem[i] = b->p[i];
  b->p = mem;
  b->cap = cap;
}

// The sink is written one machine-code byte at a time by the encoder, and the
// compiler cprime ships from does not inline: G7.1 put this one function at 70
// per-mille of the corpus profile - a call, a prologue and an epilogue per byte
// of code.  The fast path is a bounds test and a store, in place; only a full
// buffer reaches the function.  `b` and `v` are the parameters and neither is a
// field name, so the textual expansion is safe.
static void cprime_emit_byte_slow(CprimeBuf* b, u8 v) {
  cprime_buf_grow(b);
  if (b->n >= b->cap) { b->overflow = 1; return; }
  b->p[b->n++] = v;
}

#define cprime_emit_byte(b, v) \
  ((void)((b)->n < (b)->cap ? (void)((b)->p[(b)->n++] = (u8)(v)) \
                            : cprime_emit_byte_slow((b), (u8)(v))))

static void cprime_emit_bytes(CprimeBuf* b, const void* src, u64 n) {
  const u8* s = (const u8*)src;
  while (n) {
    if (b->n >= b->cap) {
      cprime_buf_grow(b);
      if (b->n >= b->cap) { b->overflow = 1; return; }
    }
    u64 room = b->cap - b->n;
    u64 take = n < room ? n : room;
    for (u64 i = 0; i < take; i++) b->p[b->n + i] = s[i];
    b->n += take;
    s += take;
    n -= take;
  }
}

static void cprime_emit_zeros(CprimeBuf* b, u64 n) {
  if (b->zero_only) {
    b->n += n;
    return;
  }
  while (n) {
    if (b->n >= b->cap) {
      cprime_buf_grow(b);
      if (b->n >= b->cap) { b->overflow = 1; return; }
    }
    u64 room = b->cap - b->n;
    u64 take = n < room ? n : room;
    for (u64 i = 0; i < take; i++) b->p[b->n + i] = 0;
    b->n += take;
    n -= take;
  }
}

static void cprime_emit_u32_slow(CprimeBuf* b, u32 v) {
  cprime_buf_grow(b);
  if (b->n + 4 > b->cap) { b->overflow = 1; return; }
  b->p[b->n] = (u8)v;
  b->p[b->n + 1] = (u8)(v >> 8);
  b->p[b->n + 2] = (u8)(v >> 16);
  b->p[b->n + 3] = (u8)(v >> 24);
  b->n += 4;
}

// A 32-bit field of an instruction is one of the hottest things the encoder
// writes, and every call site passes a constant or a local cast - no side
// effect to repeat - so the four stores are in place and only a full buffer
// reaches the function.
#define cprime_emit_u32(b, v) \
  ((void)((b)->n + 4 <= (b)->cap \
    ? (void)((b)->p[(b)->n] = (u8)(v), \
             (b)->p[(b)->n + 1] = (u8)((v) >> 8), \
             (b)->p[(b)->n + 2] = (u8)((v) >> 16), \
             (b)->p[(b)->n + 3] = (u8)((v) >> 24), \
             (b)->n += 4) \
    : cprime_emit_u32_slow((b), (v))))

static void cprime_patch_u32(CprimeBuf* b, u64 at, u32 v) {
  if (at + 4 > b->n) return;
  b->p[at] = (u8)v;
  b->p[at + 1] = (u8)(v >> 8);
  b->p[at + 2] = (u8)(v >> 16);
  b->p[at + 3] = (u8)(v >> 24);
}

static void cprime_patch_u64(CprimeBuf* b, u64 at, u64 v) {
  if (at + 8 > b->n) return;
  for (u32 i = 0; i < 8; i++) b->p[at + i] = (u8)(v >> (8 * i));
}

// --- relocations -----------------------------------------------------------

enum {
  CPRIME_REL_NONE = 0,
  CPRIME_REL_REL32,     // a 4-byte RIP-relative displacement to a symbol
  CPRIME_REL_REL32_1,   // the REL32 forms used by native x64 COFF objects
  CPRIME_REL_REL32_2,
  CPRIME_REL_REL32_3,
  CPRIME_REL_REL32_4,
  CPRIME_REL_REL32_5,
  CPRIME_REL_ABS64,     // an 8-byte absolute address (needs a base relocation)
  CPRIME_REL_ABS32,     // a 4-byte absolute address
  CPRIME_REL_ADDR32NB,  // a 4-byte image-relative address
  CPRIME_REL_SECREL,    // a 4-byte offset within a section (unused in v1)
  CPRIME_REL_SECTION,   // a COFF section ordinal
  CPRIME_REL_IMPORT     // a 4-byte slot in the import address table
};

struct CprimeReloc {
  u64 at;          // offset inside the section named by `section`
  u32 kind;
  u32 section;     // the section the relocation lives in
  u32 sym;         // index into the module's symbol table
  u32 epoch;       // append epoch; lets defer draining skip old uses
  i64 addend;
};

// A COFF archive is indexed, not unpacked.  A member enters the module only
// when one of its defined external symbols is referenced, matching the
// extraction rule every COFF linker applies to a static library.
struct CprimeArchiveMember {
  const u8* data;
  u64       size;
  u8        loaded;
};

struct CprimeArchiveEntry {
  cstr              name;
  CprimeArchiveMember*  member;
  CprimeArchiveEntry*   next;
};

struct CprimeArchiveFile {
  cstr           path;
  const u8*      data;
  u64            size;
  CprimeArchiveFile* next;
};

// A conservative alias from a native MSVC C++ decorated spelling to the
// spelling cprime uses for the same simple class/namespace member.  Ambiguous
// aliases are retained but never extracted.
struct CprimeArchiveEquiv {
  cstr              name;       // cprime spelling
  cstr              decorated;  // MSVC decorated spelling
  CprimeArchiveMember*  member;
  CprimeArchiveEquiv*   next;
  u8                ambiguous;
};

enum { CPRIME_ARCHIVE_BUCKETS = 4096 };

// --- the module ------------------------------------------------------------

enum {
  CPRIME_SEC_NONE = 0,
  CPRIME_SEC_TEXT,
  CPRIME_SEC_RDATA,
  CPRIME_SEC_DATA,
  CPRIME_SEC_BSS,
  CPRIME_SEC_RSRC,
  CPRIME_SEC_DRECTVE,
  CPRIME_SEC_MAX = 8
};

struct CprimeOutSym {
  const char* name;
  u32         section;     // 0 while undefined
  u64         offset;
  u32         size;
  u8          is_func;
  u8          defined;
  u8          is_global;
  u8          is_weak;
  u8          is_import_ptr; // symbol is the IAT slot (__imp_*), not a call stub
  u32         next;        // the next symbol in this hash bucket (index+1, 0 = end)
  u32         import_dll;  // filled by the linker when the symbol is imported
  u32         import_ord;
  cstr        import_name;
  cstr        import_dll_name;
  CprimeOutSym*   weak_target;  // COFF weak external's default target, when present
  u32         index;       // this symbol's own position in `syms`: its symbol id
  // A *host* address: a symbol the caller of the runtime-code-generation library
  // supplied with `cprime_add_symbol`, so compiled code can call back into the
  // program that is compiling it.  Zero means "no", and the linker then resolves
  // the symbol the way the object writer does - against the image's own sections
  // or against a DLL export.
  u64         ext_addr;
};

struct CprimeObj {
  CprimeArena*   arena;
  CprimeBuf      sec[CPRIME_SEC_MAX];
  u32        nsec;

  u32*       sym_hash;     // bucket -> index+1 of the first symbol
  u32        sym_cap;
  u32        sym_max;      // capacity of syms; it grows, a big program has many
  u32        nsyms;
  CprimeOutSym** syms;

  CprimeReloc*   rel;
  u32        nrel;
  u32        rel_cap;
  u32        rel_epoch;       // increments whenever a relocation is appended

  CprimeArchiveEntry** archive_hash;
  CprimeArchiveEquiv** archive_equiv_hash;
  CprimeArchiveFile*   archive_files;

  u32        entry_sym;    // the symbol the image starts at
  void*      inline_cache; // small frameless bodies keyed by symbol index
  void*      asm_rec;      // CprimeRec while -S records mnemonics; null otherwise
};

static void cprime_obj_init(CprimeObj* o, CprimeArena* a) {
  o->arena = a;
  for (u32 i = 0; i < CPRIME_SEC_MAX; i++) cprime_buf_init(&o->sec[i], a, 0, 0);
  o->sec[CPRIME_SEC_BSS].zero_only = 1;
  o->nsec = CPRIME_SEC_MAX;
  o->sym_cap = 1024;
  o->sym_hash = (u32*)cprime_alloc0(a, o->sym_cap * sizeof(u32), 8);
  o->nsyms = 0;
  o->syms = (CprimeOutSym**)cprime_alloc0(a, 4096 * sizeof(CprimeOutSym*), 8);
  o->sym_max = 4096;
  o->rel = (CprimeReloc*)cprime_alloc(a, 4096 * sizeof(CprimeReloc), 8);
  o->nrel = 0;
  o->rel_cap = 4096;
  o->rel_epoch = 0;
  o->archive_hash = 0;
  o->archive_equiv_hash = 0;
  o->archive_files = 0;
  o->entry_sym = 0;
  o->inline_cache = 0;
  o->asm_rec = 0;
}

static u32 cprime_obj_hash(cstr s) {
  u32 h = 2166136261u;
  for (u64 i = 0; s[i]; i++) { h ^= (u8)s[i]; h *= 16777619u; }
  return h;
}

// Every symbol in the module is found by name, because a call to a function that
// has not been parsed yet is the normal case in a single pass.
static CprimeOutSym* cprime_obj_sym_find_h(CprimeObj* o, cstr name, u32 hash) {
  u32 b = hash & (o->sym_cap - 1);
  for (u32 i = o->sym_hash[b]; i; ) {
    CprimeOutSym* s = o->syms[i - 1];
    if (cprime_eq(s->name, name)) return s;
    i = s->next;
  }
  return 0;
}

static CprimeOutSym* cprime_obj_sym_find(CprimeObj* o, cstr name) {
  return cprime_obj_sym_find_h(o, name, cprime_obj_hash(name));
}

static int cprime_obj_sym_hash_grow(CprimeObj* o, u32 cap) {
  u32* grown = (u32*)cprime_alloc0(o->arena, (u64)cap * sizeof(u32), 8);
  if (!grown) return 0;
  for (u32 b = 0; b < o->sym_cap; b++) {
    u32 i = o->sym_hash[b];
    while (i) {
      CprimeOutSym* s = o->syms[i - 1];
      u32 next = s->next;
      u32 nb = cprime_obj_hash(s->name) & (cap - 1);
      u32* tail = &grown[nb];
      while (*tail) tail = &o->syms[*tail - 1]->next;
      s->next = 0;
      *tail = i;
      i = next;
    }
  }
  o->sym_hash = grown;
  o->sym_cap = cap;
  return 1;
}

static CprimeOutSym* cprime_obj_sym(CprimeObj* o, cstr name) {
  u32 hash = cprime_obj_hash(name);
  u32 b = hash & (o->sym_cap - 1);
  for (u32 i = o->sym_hash[b]; i; ) {
    CprimeOutSym* s = o->syms[i - 1];
    if (cprime_eq(s->name, name)) return s;
    i = s->next;
  }
  // A large program has more symbols than the first guess; the table grows.
  if (o->nsyms >= o->sym_max) {
    u32 cap = o->sym_max * 2;
    CprimeOutSym** grown = (CprimeOutSym**)cprime_alloc0(o->arena, cap * sizeof(CprimeOutSym*), 8);
    if (!grown) return 0;
    for (u32 i = 0; i < o->nsyms; i++) grown[i] = o->syms[i];
    o->syms = grown;
    o->sym_max = cap;
  }
  // Keep the name index below one-half load.  It used to stay at its original
  // 1024 buckets forever while syms grew, so large CL objects paid a long chain
  // walk for every forward symbol reference.
  if ((o->nsyms + 1) * 2 >= o->sym_cap)
    (void)cprime_obj_sym_hash_grow(o, o->sym_cap * 2);
  b = hash & (o->sym_cap - 1);
  CprimeOutSym* s = (CprimeOutSym*)cprime_alloc0(o->arena, sizeof(CprimeOutSym), 8);
  if (!s) return 0;
  // Object symbols own their spelling.  Translation skips a separate parser
  // scratch arena for the emitted object and releases that arena afterwards,
  // so retaining the parser's string pointer here would make the object
  // depend on storage it does not own.
  if (!name) name = "";
  u64 name_len = 0;
  while (name[name_len]) name_len++;
  char* name_keep = (char*)cprime_alloc(o->arena, name_len + 1, 1);
  if (!name_keep) return 0;
  for (u64 i = 0; i <= name_len; i++) name_keep[i] = name[i];
  s->name = name_keep;
  s->section = 0;
  s->offset = 0;
  s->size = 0;
  s->is_func = 0;
  s->defined = 0;
  s->is_global = 1;
  s->is_weak = 0;
  s->is_import_ptr = 0;
  s->next = o->sym_hash[b];
  s->import_dll = 0;
  s->import_ord = 0;
  s->import_name = 0;
  s->import_dll_name = 0;
  s->weak_target = 0;
  o->nsyms++;
  s->index = o->nsyms - 1;
  o->syms[o->nsyms - 1] = s;
  o->sym_hash[b] = o->nsyms;
  return s;
}

// A file-scope symbol from an input object (or a per-object initializer) can
// have the same spelling as one in another object without denoting the same
// entity.  Such symbols enter the output table under a private spelling so a
// relocation can still refer to the exact definition it named.
static CprimeOutSym* cprime_obj_sym_unique(CprimeObj* o, cstr name, u32 serial) {
  if (o->nsyms >= o->sym_max) {
    u32 cap = o->sym_max * 2;
    CprimeOutSym** grown = (CprimeOutSym**)cprime_alloc0(o->arena, cap * sizeof(CprimeOutSym*), 8);
    if (!grown) return 0;
    for (u32 i = 0; i < o->nsyms; i++) grown[i] = o->syms[i];
    o->syms = grown;
    o->sym_max = cap;
  }
  u64 n = cprime_len(name);
  char suffix[32];
  u32 sn = 0;
  suffix[sn++] = '$';
  u32 digits[16];
  u32 nd = 0;
  do { digits[nd++] = serial % 10; serial /= 10; } while (serial);
  while (nd) suffix[sn++] = (char)('0' + digits[--nd]);
  suffix[sn] = 0;
  char* keep = (char*)cprime_alloc(o->arena, n + sn + 1, 1);
  if (!keep) return 0;
  for (u64 i = 0; i < n; i++) keep[i] = name[i];
  for (u32 i = 0; i <= sn; i++) keep[n + i] = suffix[i];
  CprimeOutSym* s = (CprimeOutSym*)cprime_alloc0(o->arena, sizeof(CprimeOutSym), 8);
  if (!s) return 0;
  s->name = keep;
  s->is_global = 0;
  s->index = o->nsyms;
  o->syms[o->nsyms++] = s;
  return s;
}

static void cprime_obj_reloc_add(CprimeObj* o, u64 at, u32 kind, u32 section, u32 sym,
                             i64 addend) {
  if (o->nrel >= o->rel_cap) {
    u32 cap = o->rel_cap * 2;
    CprimeReloc* r = (CprimeReloc*)cprime_alloc(o->arena, cap * sizeof(CprimeReloc), 8);
    if (!r) return;
    for (u32 i = 0; i < o->nrel; i++) r[i] = o->rel[i];
    o->rel = r;
    o->rel_cap = cap;
  }
  CprimeReloc* r = &o->rel[o->nrel++];
  o->rel_epoch++;
  r->at = at;
  r->kind = kind;
  r->section = section;
  r->sym = sym;
  r->epoch = o->rel_epoch;
  r->addend = addend;
}

static u64 cprime_obj_sec_append(CprimeObj* o, u32 section, const void* data, u64 n,
                             u64 align) {
  CprimeBuf* b = &o->sec[section];
  if (!b->p) cprime_buf_init(b, o->arena, 0, 0);
  u64 at = (b->n + (align - 1)) & ~(align - 1);
  while (at + n > b->cap) {
    cprime_buf_grow(b);
    if (b->overflow) return at;
  }
  for (u64 i = b->n; i < at; i++) b->p[i] = 0;
  b->n = at;
  const u8* s = (const u8*)data;
  for (u64 i = 0; i < n; i++) b->p[b->n++] = s[i];
  return at;
}

static u64 cprime_obj_sec_zeros(CprimeObj* o, u32 section, u64 n, u64 align) {
  CprimeBuf* b = &o->sec[section];
  if (section == CPRIME_SEC_BSS && b->zero_only) {
    u64 at = (b->n + (align - 1)) & ~(align - 1);
    b->n = at + n;
    return at;
  }
  if (!b->p) cprime_buf_init(b, o->arena, 0, 0);
  u64 at = (b->n + (align - 1)) & ~(align - 1);
  while (at + n > b->cap) {
    cprime_buf_grow(b);
    if (b->overflow) return at;
  }
  for (u64 i = b->n; i < at + n; i++) b->p[i] = 0;
  b->n = at + n;
  return at;
}

// The byte sink the statement loop writes through.  `cur_section` is where the
// bytes land and `cur_func_start` is the offset of the function being emitted,
// which is what a branch displacement is measured from.
struct CprimeSink {
  CprimeObj* obj;
  u32    section;
  u64    func_start;
};
