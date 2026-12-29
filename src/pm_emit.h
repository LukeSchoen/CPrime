// cprime - the byte sink and the module it fills.
//
// The backend is one function surface: pm_stmt() decides what to emit at the
// point of parse and the encoder writes the bytes; the object writer that turns
// those bytes into a loadable image has no opinion about the language
// (architecture.md, section 6).
//
// A module is a handful of sections, a symbol table keyed by name, and a
// relocation list.  Nothing here allocates outside the arena, and nothing here
// re-walks a function: bytes go down in the order they are selected.

struct PmBuf {
  u8* p;
  u64 cap;
  u64 n;
  int overflow;
  PmArena* arena;    // where a grown buffer comes from
};

static int pm_ci_eq(cstr a, cstr b) {
  for (u64 i = 0;; i++) {
    char x = a[i], y = b[i];
    if (x >= 'A' && x <= 'Z') x = (char)(x + ('a' - 'A'));
    if (y >= 'A' && y <= 'Z') y = (char)(y + ('a' - 'A'));
    if (x != y) return 0;
    if (!x) return 1;
  }
}

static void pm_buf_init(PmBuf* b, PmArena* a, u8* mem, u64 cap) {
  b->p = mem;
  b->cap = cap;
  b->n = 0;
  b->overflow = 0;
  b->arena = a;
}

// The sink grows in the arena: a function body can be any length, so it cannot
// have a fixed ceiling and it must never move once a relocation has been
// recorded against it.
static void pm_buf_grow(PmBuf* b) {
  if (!b->arena) { b->overflow = 1; return; }
  u64 cap = b->cap ? b->cap * 2 : (1u << 20);
  u8* mem = (u8*)pm_alloc(b->arena, cap, 16);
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
static void pm_emit_byte_slow(PmBuf* b, u8 v) {
  pm_buf_grow(b);
  if (b->n >= b->cap) { b->overflow = 1; return; }
  b->p[b->n++] = v;
}

#define pm_emit_byte(b, v) \
  ((void)((b)->n < (b)->cap ? (void)((b)->p[(b)->n++] = (u8)(v)) \
                            : pm_emit_byte_slow((b), (u8)(v))))

static void pm_emit_bytes(PmBuf* b, const void* src, u64 n) {
  const u8* s = (const u8*)src;
  while (n) {
    if (b->n >= b->cap) {
      pm_buf_grow(b);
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

static void pm_emit_zeros(PmBuf* b, u64 n) {
  while (n) {
    if (b->n >= b->cap) {
      pm_buf_grow(b);
      if (b->n >= b->cap) { b->overflow = 1; return; }
    }
    u64 room = b->cap - b->n;
    u64 take = n < room ? n : room;
    for (u64 i = 0; i < take; i++) b->p[b->n + i] = 0;
    b->n += take;
    n -= take;
  }
}

static void pm_emit_u32_slow(PmBuf* b, u32 v) {
  pm_buf_grow(b);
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
#define pm_emit_u32(b, v) \
  ((void)((b)->n + 4 <= (b)->cap \
    ? (void)((b)->p[(b)->n] = (u8)(v), \
             (b)->p[(b)->n + 1] = (u8)((v) >> 8), \
             (b)->p[(b)->n + 2] = (u8)((v) >> 16), \
             (b)->p[(b)->n + 3] = (u8)((v) >> 24), \
             (b)->n += 4) \
    : pm_emit_u32_slow((b), (v))))

static void pm_patch_u32(PmBuf* b, u64 at, u32 v) {
  if (at + 4 > b->n) return;
  b->p[at] = (u8)v;
  b->p[at + 1] = (u8)(v >> 8);
  b->p[at + 2] = (u8)(v >> 16);
  b->p[at + 3] = (u8)(v >> 24);
}

static void pm_patch_u64(PmBuf* b, u64 at, u64 v) {
  if (at + 8 > b->n) return;
  for (u32 i = 0; i < 8; i++) b->p[at + i] = (u8)(v >> (8 * i));
}

// --- relocations -----------------------------------------------------------

enum {
  PM_REL_NONE = 0,
  PM_REL_REL32,     // a 4-byte RIP-relative displacement to a symbol
  PM_REL_REL32_1,   // the REL32 forms used by native x64 COFF objects
  PM_REL_REL32_2,
  PM_REL_REL32_3,
  PM_REL_REL32_4,
  PM_REL_REL32_5,
  PM_REL_ABS64,     // an 8-byte absolute address (needs a base relocation)
  PM_REL_ABS32,     // a 4-byte absolute address
  PM_REL_ADDR32NB,  // a 4-byte image-relative address
  PM_REL_SECREL,    // a 4-byte offset within a section (unused in v1)
  PM_REL_SECTION,   // a COFF section ordinal
  PM_REL_IMPORT     // a 4-byte slot in the import address table
};

struct PmReloc {
  u64 at;          // offset inside the section named by `section`
  u32 kind;
  u32 section;     // the section the relocation lives in
  u32 sym;         // index into the module's symbol table
  i64 addend;
};

// A COFF archive is indexed, not unpacked.  A member enters the module only
// when one of its defined external symbols is referenced, matching the
// extraction rule every COFF linker applies to a static library.
struct PmArchiveMember {
  const u8* data;
  u64       size;
  u8        loaded;
};

struct PmArchiveEntry {
  cstr              name;
  PmArchiveMember*  member;
  PmArchiveEntry*   next;
};

struct PmArchiveFile {
  cstr           path;
  const u8*      data;
  u64            size;
  PmArchiveFile* next;
};

// A conservative alias from a native MSVC C++ decorated spelling to the
// spelling cprime uses for the same simple class/namespace member.  Ambiguous
// aliases are retained but never extracted.
struct PmArchiveEquiv {
  cstr              name;       // cprime spelling
  cstr              decorated;  // MSVC decorated spelling
  PmArchiveMember*  member;
  PmArchiveEquiv*   next;
  u8                ambiguous;
};

enum { PM_ARCHIVE_BUCKETS = 4096 };

// --- the module ------------------------------------------------------------

enum {
  PM_SEC_NONE = 0,
  PM_SEC_TEXT,
  PM_SEC_RDATA,
  PM_SEC_DATA,
  PM_SEC_BSS,
  PM_SEC_RSRC,
  PM_SEC_DRECTVE,
  PM_SEC_MAX = 8
};

struct PmOutSym {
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
  PmOutSym*   weak_target;  // COFF weak external's default target, when present
  u32         index;       // this symbol's own position in `syms`: its symbol id
  // A *host* address: a symbol the caller of the runtime-code-generation library
  // supplied with `cprime_add_symbol`, so compiled code can call back into the
  // program that is compiling it.  Zero means "no", and the linker then resolves
  // the symbol the way the object writer does - against the image's own sections
  // or against a DLL export.
  u64         ext_addr;
};

struct PmObj {
  PmArena*   arena;
  PmBuf      sec[PM_SEC_MAX];
  u32        nsec;

  u32*       sym_hash;     // bucket -> index+1 of the first symbol
  u32        sym_cap;
  u32        sym_max;      // capacity of syms; it grows, a big program has many
  u32        nsyms;
  PmOutSym** syms;

  PmReloc*   rel;
  u32        nrel;
  u32        rel_cap;

  PmArchiveEntry** archive_hash;
  PmArchiveEquiv** archive_equiv_hash;
  PmArchiveFile*   archive_files;

  u32        entry_sym;    // the symbol the image starts at
  void*      inline_cache; // small frameless bodies keyed by symbol index
  void*      asm_rec;      // PmRec while -S records mnemonics; null otherwise
};

static void pm_obj_init(PmObj* o, PmArena* a) {
  o->arena = a;
  for (u32 i = 0; i < PM_SEC_MAX; i++) pm_buf_init(&o->sec[i], a, 0, 0);
  o->nsec = PM_SEC_MAX;
  o->sym_cap = 1024;
  o->sym_hash = (u32*)pm_alloc0(a, o->sym_cap * sizeof(u32), 8);
  o->nsyms = 0;
  o->syms = (PmOutSym**)pm_alloc0(a, 4096 * sizeof(PmOutSym*), 8);
  o->sym_max = 4096;
  o->rel = (PmReloc*)pm_alloc(a, 4096 * sizeof(PmReloc), 8);
  o->nrel = 0;
  o->rel_cap = 4096;
  o->archive_hash = 0;
  o->archive_equiv_hash = 0;
  o->archive_files = 0;
  o->entry_sym = 0;
  o->inline_cache = 0;
  o->asm_rec = 0;
}

static u32 pm_obj_hash(cstr s) {
  u32 h = 2166136261u;
  for (u64 i = 0; s[i]; i++) { h ^= (u8)s[i]; h *= 16777619u; }
  return h;
}

// Every symbol in the module is found by name, because a call to a function that
// has not been parsed yet is the normal case in a single pass.
static PmOutSym* pm_obj_sym_find(PmObj* o, cstr name) {
  u32 b = pm_obj_hash(name) & (o->sym_cap - 1);
  for (u32 i = o->sym_hash[b]; i; ) {
    PmOutSym* s = o->syms[i - 1];
    if (pm_eq(s->name, name)) return s;
    i = s->next;
  }
  return 0;
}

static PmOutSym* pm_obj_sym(PmObj* o, cstr name) {
  u32 b = pm_obj_hash(name) & (o->sym_cap - 1);
  for (u32 i = o->sym_hash[b]; i; ) {
    PmOutSym* s = o->syms[i - 1];
    if (pm_eq(s->name, name)) return s;
    i = s->next;
  }
  // A large program has more symbols than the first guess; the table grows.
  if (o->nsyms >= o->sym_max) {
    u32 cap = o->sym_max * 2;
    PmOutSym** grown = (PmOutSym**)pm_alloc0(o->arena, cap * sizeof(PmOutSym*), 8);
    if (!grown) return 0;
    for (u32 i = 0; i < o->nsyms; i++) grown[i] = o->syms[i];
    o->syms = grown;
    o->sym_max = cap;
  }
  PmOutSym* s = (PmOutSym*)pm_alloc0(o->arena, sizeof(PmOutSym), 8);
  s->name = name;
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
static PmOutSym* pm_obj_sym_unique(PmObj* o, cstr name, u32 serial) {
  if (o->nsyms >= o->sym_max) {
    u32 cap = o->sym_max * 2;
    PmOutSym** grown = (PmOutSym**)pm_alloc0(o->arena, cap * sizeof(PmOutSym*), 8);
    if (!grown) return 0;
    for (u32 i = 0; i < o->nsyms; i++) grown[i] = o->syms[i];
    o->syms = grown;
    o->sym_max = cap;
  }
  u64 n = pm_len(name);
  char suffix[32];
  u32 sn = 0;
  suffix[sn++] = '$';
  u32 digits[16];
  u32 nd = 0;
  do { digits[nd++] = serial % 10; serial /= 10; } while (serial);
  while (nd) suffix[sn++] = (char)('0' + digits[--nd]);
  suffix[sn] = 0;
  char* keep = (char*)pm_alloc(o->arena, n + sn + 1, 1);
  if (!keep) return 0;
  for (u64 i = 0; i < n; i++) keep[i] = name[i];
  for (u32 i = 0; i <= sn; i++) keep[n + i] = suffix[i];
  PmOutSym* s = (PmOutSym*)pm_alloc0(o->arena, sizeof(PmOutSym), 8);
  if (!s) return 0;
  s->name = keep;
  s->is_global = 0;
  s->index = o->nsyms;
  o->syms[o->nsyms++] = s;
  return s;
}

static void pm_obj_reloc_add(PmObj* o, u64 at, u32 kind, u32 section, u32 sym,
                             i64 addend) {
  if (o->nrel >= o->rel_cap) {
    u32 cap = o->rel_cap * 2;
    PmReloc* r = (PmReloc*)pm_alloc(o->arena, cap * sizeof(PmReloc), 8);
    if (!r) return;
    for (u32 i = 0; i < o->nrel; i++) r[i] = o->rel[i];
    o->rel = r;
    o->rel_cap = cap;
  }
  PmReloc* r = &o->rel[o->nrel++];
  r->at = at;
  r->kind = kind;
  r->section = section;
  r->sym = sym;
  r->addend = addend;
}

static u64 pm_obj_sec_append(PmObj* o, u32 section, const void* data, u64 n,
                             u64 align) {
  PmBuf* b = &o->sec[section];
  if (!b->p) pm_buf_init(b, o->arena, 0, 0);
  u64 at = (b->n + (align - 1)) & ~(align - 1);
  while (at + n > b->cap) {
    pm_buf_grow(b);
    if (b->overflow) return at;
  }
  for (u64 i = b->n; i < at; i++) b->p[i] = 0;
  b->n = at;
  const u8* s = (const u8*)data;
  for (u64 i = 0; i < n; i++) b->p[b->n++] = s[i];
  return at;
}

static u64 pm_obj_sec_zeros(PmObj* o, u32 section, u64 n, u64 align) {
  PmBuf* b = &o->sec[section];
  if (!b->p) pm_buf_init(b, o->arena, 0, 0);
  u64 at = (b->n + (align - 1)) & ~(align - 1);
  while (at + n > b->cap) {
    pm_buf_grow(b);
    if (b->overflow) return at;
  }
  for (u64 i = b->n; i < at + n; i++) b->p[i] = 0;
  b->n = at + n;
  return at;
}

// The byte sink the statement loop writes through.  `cur_section` is where the
// bytes land and `cur_func_start` is the offset of the function being emitted,
// which is what a branch displacement is measured from.
struct PmSink {
  PmObj* obj;
  u32    section;
  u64    func_start;
};
