// cprime - reading the object containers build-project passes to the compiler.
//
// The compiler writes one normalized module.  This file turns native x64 COFF
// objects, COFF archives, and short import objects into that same module, so
// the final image path does not need a format-specific branch for each input.

struct CprimeCoffLoad {
  CprimeObj*  obj;
  CprimeArena* arena;
  cstr    path;
  u32     serial;
  cstr    err;
};

static u16 cprime_co_le16(const u8* p) { return (u16)((u16)p[0] | ((u16)p[1] << 8)); }
static u32 cprime_co_le32(const u8* p) {
  return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24);
}
static u64 cprime_co_le64(const u8* p) {
  return (u64)cprime_co_le32(p) | ((u64)cprime_co_le32(p + 4) << 32);
}
static i64 cprime_co_le_i64(const u8* p) { return (i64)cprime_co_le64(p); }

static int cprime_coff_slice_ok(u64 len, u64 at, u64 n) {
  return at <= len && n <= len - at;
}

static cstr cprime_coff_keep(CprimeArena* a, const u8* p, u64 n) {
  // A long COFF symbol name is passed as the *rest* of the string table, not
  // just its own bytes.  Allocating `n` for every such symbol retained the
  // whole tail once per symbol: a 200 KB object with a thousand long names
  // consumed tens of megabytes before any relocation was read, and merging
  // the CL graph exhausted the arena.  Find the terminator first so each
  // symbol retains only its own spelling.
  u64 end = 0;
  while (end < n && p[end]) end++;
  char* s = (char*)cprime_alloc(a, end + 1, 1);
  if (!s) return 0;
  for (u64 i = 0; i < end; i++) s[i] = (char)p[i];
  s[end] = 0;
  return s;
}

static int cprime_path_has_ext_ci(cstr path, cstr ext) {
  u64 n = cprime_len(path), m = cprime_len(ext);
  return n >= m && cprime_ci_eq(path + n - m, ext);
}

static int cprime_coff_is_archive(const u8* p, u64 n) {
  return n >= 8 && p[0] == '!' && p[1] == '<' && p[2] == 'a' &&
         p[3] == 'r' && p[4] == 'c' && p[5] == 'h' && p[6] == '>' &&
         p[7] == '\n';
}

static u32 cprime_coff_sec_align(u32 chars) {
  u32 code = (chars >> 20) & 15;
  if (code == 0 || code == 15) return 1;
  return 1u << (code - 1);
}

static int cprime_coff_name_has(cstr name, cstr stem, u64 stem_len) {
  for (u64 i = 0; i < stem_len; i++) if (name[i] != stem[i]) return 0;
  char c = name[stem_len];
  return c == 0 || c == '$';
}

static u32 cprime_coff_map_section(cstr name, u32 chars) {
  if (cprime_coff_name_has(name, ".rsrc", 5)) return CPRIME_SEC_RSRC;
  if (cprime_coff_name_has(name, ".text", 5)) return CPRIME_SEC_TEXT;
  if (cprime_coff_name_has(name, ".rdata", 6) || cprime_coff_name_has(name, ".pdata", 6) ||
      cprime_coff_name_has(name, ".xdata", 6) || cprime_coff_name_has(name, ".CRT", 4)) {
    return CPRIME_SEC_RDATA;
  }
  if (cprime_coff_name_has(name, ".data", 5) || cprime_coff_name_has(name, ".tls", 4)) {
    return CPRIME_SEC_DATA;
  }
  if (cprime_coff_name_has(name, ".bss", 4)) return CPRIME_SEC_BSS;
  if (cprime_coff_name_has(name, ".drectve", 8)) return CPRIME_SEC_DRECTVE;
  if (cprime_coff_name_has(name, ".debug", 6)) {
    return CPRIME_SEC_NONE;
  }
  if (chars & 0x20) return CPRIME_SEC_TEXT;
  if (chars & 0x80) return CPRIME_SEC_BSS;
  if (chars & 0x40) return (chars & 0x80000000u) ? CPRIME_SEC_DATA : CPRIME_SEC_RDATA;
  return CPRIME_SEC_DATA;
}

static cstr cprime_coff_section_name(CprimeArena* a, const u8* file, u64 flen,
                                 const u8* sh, u64 str_at, u64 str_len) {
  u8 raw[9];
  for (u32 i = 0; i < 8; i++) raw[i] = sh[i];
  raw[8] = 0;
  if (raw[0] == '/' && raw[1] >= '0' && raw[1] <= '9') {
    u32 off = 0;
    for (u32 i = 1; raw[i] >= '0' && raw[i] <= '9'; i++) off = off * 10 + raw[i] - '0';
    if (off < str_len && cprime_coff_slice_ok(flen, str_at + off, 1)) {
      return cprime_coff_keep(a, file + str_at + off, str_len - off);
    }
  }
  return cprime_coff_keep(a, raw, 8);
}

static CprimeOutSym* cprime_coff_global(CprimeObj* o, cstr name) {
  CprimeOutSym* s = cprime_obj_sym(o, name);
  if (s) s->is_global = 1;
  return s;
}

static CprimeOutSym* cprime_coff_defined(CprimeCoffLoad* l, cstr name, u32 storage,
                                 u32 section, u64 off, u8 is_func) {
  CprimeObj* o = l->obj;
  int special = cprime_eq(name, "__cprime_init") || cprime_eq(name, "__cprime_fini");
  CprimeOutSym* s = 0;
  // COFF STATIC (3) and LABEL (6) symbols are local to their object.  MSVC
  // emits switch jump-table targets as `$LN...` LABEL symbols, so letting
  // those enter the global name table merges unrelated functions' labels and
  // redirects their jump tables into unrelated code.
  if (storage == 3 || storage == 6 || special || !name[0]) {
    s = cprime_obj_sym_unique(o, name[0] ? name : "coff$local", ++l->serial);
  } else {
    s = cprime_coff_global(o, name);
    if (s && s->defined && !s->is_weak && !special) return s;
  }
  if (!s) return 0;
  s->section = section;
  s->offset = off;
  s->defined = 1;
  s->is_func = is_func;
  s->is_weak = 0;
  s->weak_target = 0;
  return s;
}

static CprimeOutSym* cprime_coff_undefined(CprimeCoffLoad* l, cstr name, u32 storage) {
  if (storage == 3 || storage == 6)
    return cprime_obj_sym_unique(l->obj, name, ++l->serial);
  return cprime_coff_global(l->obj, name);
}

static CprimeOutSym* cprime_coff_import(CprimeCoffLoad* l, cstr symbol, cstr import_name,
                                cstr dll) {
  CprimeObj* o = l->obj;
  CprimeOutSym* s = cprime_obj_sym(o, symbol);
  if (!s) return 0;
  if (!s->defined) {
    s->defined = 1;
    s->section = CPRIME_SEC_MAX;
    s->offset = 0;
  }
  s->import_dll_name = dll;
  s->import_name = import_name;
  s->is_import_ptr = (u8)(cprime_coff_name_has(symbol, "__imp_", 6) ? 1 : 0);
  s->is_global = 1;
  return s;
}

static int cprime_coff_short_import(CprimeCoffLoad* l, const u8* p, u64 n) {
  if (n < 20 || cprime_co_le16(p) != 0 || cprime_co_le16(p + 2) != 0xFFFF) return 0;
  u32 size = cprime_co_le32(p + 12);
  u32 type = cprime_co_le16(p + 18) & 3;
  if (size > n - 20) return 0;
  // An MSVC short import member stores the symbol first and the DLL name
  // second: `symbol\0DLL\0`.  Reading those in the other order made every
  // OpenGL import look like a symbol named "OPENGL32.dll" and left the real
  // entry points unresolved at link time.
  if (size < 2) return 0;
  cstr symbol = cprime_coff_keep(l->arena, p + 20, size);
  if (!symbol) { l->err = "out of memory while reading an import library"; return -1; }
  u64 sn = cprime_len(symbol);
  if (sn + 1 >= size) return 0;
  cstr dll = cprime_coff_keep(l->arena, p + 20 + sn + 1, size - sn - 1);
  if (!dll) { l->err = "out of memory while reading an import library"; return -1; }
  u64 dn = cprime_len(dll);
  if (dn + 1 > size - sn - 1) return 0;
  cstr imported = symbol;
  int already_imp = cprime_coff_name_has(symbol, "__imp_", 6);
  if (already_imp) imported = symbol + 6;
  u64 data_at = 20 + sn + 1 + dn + 1;
  if (type == 2 && data_at <= n) {
    u64 data_len = n - data_at;
    u64 at = cprime_obj_sec_append(l->obj, CPRIME_SEC_DATA, p + data_at, data_len, 16);
    CprimeOutSym* s = cprime_coff_defined(l, symbol, 2, CPRIME_SEC_DATA, at, 0);
    if (!s) return -1;
  } else if (!cprime_coff_import(l, symbol, imported, dll)) {
    return -1;
  }
  // The linker-member map of an MSVC import library is what names
  // __imp_Foo; the member payload itself carries only Foo.  Once this member
  // is extracted, expose both spellings so direct calls and IAT references
  // resolve to the same imported DLL entry.
  if (!already_imp) {
    u64 pl = 6 + sn;
    char* imp = (char*)cprime_alloc(l->arena, pl + 1, 1);
    if (!imp) { l->err = "out of memory while reading an import library"; return -1; }
    for (u32 i = 0; i < 6; i++) imp[i] = "__imp_"[i];
    for (u64 i = 0; i <= sn; i++) imp[6 + i] = symbol[i];
    if (!cprime_coff_import(l, imp, imported, dll)) return -1;
  }
  return 1;
}

static int cprime_obj_load_coff(CprimeCoffLoad* l, const u8* p, u64 n) {
  if (n < 20 || cprime_co_le16(p) != 0x8664) return 0;
  u32 nsec = cprime_co_le16(p + 2);
  u32 sym_at = cprime_co_le32(p + 8);
  u32 nsym = cprime_co_le32(p + 12);
  u64 sh_at = 20;
  if (!cprime_coff_slice_ok(n, sh_at, (u64)nsec * 40)) {
    l->err = "truncated COFF section table";
    return -1;
  }
  u64 str_at = sym_at;
  u64 str_len = 0;
  if (sym_at && cprime_coff_slice_ok(n, sym_at, (u64)nsym * 18 + 4)) {
    str_at = (u64)sym_at + (u64)nsym * 18;
    str_len = cprime_co_le32(p + str_at);
    if (str_len < 4 || !cprime_coff_slice_ok(n, str_at, str_len)) str_len = 0;
  }

  u32* smap = (u32*)cprime_alloc0(l->arena, (nsec + 1) * sizeof(u32), 8);
  u64* sbase = (u64*)cprime_alloc0(l->arena, (nsec + 1) * sizeof(u64), 8);
  u64* ssize = (u64*)cprime_alloc0(l->arena, (nsec + 1) * sizeof(u64), 8);
  u32* schars = (u32*)cprime_alloc0(l->arena, (nsec + 1) * sizeof(u32), 8);
  if (!smap || !sbase || !ssize || !schars) {
    l->err = "out of memory while reading a COFF object";
    return -1;
  }

  for (u32 i = 1; i <= nsec; i++) {
    const u8* sh = p + sh_at + (u64)(i - 1) * 40;
    cstr name = cprime_coff_section_name(l->arena, p, n, sh, str_at, str_len);
    if (!name) { l->err = "out of memory while reading a section name"; return -1; }
    u32 chars = cprime_co_le32(sh + 36);
    u32 raw_len = cprime_co_le32(sh + 16);
    u32 raw_at = cprime_co_le32(sh + 20);
    u32 virtual_len = cprime_co_le32(sh + 8);
    u32 mapped = cprime_coff_map_section(name, chars);
    int is_bss = mapped == CPRIME_SEC_BSS;
    schars[i] = chars;
    // In a COFF object a BSS section has no file bytes: SizeOfRawData is its
    // logical extent and PointerToRawData is zero.  Treating it like a normal
    // raw section copied the object header into the linked `.bss`; ignoring its
    // extent altogether collided every following global.
    if (!mapped || (!is_bss && raw_len
                    && !cprime_coff_slice_ok(n, raw_at, raw_len))) continue;
    u64 align = cprime_coff_sec_align(chars);
    CprimeBuf* out = &l->obj->sec[mapped];
    u64 at = (out->n + align - 1) & ~(align - 1);
    sbase[i] = at;
    smap[i] = mapped;
    if (is_bss) {
      u64 extent = raw_len > virtual_len ? raw_len : virtual_len;
      cprime_obj_sec_zeros(l->obj, mapped, extent ? extent : 1, align);
      ssize[i] = extent;
    } else if (raw_len) {
      cprime_obj_sec_append(l->obj, mapped, p + raw_at, raw_len, align);
      if (virtual_len > raw_len) cprime_obj_sec_zeros(l->obj, mapped, virtual_len - raw_len, 1);
      ssize[i] = virtual_len > raw_len ? virtual_len : raw_len;
    } else {
      cprime_obj_sec_zeros(l->obj, mapped, virtual_len ? virtual_len : 1, align);
      ssize[i] = virtual_len;
    }
    if (l->obj->sec[mapped].overflow) {
      l->err = "out of memory while copying a COFF section";
      return -1;
    }
  }

  CprimeOutSym** sy = (CprimeOutSym**)cprime_alloc0(l->arena, (u64)nsym * sizeof(CprimeOutSym*), 8);
  if (nsym && !sy) { l->err = "out of memory while reading COFF symbols"; return -1; }
  CprimeOutSym** weak_syms = (CprimeOutSym**)cprime_alloc0(
      l->arena, (u64)nsym * sizeof(CprimeOutSym*), 8);
  u32* weak_tags = (u32*)cprime_alloc0(l->arena, (u64)nsym * sizeof(u32), 8);
  if (nsym && (!weak_syms || !weak_tags)) {
    l->err = "out of memory while reading COFF weak symbols";
    return -1;
  }
  for (u32 i = 0; i < nsym; ) {
    const u8* sp = p + sym_at + (u64)i * 18;
    cstr name = 0;
    if (cprime_co_le32(sp) == 0) {
      u32 off = cprime_co_le32(sp + 4);
      if (off && off < str_len) name = cprime_coff_keep(l->arena, p + str_at + off, str_len - off);
    } else {
      name = cprime_coff_keep(l->arena, sp, 8);
    }
    if (!name) name = "";
    short secno = (short)cprime_co_le16(sp + 12);
    u32 value = cprime_co_le32(sp + 8);
    u32 storage = sp[16];
    u32 aux = sp[17];
    u8 is_func = (cprime_co_le16(sp + 14) & 0x20) ? 1 : 0;
    CprimeOutSym* out = 0;
    if (secno > 0 && (u32)secno <= nsec && smap[secno]) {
      out = cprime_coff_defined(l, name, storage, smap[secno], sbase[secno] + value, is_func);
      if (out && is_func && aux
          && cprime_coff_slice_ok(n, sym_at + (u64)(i + 1) * 18, 18))
        out->size = cprime_co_le32(sp + 18 + 4);  // function TotalSize
    } else if (secno == -1) {
      out = cprime_coff_defined(l, name, storage, CPRIME_SEC_MAX, value, is_func);
    } else if (secno == 0 && storage == 2 && value) {
      u64 at = cprime_obj_sec_zeros(l->obj, CPRIME_SEC_BSS, value, 8);
      out = cprime_coff_defined(l, name, storage, CPRIME_SEC_BSS, at, 0);
    } else if (secno == 0) {
      out = cprime_coff_undefined(l, name, storage);
      // IMAGE_SYM_CLASS_WEAK_EXTERNAL: its first auxiliary record names the
      // default definition by 1-based symbol-table index.  Keep that relation
      // so the linker can follow it to the companion deleting destructor or
      // inline variant without confusing it with a real missing external.
      if (out && storage == 105 && aux) {
        out->is_weak = 1;
        weak_syms[i] = out;
        weak_tags[i] = cprime_co_le32(sp + 18);
      }
    }
    sy[i] = out;
    i += 1 + aux;
  }
  for (u32 i = 0; i < nsym; i++) {
    if (!weak_syms[i]) continue;
    u32 tag = weak_tags[i];
    if (!tag || tag > nsym || !sy[tag - 1] || sy[tag - 1] == weak_syms[i])
      continue;
    weak_syms[i]->weak_target = sy[tag - 1];
  }

  for (u32 s = 1; s <= nsec; s++) {
    if (!smap[s]) continue;
    const u8* sh = p + sh_at + (u64)(s - 1) * 40;
    u32 rel_at = cprime_co_le32(sh + 24);
    u32 nrel = cprime_co_le16(sh + 32);
    if (!nrel) continue;
    if (!cprime_coff_slice_ok(n, rel_at, (u64)nrel * 10)) {
      l->err = "truncated COFF relocation table";
      return -1;
    }
    for (u32 i = 0; i < nrel; i++) {
      const u8* rp = p + rel_at + (u64)i * 10;
      u32 va = cprime_co_le32(rp);
      u32 si = cprime_co_le32(rp + 4);
      u16 type = cprime_co_le16(rp + 8);
      if (si >= nsym || !sy[si]) continue;
      u64 at = sbase[s] + va;
      CprimeBuf* b = &l->obj->sec[smap[s]];
      u32 kind = CPRIME_REL_NONE;
      i64 addend = 0;
      if (type == 0x0001) {
        kind = CPRIME_REL_ABS64;
        if (cprime_coff_slice_ok(b->n, at, 8)) addend = cprime_co_le_i64(b->p + at);
      } else if (type >= 0x0004 && type <= 0x0009) {
        kind = type == 4 ? CPRIME_REL_REL32 : CPRIME_REL_REL32_1 + (type - 5);
        if (cprime_coff_slice_ok(b->n, at, 4)) {
          addend = (i64)(i32)cprime_co_le32(b->p + at) - 4 - (i64)(type - 4);
        }
      } else if (type == 0x0002) {
        kind = CPRIME_REL_ABS32;
        if (cprime_coff_slice_ok(b->n, at, 4)) addend = (i64)(i32)cprime_co_le32(b->p + at);
      } else if (type == 0x0003) {
        kind = CPRIME_REL_ADDR32NB;
        if (cprime_coff_slice_ok(b->n, at, 4)) addend = (i64)(i32)cprime_co_le32(b->p + at);
      } else if (type == 0x000A) {
        kind = CPRIME_REL_SECTION;
        if (cprime_coff_slice_ok(b->n, at, 2)) addend = (i64)cprime_co_le16(b->p + at);
      } else if (type == 0x000B || type == 0x000C) {
        kind = CPRIME_REL_SECREL;
        if (cprime_coff_slice_ok(b->n, at, 4)) addend = (i64)(i32)cprime_co_le32(b->p + at);
      }
      if (kind != CPRIME_REL_NONE) {
        cprime_obj_reloc_add(l->obj, at, kind, smap[s], sy[si]->index, addend);
      }
    }
  }
  return 1;
}

static int cprime_obj_load_archive(CprimeCoffLoad* l, const u8* p, u64 n);

static int cprime_obj_load_input(CprimeCoffLoad* l, const u8* p, u64 n) {
  if (cprime_coff_is_archive(p, n)) return cprime_obj_load_archive(l, p, n);
  if (n >= 20 && cprime_co_le16(p) == 0 && cprime_co_le16(p + 2) == 0xFFFF) {
    int got = cprime_coff_short_import(l, p, n);
    if (got < 0) return -1;
    if (got > 0) return 1;
  }
  int got = cprime_obj_load_coff(l, p, n);
  if (got < 0) return -1;
  if (!got) l->err = "the input is not an x64 COFF object or archive";
  return got;
}

static int cprime_obj_load_archive(CprimeCoffLoad* l, const u8* p, u64 n) {
  u64 at = 8;
  while (at + 60 <= n) {
    const u8* h = p + at;
    if (h[58] != '`' || h[59] != '\n') {
      l->err = "malformed COFF archive member header";
      return -1;
    }
    u64 size = 0;
    for (u32 i = 48; i < 58; i++) {
      if (h[i] == ' ') break;
      if (h[i] < '0' || h[i] > '9') {
        l->err = "malformed COFF archive member size";
        return -1;
      }
      size = size * 10 + (u64)(h[i] - '0');
    }
    u64 data_at = at + 60;
    if (!cprime_coff_slice_ok(n, data_at, size)) {
      l->err = "truncated COFF archive member";
      return -1;
    }
    int special = h[0] == '/' && ((h[1] == ' ' && h[2] == ' ') ||
                                  (h[1] == '/' && h[2] == ' '));
    if (!special && size) {
      int got = cprime_obj_load_input(l, p + data_at, size);
      if (got < 0) return -1;
    }
    at = data_at + size;
    if (at & 1) at++;
  }
  return 1;
}

static CprimeArchiveEntry* cprime_archive_lookup(CprimeObj* o, cstr name) {
  if (!o->archive_hash) return 0;
  u32 b = cprime_obj_hash(name) & (CPRIME_ARCHIVE_BUCKETS - 1);
  for (CprimeArchiveEntry* e = o->archive_hash[b]; e; e = e->next)
    if (cprime_eq(e->name, name)) return e;
  return 0;
}

// Conservative translation of a simple MSVC C++ function symbol to cprime's
// assembler spelling.  MSVC writes member names innermost-first
// (`?QueryData@CVImage@@...`), while cprime writes the class path
// (`CVImage$QueryData`).  Templates, operators other than ctor/dtor, and data
// symbols are deliberately left alone; callers require a unique decorated
// definition for the mapped spelling.
static int cprime_msvc_cpp_plain(cstr decorated, char* out, u32 cap) {
  if (!decorated || decorated[0] != '?' || !out || cap < 2) return 0;
  const char* p = decorated + 1;
  int special = 0;
  if (*p == '?') {
    p++;
    if (*p == '0') special = 1;
    else if (*p == '1') special = 2;
    else return 0;
    p++;
  }
  const char* part[16];
  u32 plen[16], nparts = 0;
  for (;;) {
    if (p[0] == '@' && p[1] == '@') { p += 2; break; }
    const char* q = p;
    while (*q && *q != '@') q++;
    if (q == p || nparts >= 16) return 0;
    for (const char* z = p; z < q; z++)
      if (*z == '$' || *z == '?' || *z == '<' || *z == '>') return 0;
    part[nparts] = p;
    plen[nparts] = (u32)(q - p);
    nparts++;
    if (*q != '@') return 0;
    p = q + 1;
    if (*p == '@') { p++; break; }
  }
  if (!nparts || !*p) return 0;
  // Functions (free, member, static, constructor, destructor) begin their
  // signature encoding with one of these; static-data encodings do not.
  char sig = *p;
  if (!(sig == 'Y' || sig == 'Q' || sig == 'U' || sig == 'E'
        || sig == 'S' || sig == 'I')) return 0;
  u32 n = 0;
  for (u32 i = nparts; i > 0; i--) {
    const char* q = part[i - 1];
    u32 qn = plen[i - 1];
    if (n && n + 2 < cap) out[n++] = '$';
    for (u32 j = 0; j < qn && n + 2 < cap; j++) out[n++] = q[j];
  }
  if (special) {
    if (n + 3 < cap) out[n++] = '$';
    if (special == 2 && n + 2 < cap) out[n++] = '~';
    for (u32 j = 0; j < plen[0] && n + 2 < cap; j++)
      out[n++] = part[0][j];
  }
  if (n + 1 >= cap) return 0;
  out[n] = 0;
  return n != 0;
}

static CprimeArchiveEquiv* cprime_archive_equiv_lookup(CprimeObj* o, cstr name) {
  if (!o->archive_equiv_hash) return 0;
  u32 b = cprime_obj_hash(name) & (CPRIME_ARCHIVE_BUCKETS - 1);
  for (CprimeArchiveEquiv* e = o->archive_equiv_hash[b]; e; e = e->next)
    if (cprime_eq(e->name, name)) return e;
  return 0;
}

static int cprime_archive_add_equiv(CprimeObj* o, CprimeArchiveMember* mem, cstr decorated) {
  if (!decorated || decorated[0] != '?') return 1;
  char plain[512];
  if (!cprime_msvc_cpp_plain(decorated, plain, sizeof(plain))) return 1;
  u32 n = (u32)cprime_len(plain);
  if (!o->archive_equiv_hash) {
    o->archive_equiv_hash = (CprimeArchiveEquiv**)cprime_alloc0(
        o->arena, CPRIME_ARCHIVE_BUCKETS * sizeof(CprimeArchiveEquiv*), 8);
    if (!o->archive_equiv_hash) return 0;
  }
  CprimeArchiveEquiv* e = cprime_archive_equiv_lookup(o, plain);
  if (e) {
    if (e->member != mem || !cprime_eq(e->decorated, decorated))
      e->ambiguous = 1;
    return 1;
  }
  e = (CprimeArchiveEquiv*)cprime_alloc0(o->arena, sizeof(CprimeArchiveEquiv), 8);
  if (!e) return 0;
  cstr keep = cprime_coff_keep(o->arena, (const u8*)plain, n);
  if (!keep) return 0;
  e->name = keep;
  e->decorated = decorated;
  e->member = mem;
  u32 b = cprime_obj_hash(plain) & (CPRIME_ARCHIVE_BUCKETS - 1);
  e->next = o->archive_equiv_hash[b];
  o->archive_equiv_hash[b] = e;
  return 1;
}

static int cprime_archive_index_name(CprimeObj* o, CprimeArchiveMember* mem, cstr name) {
  if (!name || !name[0] || cprime_archive_lookup(o, name)) return 1;
  if (!o->archive_hash) {
    o->archive_hash = (CprimeArchiveEntry**)cprime_alloc0(
        o->arena, CPRIME_ARCHIVE_BUCKETS * sizeof(CprimeArchiveEntry*), 8);
    if (!o->archive_hash) return 0;
  }
  CprimeArchiveEntry* e = (CprimeArchiveEntry*)cprime_alloc0(o->arena, sizeof(CprimeArchiveEntry), 8);
  if (!e) return 0;
  e->name = name;
  e->member = mem;
  u32 b = cprime_obj_hash(name) & (CPRIME_ARCHIVE_BUCKETS - 1);
  e->next = o->archive_hash[b];
  o->archive_hash[b] = e;
  return 1;
}

// Add the external definitions an archive member exports to the extraction
// index.  The member's bytes are deliberately not loaded yet.
static int cprime_archive_index_member(CprimeObj* o, const u8* p, u64 n, CprimeArchiveMember** io) {
  CprimeArchiveMember* mem = *io;
  if (!mem) {
    mem = (CprimeArchiveMember*)cprime_alloc0(o->arena, sizeof(CprimeArchiveMember), 8);
    if (!mem) return 0;
    mem->data = p;
    mem->size = n;
    mem->loaded = 0;
    *io = mem;
  }
  if (n >= 20 && cprime_co_le16(p) == 0 && cprime_co_le16(p + 2) == 0xFFFF) {
    u32 version = cprime_co_le16(p + 4);
    u32 machine = cprime_co_le16(p + 6);
    if (version == 0 && machine == 0x8664) {
      u32 size = cprime_co_le32(p + 12);
      if (size < 2 || size > n - 20) return 1;
      cstr name = cprime_coff_keep(o->arena, p + 20, size);
      if (!name) return 0;
      if (!cprime_archive_index_name(o, mem, name)) return 0;
      if (!cprime_archive_add_equiv(o, mem, name)) return 0;
      if (!cprime_coff_name_has(name, "__imp_", 6)) {
        u64 nn = cprime_len(name);
        char* imp = (char*)cprime_alloc(o->arena, nn + 7, 1);
        if (!imp) return 0;
        for (u32 i = 0; i < 6; i++) imp[i] = "__imp_"[i];
        for (u64 i = 0; i <= nn; i++) imp[6 + i] = name[i];
        if (!cprime_archive_index_name(o, mem, imp)) return 0;
      }
      return 1;
    }
  }

  u32 sym_at = 0, nsym = 0, str_at = 0, str_len = 0, entry_size = 18;
  if (n >= 56 && cprime_co_le16(p) == 0 && cprime_co_le16(p + 2) == 0xFFFF
      && cprime_co_le16(p + 4) >= 2 && cprime_co_le16(p + 6) == 0x8664) {
    // ANON_OBJECT_HEADER_BIGOBJ: 56-byte header and 20-byte IMAGE_SYMBOL_EX
    // records.  Its section count is 32-bit because ordinary COFF ran out at
    // 65,279 sections.
    sym_at = cprime_co_le32(p + 48);
    nsym = cprime_co_le32(p + 52);
    entry_size = 20;
  } else {
    if (n < 20 || cprime_co_le16(p) != 0x8664) return 1;
    sym_at = cprime_co_le32(p + 8);
    nsym = cprime_co_le32(p + 12);
  }
  if (!sym_at || !nsym || !cprime_coff_slice_ok(n, sym_at, (u64)nsym * entry_size))
    return 1;
  str_at = sym_at + nsym * entry_size;
  if (cprime_coff_slice_ok(n, str_at, 4)) {
    str_len = cprime_co_le32(p + str_at);
    if (str_len < 4 || !cprime_coff_slice_ok(n, str_at, str_len)) str_len = 4;
  } else {
    str_at = n;
    str_len = 0;
  }

  for (u32 i = 0; i < nsym; ) {
    const u8* s = p + sym_at + (u64)i * entry_size;
    u32 aux_at = entry_size == 20 ? 18 : 17;
    u32 storage_at = entry_size == 20 ? 17 : 16;
    u32 storage = s[storage_at];
    if (storage == 2) {
      u32 value = cprime_co_le32(s + 8);
      i64 secno = entry_size == 20 ? (i64)(i32)cprime_co_le32(s + 12)
                                   : (i64)(short)cprime_co_le16(s + 12);
      if (secno != 0 || value) {
        cstr name = 0;
        if (cprime_co_le32(s) == 0) {
          u32 off = cprime_co_le32(s + 4);
          if (off && off < str_len)
            name = cprime_coff_keep(o->arena, p + str_at + off, str_len - off);
        } else {
          name = cprime_coff_keep(o->arena, s, 8);
        }
        if (!name || !cprime_archive_index_name(o, mem, name)
            || !cprime_archive_add_equiv(o, mem, name)) return 0;
      }
    }
    i += 1 + s[aux_at];
  }
  return 1;
}

static int cprime_obj_load_link_file(CprimeObj* o, cstr path, int lazy, cstr* err_out) {
  if (lazy) {
    for (CprimeArchiveFile* f = o->archive_files; f; f = f->next)
      if (f->path && cprime_ci_eq(f->path, path)) return 1;
  }
  CprimeBytes bytes;
  if (!cprime_read_file(path, &bytes)) {
    *err_out = "cannot read an object input";
    return 0;
  }
  if (lazy && cprime_coff_is_archive(bytes.data, bytes.len)) {
    u64 at = 8;
    while (at + 60 <= bytes.len) {
      const u8* h = bytes.data + at;
      if (h[58] != '`' || h[59] != '\n') {
        *err_out = "malformed COFF archive member header";
        return 0;
      }
      u64 size = 0;
      for (u32 i = 48; i < 58; i++) {
        if (h[i] == ' ') break;
        if (h[i] < '0' || h[i] > '9') {
          *err_out = "malformed COFF archive member size";
          return 0;
        }
        size = size * 10 + (u64)(h[i] - '0');
      }
      u64 data_at = at + 60;
      if (!cprime_coff_slice_ok(bytes.len, data_at, size)) {
        *err_out = "truncated COFF archive member";
        return 0;
      }
      int special = h[0] == '/' && ((h[1] == ' ' && h[2] == ' ')
                                    || (h[1] == '/' && h[2] == ' '));
      if (!special && size) {
        CprimeArchiveMember* none = 0;
        if (!cprime_archive_index_member(o, bytes.data + data_at, size, &none)) {
          *err_out = "out of memory while indexing a COFF archive";
          return 0;
        }
      }
      at = data_at + size;
      if (at & 1) at++;
    }
    // The file bytes are referenced by the index entries and stay allocated
    // for the life of this link process.
    CprimeArchiveFile* f = (CprimeArchiveFile*)cprime_alloc0(o->arena, sizeof(CprimeArchiveFile), 8);
    u64 pn = cprime_len(path);
    char* hold = (char*)cprime_alloc(o->arena, pn + 1, 1);
    if (!f || !hold) { *err_out = "out of memory while retaining an archive"; return 0; }
    for (u64 i = 0; i <= pn; i++) hold[i] = path[i];
    f->path = hold;
    f->data = bytes.data;
    f->size = bytes.len;
    f->next = o->archive_files;
    o->archive_files = f;
    return 1;
  }
  CprimeCoffLoad load;
  load.obj = o;
  load.arena = o->arena;
  load.path = path;
  load.serial = 0;
  load.err = 0;
  int got = cprime_obj_load_input(&load, bytes.data, bytes.len);
  VirtualFree(bytes.data, 0, CPRIME_MEM_RELEASE);
  if (got <= 0) {
    *err_out = load.err ? load.err : "the object input could not be read";
    return 0;
  }
  return 1;
}

static int cprime_obj_load_file(CprimeObj* o, cstr path, cstr* err_out) {
  CprimeBytes bytes;
  if (!cprime_read_file(path, &bytes)) {
    *err_out = "cannot read an object input";
    return 0;
  }
  CprimeCoffLoad load;
  load.obj = o;
  load.arena = o->arena;
  load.path = path;
  load.serial = 0;
  load.err = 0;
  int got = cprime_obj_load_input(&load, bytes.data, bytes.len);
  VirtualFree(bytes.data, 0, CPRIME_MEM_RELEASE);
  if (got <= 0) {
    *err_out = load.err ? load.err : "the object input could not be read";
    return 0;
  }
  return 1;
}

static int cprime_default_lib_path(CprimeLink* k, cstr name, char* out, u64 cap) {
  if (cprime_file_exists(name)) {
    u64 i = 0;
    for (; name[i] && i + 1 < cap; i++) out[i] = name[i];
    out[i] = 0;
    return i == 0 ? 0 : 1;
  }
  char leaf[768];
  u64 n = 0;
  for (; name[n] && n + 5 < sizeof(leaf); n++) leaf[n] = name[n];
  leaf[n] = 0;
  if (!(n >= 4 && cprime_ci_eq(leaf + n - 4, ".lib"))) {
    leaf[n++] = '.'; leaf[n++] = 'l'; leaf[n++] = 'i'; leaf[n++] = 'b';
  }
  leaf[n] = 0;
  if (cprime_file_exists(leaf)) {
    for (u64 i = 0; i <= n && i < cap; i++) out[i] = leaf[i];
    return n < cap;
  }
  for (u32 i = 0; i < k->nlib_dirs; i++) {
    cprime_path_join(k->lib_dirs[i], leaf, out, cap);
    if (cprime_file_exists(out)) return 1;
  }
  return 0;
}

// Native MSVC objects compiled with /MT carry `/DEFAULTLIB:LIBCMT` and
// friends.  Pulling the static CRT into an image that already uses cprime's
// own entry point drags in a second runtime and its startup graph.  Resolve
// ordinary C/C++ imports through the DLL fallback instead, exactly as cprime
// objects do.
static int cprime_skip_static_crt_lib(cstr name) {
  if (!name) return 0;
  cstr leaf = name;
  for (cstr p = name; *p; p++) if (*p == '/' || *p == '\\') leaf = p + 1;
  u64 n = cprime_len(leaf);
  if (n >= 4 && cprime_ci_eq(leaf + n - 4, ".lib")) n -= 4;
  static const cstr skip[] = {
    "libcmt", "libcmtd", "libvcruntime", "libvcruntimed",
    "libucrt", "libucrtd", "msvcrt", "msvcrtd", "oldnames"
  };
  for (u32 i = 0; i < sizeof(skip) / sizeof(skip[0]); i++) {
    u64 sn = cprime_len(skip[i]);
    if (n == sn && cprime_ci_eq(leaf, skip[i])) return 1;
  }
  return 0;
}

// Read /DEFAULTLIB directives from the accumulated `.drectve` sections.
// External MSVC objects and cprime's own compiled objects use the same form.
static int cprime_link_read_directives(CprimeLink* k, u64* seen, int* loaded_lib, cstr* err_out) {
  CprimeObj* o = k->obj;
  CprimeBuf* d = &o->sec[CPRIME_SEC_DRECTVE];
  while (*seen < d->n) {
    while (*seen < d->n && (d->p[*seen] == 0 || d->p[*seen] == ' '
                            || d->p[*seen] == '\t' || d->p[*seen] == '\r'
                            || d->p[*seen] == '\n')) (*seen)++;
    if (*seen >= d->n) break;
    u64 start = *seen;
    while (*seen < d->n && d->p[*seen] && d->p[*seen] != ' '
           && d->p[*seen] != '\t' && d->p[*seen] != '\r' && d->p[*seen] != '\n') (*seen)++;
    u64 end = *seen;
    if (end - start <= 12 || d->p[start] != '/') continue;
    static const char pre[] = "defaultlib:";
    int ok = 1;
    for (u32 i = 0; i < 11; i++) {
      char a = (char)d->p[start + 1 + i];
      if (a >= 'A' && a <= 'Z') a = (char)(a + ('a' - 'A'));
      if (a != pre[i]) { ok = 0; break; }
    }
    if (!ok) continue;
    u64 q = start + 12;
    char name[1024];
    u64 n = 0;
    if (q < end && d->p[q] == '"') {
      q++;
      while (q < end && d->p[q] != '"') {
        if (n + 1 < sizeof(name)) name[n++] = (char)d->p[q];
        q++;
      }
      if (q < end) q++;
      *seen = q;
    } else {
      while (q < end) {
        if (n + 1 < sizeof(name)) name[n++] = (char)d->p[q];
        q++;
      }
      *seen = q;
    }
    name[n] = 0;
    if (!n) continue;
    if (cprime_skip_static_crt_lib(name)) continue;
    char resolved[1024];
    if (!cprime_default_lib_path(k, name, resolved, sizeof(resolved))) {
      // A named Windows library need not have an import-library file beside
      // the compiler.  The linker already resolves system imports directly
      // from loaded DLLs, so use that same route for a default library such as
      // Dbghelp.lib or Advapi32.lib.  An unknown static library simply remains
      // unresolved and is reported by the ordinary symbol check.
      if (cprime_link_add_dll(k, name)) *loaded_lib = 1;
      continue;
    }
    *loaded_lib = 1;
    if (!cprime_obj_load_link_file(o, resolved, 1, err_out)) return 0;
  }
  return 1;
}

// Pull only the archive members needed by referenced undefined symbols.  A
// newly extracted member appends its own relocations and directives; both feed
// the next pass.  The loop ends when no needed archive carries a definition.
static void cprime_link_alias_sym(CprimeOutSym* dst, CprimeOutSym* src) {
  if (!dst || !src || dst == src || !src->defined) return;
  dst->section = src->section;
  dst->offset = src->offset;
  dst->size = src->size;
  dst->is_func = src->is_func;
  dst->is_global = src->is_global;
  dst->defined = 1;
}

static void cprime_link_bind_equiv(CprimeObj* o, CprimeOutSym* s, CprimeArchiveEquiv* eq) {
  if (!o || !s || !eq) return;
  CprimeOutSym* d = cprime_obj_sym_find(o, eq->decorated);
  cprime_link_alias_sym(s, d);
}

static int cprime_link_pull_archives(CprimeLink* k, cstr* err_out) {
  CprimeObj* o = k->obj;
  u32 seen_cap = o->nsyms + 1024;
  u8* seen = 0;
  u32 qcap = seen_cap;
  u32* queue = (u32*)cprime_alloc(o->arena, (u64)qcap * sizeof(u32), 8);
  if (!queue) { *err_out = "out of memory while pulling archive members"; return 0; }
  u64 directive_seen = 0;

  for (;;) {
    int loaded_lib = 0;
    if (!cprime_link_read_directives(k, &directive_seen, &loaded_lib, err_out)) return 0;
    if (o->nsyms + 1 > seen_cap) {
      u32 cap = seen_cap;
      while (cap < o->nsyms + 1) cap *= 2;
      u8* grown = (u8*)cprime_alloc(o->arena, cap, 1);
      if (!grown) { *err_out = "out of memory while pulling archive members"; return 0; }
      if (seen) for (u32 i = 0; i < seen_cap; i++) grown[i] = seen[i];
      seen = grown;
      seen_cap = cap;
    } else if (!seen) {
      seen = (u8*)cprime_alloc0(o->arena, seen_cap, 1);
      if (!seen) { *err_out = "out of memory while pulling archive members"; return 0; }
    }
    for (u32 i = 0; i < seen_cap; i++) seen[i] = 0;
    u32 head = 0, tail = 0;
    for (u32 r = 0; r < o->nrel; r++) {
      u32 si = o->rel[r].sym;
      if (si >= o->nsyms || seen[si]) continue;
      if (tail == qcap) {
        u32 cap = qcap * 2;
        u32* grown = (u32*)cprime_alloc(o->arena, (u64)cap * sizeof(u32), 8);
        if (!grown) { *err_out = "out of memory while pulling archive members"; return 0; }
        for (u32 i = 0; i < tail; i++) grown[i] = queue[i];
        queue = grown;
        qcap = cap;
      }
      seen[si] = 1;
      queue[tail++] = si;
    }

    while (head < tail) {
      u32 si = queue[head++];
      if (si >= o->nsyms) continue;
      CprimeOutSym* s = o->syms[si];
      if (s->defined || s->import_dll_name) continue;
      while (s->weak_target && !s->defined) s = s->weak_target;
      if (s->defined || s->import_dll_name) continue;
      CprimeArchiveEntry* e = cprime_archive_lookup(o, s->name);
      CprimeArchiveEquiv* eq = 0;
      CprimeArchiveMember* mem = e ? e->member : 0;
      if (!mem) {
        eq = cprime_archive_equiv_lookup(o, s->name);
        if (!eq) {
          // Native MSVC C++ libraries use their decorated names, while this
          // compiler's calls carry a `$signature` suffix.  The archive index
          // records the decorated member under its plain qualified name; a
          // unique match on that prefix supplies the definition.
          char plain[512];
          u32 pn = 0;
          for (; s->name[pn] && s->name[pn] != '$' && pn + 1 < sizeof(plain); pn++)
            plain[pn] = s->name[pn];
          plain[pn] = 0;
          if (pn && s->name[pn] == '$')
            eq = cprime_archive_equiv_lookup(o, plain);
        }
        if (eq && !eq->ambiguous) mem = eq->member;
      }
      if (!mem) continue;
      if (mem->loaded) {
        if (eq) cprime_link_bind_equiv(o, s, eq);
        continue;
      }
      u32 old_nrel = o->nrel;
      CprimeCoffLoad load;
      load.obj = o;
      load.arena = o->arena;
      load.path = "<archive>";
      load.serial = 0;
      load.err = 0;
      int got = cprime_obj_load_input(&load, mem->data, mem->size);
      if (got <= 0) {
        *err_out = load.err ? load.err : "an archive member could not be read";
        return 0;
      }
      mem->loaded = 1;
      if (eq) cprime_link_bind_equiv(o, s, eq);
      if (o->nsyms + 1 > seen_cap) {
        u32 cap = seen_cap;
        while (cap < o->nsyms + 1) cap *= 2;
        u8* grown = (u8*)cprime_alloc0(o->arena, cap, 1);
        if (!grown) { *err_out = "out of memory while pulling archive members"; return 0; }
        for (u32 i = 0; i < seen_cap; i++) grown[i] = seen[i];
        seen = grown;
        seen_cap = cap;
      }
      for (u32 r = old_nrel; r < o->nrel; r++) {
        u32 ni = o->rel[r].sym;
        if (ni >= o->nsyms || seen[ni]) continue;
        if (tail == qcap) {
          u32 cap = qcap * 2;
          u32* grown = (u32*)cprime_alloc(o->arena, (u64)cap * sizeof(u32), 8);
          if (!grown) { *err_out = "out of memory while pulling archive members"; return 0; }
          for (u32 i = 0; i < tail; i++) grown[i] = queue[i];
          queue = grown;
          qcap = cap;
        }
        seen[ni] = 1;
        queue[tail++] = ni;
      }
    }
    // Weak externals name their default definition directly; once that target
    // has come in (often from the same archive member) bind the alias before
    // the final unresolved-symbol report.
    for (u32 si = 0; si < o->nsyms; si++) {
      CprimeOutSym* w = o->syms[si];
      if (!w || w->defined || !w->weak_target) continue;
      CprimeOutSym* t = w->weak_target;
      for (u32 hop = 0; hop < 8 && t && t->weak_target && !t->defined; hop++)
        t = t->weak_target;
      if (t && t->defined) cprime_link_alias_sym(w, t);
    }
    if (directive_seen >= o->sec[CPRIME_SEC_DRECTVE].n) return 1;
  }
}

static void cprime_ar_field(CprimeBuf* b, cstr s, u32 width) {
  u32 n = 0;
  while (s[n] && n < width) { cprime_emit_byte(b, (u8)s[n]); n++; }
  while (n < width) { cprime_emit_byte(b, ' '); n++; }
}

static void cprime_ar_member(CprimeBuf* b, cstr name, const u8* data, u64 size) {
  char digits[32];
  u32 n = 0;
  do { digits[n++] = (char)('0' + (size % 10)); size /= 10; } while (size);
  char size_text[32];
  u32 k = 0;
  while (n) size_text[k++] = digits[--n];
  size_text[k] = 0;
  cprime_ar_field(b, name, 16);
  cprime_ar_field(b, "0", 12);
  cprime_ar_field(b, "0", 6);
  cprime_ar_field(b, "0", 6);
  cprime_ar_field(b, "100666", 8);
  cprime_ar_field(b, size_text, 10);
  cprime_emit_byte(b, '`');
  cprime_emit_byte(b, '\n');
}

static int cprime_write_archive(CprimeArena* arena, cstr* inputs, u32 ninputs,
                            cstr path, cstr* err_out) {
  CprimeBuf out;
  cprime_buf_init(&out, arena, 0, 0);
  while (out.cap < 4096) cprime_buf_grow(&out);
  for (cstr s = "!<arch>\n"; *s; s++) cprime_emit_byte(&out, (u8)*s);
  u32 serial = 0;
  for (u32 i = 0; i < ninputs; i++) {
    cstr input = inputs[i];
    if (cprime_ci_eq(input, "rcs")) continue;
    CprimeBytes bytes;
    if (!cprime_read_file(input, &bytes)) {
      *err_out = "cannot read an archive member";
      return 0;
    }
    char name[32];
    name[0] = '/';
    u32 n = 1;
    u32 v = ++serial;
    char d[16];
    u32 dn = 0;
    do { d[dn++] = (char)('0' + v % 10); v /= 10; } while (v);
    while (dn) name[n++] = d[--dn];
    name[n] = 0;
    cprime_ar_member(&out, name, bytes.data, bytes.len);
    cprime_emit_bytes(&out, bytes.data, bytes.len);
    if (out.n & 1) cprime_emit_byte(&out, '\n');
    VirtualFree(bytes.data, 0, CPRIME_MEM_RELEASE);
  }
  if (out.overflow || !cprime_write_file(path, out.p, out.n)) {
    *err_out = "cannot write the archive";
    return 0;
  }
  return 1;
}

static int cprime_name_starts(cstr s, cstr prefix) {
  u64 i = 0;
  for (; prefix[i]; i++) if (s[i] != prefix[i]) return 0;
  return 1;
}

static void cprime_link_call(CprimeObj* o, CprimeOutSym* target) {
  if (!target) return;
  CprimeBuf* b = &o->sec[CPRIME_SEC_TEXT];
  cprime_emit_byte(b, 0xE8);
  cprime_obj_reloc_add(o, b->n, CPRIME_REL_REL32, CPRIME_SEC_TEXT, target->index, -4);
  cprime_emit_u32(b, 0);
}

static int cprime_link_make_linux_startup(CprimeObj* o, cstr requested_entry,
                                          cstr* err_out) {
  if (requested_entry && !cprime_eq(requested_entry, "_start")) {
    *err_out = "Linux ELF entry override must name _start";
    return 0;
  }
  CprimeOutSym* entry = cprime_obj_sym_find(o, "_start");
  if (entry && entry->defined) return 1;
  CprimeOutSym* main_sym = cprime_obj_sym_find(o, "main");
  if (!main_sym || !main_sym->defined) {
    *err_out = "no entry point: define main or _start";
    return 0;
  }
  CprimeBuf* b = &o->sec[CPRIME_SEC_TEXT];
  u64 pad = (b->n + 15) & ~15ull;
  while (b->n < pad) cprime_emit_byte(b, 0x90);
  entry = cprime_obj_sym(o, "_start");
  if (!entry) { *err_out = "out of memory while creating Linux startup"; return 0; }
  entry->section = CPRIME_SEC_TEXT;
  entry->offset = b->n;
  entry->defined = 1;
  entry->is_func = 1;
  entry->is_global = 1;
  u64 start = b->n;

  cprime_emit_byte(b, 0x48); cprime_emit_byte(b, 0x83); cprime_emit_byte(b, 0xEC);
  cprime_emit_byte(b, 0x20);                             // 32-byte Windows shadow space
  cprime_link_call(o, cprime_obj_sym(o, "__cprime_init_all"));
  cprime_emit_byte(b, 0x48); cprime_emit_byte(b, 0x83); cprime_emit_byte(b, 0xC4);
  cprime_emit_byte(b, 0x20);
  cprime_emit_byte(b, 0x8B); cprime_emit_byte(b, 0x0C); cprime_emit_byte(b, 0x24);
  cprime_emit_byte(b, 0x48); cprime_emit_byte(b, 0x8D); cprime_emit_byte(b, 0x54);
  cprime_emit_byte(b, 0x24); cprime_emit_byte(b, 0x08); // argc/argv from the Linux entry stack
  cprime_emit_byte(b, 0x48); cprime_emit_byte(b, 0x83); cprime_emit_byte(b, 0xEC);
  cprime_emit_byte(b, 0x20);                             // shadow space for main
  cprime_link_call(o, main_sym);
  cprime_emit_byte(b, 0x48); cprime_emit_byte(b, 0x83); cprime_emit_byte(b, 0xC4);
  cprime_emit_byte(b, 0x20);
  cprime_emit_byte(b, 0x48); cprime_emit_byte(b, 0x83); cprime_emit_byte(b, 0xEC);
  cprime_emit_byte(b, 0x30);                             // shadow space plus aligned result slot
  cprime_emit_byte(b, 0x89); cprime_emit_byte(b, 0x44); cprime_emit_byte(b, 0x24);
  cprime_emit_byte(b, 0x20);                             // save main result beyond shadow space
  cprime_link_call(o, cprime_obj_sym(o, "__cprime_fini_all"));
  cprime_emit_byte(b, 0x8B); cprime_emit_byte(b, 0x7C); cprime_emit_byte(b, 0x24);
  cprime_emit_byte(b, 0x20);
  cprime_emit_byte(b, 0x48); cprime_emit_byte(b, 0x83); cprime_emit_byte(b, 0xC4);
  cprime_emit_byte(b, 0x30);
  cprime_emit_byte(b, 0xB8); cprime_emit_u32(b, 60);     // Linux x86-64 exit syscall
  cprime_emit_byte(b, 0x0F); cprime_emit_byte(b, 0x05);
  cprime_emit_byte(b, 0x0F); cprime_emit_byte(b, 0x0B); // unreachable
  entry->size = (u32)(b->n - start);
  return 1;
}

// `_start` is emitted before archives are pulled, because its call to `main`
// is what can extract the archive member defining `main`.  The set of object
// initializers is not known until that pull finishes, so `_start` calls these
// two wrappers; their bodies are filled in after every needed archive member
// is present.  Otherwise a constructor already compiled into an archive member
// was absent from the symbol table when `_start` was built and never ran.
static void cprime_link_emit_global_wrappers(CprimeObj* o) {
  CprimeBuf* b = &o->sec[CPRIME_SEC_TEXT];
  CprimeOutSym* init = cprime_obj_sym(o, "__cprime_init_all");
  u64 pad = (b->n + 15) & ~15ull;
  while (b->n < pad) cprime_emit_byte(b, 0x90);
  init->section = CPRIME_SEC_TEXT;
  init->offset = b->n;
  init->defined = 1;
  init->is_func = 1;
  init->is_global = 1;
  u64 start = b->n;
  cprime_emit_byte(b, 0x48); cprime_emit_byte(b, 0x83); cprime_emit_byte(b, 0xEC);
  cprime_emit_byte(b, 0x28);                                      // sub rsp, 40
  // A separately linked program still needs the thread-local exception context
  // allocated before its global constructors run.  This wrapper is filled
  // after archives are pulled, so it also sees an EH runtime that arrived in
  // an archive member.  Without it the first runtime stub (such as
  // std::current_exception()) dereferences an unallocated TLS bank.
  {
    CprimeOutSym* eh_init = cprime_obj_sym_find(o, "_cprime_eh_init");
    if (eh_init && eh_init->defined) {
      cprime_link_call(o, eh_init);
      CprimeOutSym* eh_thread = cprime_obj_sym_find(o, "_cprime_eh_thread_init");
      if (eh_thread && eh_thread->defined) cprime_link_call(o, eh_thread);
    }
  }
  u32 nsyms = o->nsyms;
  for (u32 i = 0; i < nsyms; i++) {
    CprimeOutSym* s = o->syms[i];
    if (s->defined && cprime_name_starts(s->name, "__cprime_init$"))
      cprime_link_call(o, s);
  }
  cprime_emit_byte(b, 0x48); cprime_emit_byte(b, 0x83); cprime_emit_byte(b, 0xC4);
  cprime_emit_byte(b, 0x28);                                      // add rsp, 40
  cprime_emit_byte(b, 0xC3);
  init->size = (u32)(b->n - start);

  CprimeOutSym* fini = cprime_obj_sym(o, "__cprime_fini_all");
  pad = (b->n + 15) & ~15ull;
  while (b->n < pad) cprime_emit_byte(b, 0x90);
  fini->section = CPRIME_SEC_TEXT;
  fini->offset = b->n;
  fini->defined = 1;
  fini->is_func = 1;
  fini->is_global = 1;
  start = b->n;
  cprime_emit_byte(b, 0x48); cprime_emit_byte(b, 0x83); cprime_emit_byte(b, 0xEC);
  cprime_emit_byte(b, 0x28);
  for (u32 i = o->nsyms; i-- > 0; ) {
    CprimeOutSym* s = o->syms[i];
    if (s->defined && cprime_name_starts(s->name, "__cprime_fini$"))
      cprime_link_call(o, s);
  }
  cprime_emit_byte(b, 0x48); cprime_emit_byte(b, 0x83); cprime_emit_byte(b, 0xC4);
  cprime_emit_byte(b, 0x28);
  cprime_emit_byte(b, 0xC3);
  fini->size = (u32)(b->n - start);
}

// A separately compiled program has no startup until every object has been
// combined.  Build it once here and call every input object's private
// initializer around main, preserving object destruction in reverse order.
static int cprime_link_make_startup(CprimeObj* o, cstr requested_entry, cstr* err_out) {
  CprimeOutSym* entry = requested_entry ? cprime_obj_sym_find(o, requested_entry) : 0;
  if (entry && entry->defined) return 1;
  if (cprime_obj_sym_find(o, "_start")) return 1;
  CprimeOutSym* main_sym = cprime_obj_sym_find(o, "main");
  int wide_main = 0;
  if (!main_sym || !main_sym->defined) {
    main_sym = cprime_obj_sym_find(o, "wmain");
    wide_main = main_sym ? 1 : 0;
  }
  if (!main_sym || !main_sym->defined) {
    *err_out = "no entry point: define main, wmain, or _start";
    return 0;
  }
  CprimeBuf* b = &o->sec[CPRIME_SEC_TEXT];
  u64 pad = (b->n + 15) & ~15ull;
  while (b->n < pad) cprime_emit_byte(b, 0x90);
  entry = cprime_obj_sym(o, "_start");
  if (!entry) { *err_out = "out of memory while creating the startup"; return 0; }
  entry->section = CPRIME_SEC_TEXT;
  entry->offset = b->n;
  entry->defined = 1;
  entry->is_func = 1;
  u64 start = b->n;

  cprime_emit_byte(b, 0x55);                                      // push rbp
  cprime_emit_byte(b, 0x48); cprime_emit_byte(b, 0x89); cprime_emit_byte(b, 0xE5);
  cprime_emit_byte(b, 0x48); cprime_emit_byte(b, 0x83); cprime_emit_byte(b, 0xEC);
  cprime_emit_byte(b, 0x60);                                      // sub rsp, 96

  if (wide_main) {
    CprimeOutSym* cmdline = cprime_obj_sym(o, "GetCommandLineW");
    cprime_link_call(o, cmdline);
    cprime_emit_byte(b, 0x48); cprime_emit_byte(b, 0x89); cprime_emit_byte(b, 0xC1);
    cprime_emit_byte(b, 0x48); cprime_emit_byte(b, 0x8D); cprime_emit_byte(b, 0x54);
    cprime_emit_byte(b, 0x24); cprime_emit_byte(b, 0x28);             // rdx = &argc at [rsp+40]
    CprimeOutSym* argvw = cprime_obj_sym(o, "CommandLineToArgvW");
    cprime_link_call(o, argvw);
    cprime_emit_byte(b, 0x48); cprime_emit_byte(b, 0x89); cprime_emit_byte(b, 0x44);
    cprime_emit_byte(b, 0x24); cprime_emit_byte(b, 0x30);             // [rsp+48] = wargv
  } else {
    CprimeOutSym* getmainargs = cprime_obj_sym(o, "__getmainargs");
    cprime_emit_byte(b, 0x48); cprime_emit_byte(b, 0x8D); cprime_emit_byte(b, 0x4C);
    cprime_emit_byte(b, 0x24); cprime_emit_byte(b, 0x28);             // rcx = &argc
    cprime_emit_byte(b, 0x48); cprime_emit_byte(b, 0x8D); cprime_emit_byte(b, 0x54);
    cprime_emit_byte(b, 0x24); cprime_emit_byte(b, 0x30);             // rdx = &argv
    cprime_emit_byte(b, 0x4C); cprime_emit_byte(b, 0x8D); cprime_emit_byte(b, 0x44);
    cprime_emit_byte(b, 0x24); cprime_emit_byte(b, 0x38);             // r8 = &env
    cprime_emit_byte(b, 0x45); cprime_emit_byte(b, 0x31); cprime_emit_byte(b, 0xC9);
    cprime_emit_byte(b, 0x48); cprime_emit_byte(b, 0x8D); cprime_emit_byte(b, 0x44);
    cprime_emit_byte(b, 0x24); cprime_emit_byte(b, 0x40);
    cprime_emit_byte(b, 0x48); cprime_emit_byte(b, 0x89); cprime_emit_byte(b, 0x44);
    cprime_emit_byte(b, 0x24); cprime_emit_byte(b, 0x20);
    cprime_link_call(o, getmainargs);
  }

  CprimeOutSym* init_all = cprime_obj_sym(o, "__cprime_init_all");
  cprime_link_call(o, init_all);
  cprime_emit_byte(b, 0x8B); cprime_emit_byte(b, 0x4C); cprime_emit_byte(b, 0x24);
  cprime_emit_byte(b, 0x28);                                         // ecx = argc
  cprime_emit_byte(b, 0x48); cprime_emit_byte(b, 0x8B); cprime_emit_byte(b, 0x54);
  cprime_emit_byte(b, 0x24); cprime_emit_byte(b, 0x30);              // rdx = argv
  cprime_link_call(o, main_sym);
  cprime_emit_byte(b, 0x89); cprime_emit_byte(b, 0x44); cprime_emit_byte(b, 0x24);
  cprime_emit_byte(b, 0x48);                                      // save main result
  CprimeOutSym* fini_all = cprime_obj_sym(o, "__cprime_fini_all");
  cprime_link_call(o, fini_all);
  cprime_emit_byte(b, 0x8B); cprime_emit_byte(b, 0x44); cprime_emit_byte(b, 0x24);
  cprime_emit_byte(b, 0x48);                                      // eax = main result
  cprime_emit_byte(b, 0x89); cprime_emit_byte(b, 0xC1);               // ecx = eax
  cprime_link_call(o, cprime_obj_sym(o, "ExitProcess"));
  cprime_emit_byte(b, 0xCC);
  entry->size = (u32)(b->n - start);
  return 1;
}
