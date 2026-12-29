// cprime - assembly text serialization.
//
// The compiler's native output is a module of raw section bytes, symbols, and
// relocations.  `-Sbytes` serializes that module as a byte-exact assembly
// vocabulary: section directives, labels, `.byte` data, and symbolic
// relocations.  `-S` instead reads the opt-in instruction recorder and writes
// AT&T mnemonics; the mnemonic runner lives at the end of this file, while the
// GAS reader/assembler itself is pm_gas.h.  The legacy reader below is kept
// only as a self-contained reference for the byte vocabulary and is not called.

static int pm_asm_is_name_char(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
         || (c >= '0' && c <= '9') || c == '_' || c == '.' || c == '$'
         || c == '?' || c == '@';
}

static int pm_asm_name_safe(cstr s) {
  if (!s || !s[0]) return 0;
  if (s[0] >= '0' && s[0] <= '9') return 0;
  if (s[0] == '.' && s[1] == 0) return 0;
  for (u64 i = 0; s[i]; i++) {
    if (!pm_asm_is_name_char(s[i])) return 0;
  }
  return 1;
}

static void pm_asm_put(PmBuf* b, cstr s) {
  for (u64 i = 0; s && s[i]; i++) pm_emit_byte(b, (u8)s[i]);
}

static void pm_asm_put_u64(PmBuf* b, u64 v) {
  char d[32];
  u32 n = 0;
  do { d[n++] = (char)('0' + (u32)(v % 10)); v /= 10; } while (v);
  while (n) pm_emit_byte(b, (u8)d[--n]);
}

static void pm_asm_put_i64(PmBuf* b, i64 v) {
  if (v < 0) {
    pm_emit_byte(b, '-');
    pm_asm_put_u64(b, (u64)(-(v + 1)) + 1);
  } else {
    pm_asm_put_u64(b, (u64)v);
  }
}

static void pm_asm_put_hex_byte(PmBuf* b, u8 v) {
  static const char hx[] = "0123456789abcdef";
  pm_emit_byte(b, '0');
  pm_emit_byte(b, 'x');
  pm_emit_byte(b, (u8)hx[(v >> 4) & 15]);
  pm_emit_byte(b, (u8)hx[v & 15]);
}

static void pm_asm_put_name(PmBuf* b, cstr s) {
  if (pm_asm_name_safe(s)) {
    pm_asm_put(b, s);
    return;
  }
  pm_emit_byte(b, '"');
  for (u64 i = 0; s && s[i]; i++) {
    u8 c = (u8)s[i];
    if (c == '"' || c == '\\') {
      pm_emit_byte(b, '\\');
      pm_emit_byte(b, c);
    } else if (c == '\n') {
      pm_asm_put(b, "\\n");
    } else if (c == '\r') {
      pm_asm_put(b, "\\r");
    } else if (c == '\t') {
      pm_asm_put(b, "\\t");
    } else if (c < 32 || c >= 127) {
      pm_asm_put(b, "\\x");
      static const char hx[] = "0123456789abcdef";
      pm_emit_byte(b, (u8)hx[(c >> 4) & 15]);
      pm_emit_byte(b, (u8)hx[c & 15]);
    } else {
      pm_emit_byte(b, c);
    }
  }
  pm_emit_byte(b, '"');
}

static void pm_asm_put_addend(PmBuf* b, i64 v) {
  if (v > 0) {
    pm_asm_put(b, " + ");
    pm_asm_put_u64(b, (u64)v);
  } else if (v < 0) {
    pm_asm_put(b, " - ");
    pm_asm_put_u64(b, (u64)(-(v + 1)) + 1);
  }
}

static u32 pm_asm_rel_width(u32 kind) {
  if (kind == PM_REL_ABS64) return 8;
  if (kind == PM_REL_SECTION) return 2;
  if (kind >= PM_REL_REL32 && kind <= PM_REL_ABS32) return 4;
  if (kind == PM_REL_ADDR32NB || kind == PM_REL_SECREL
      || kind == PM_REL_IMPORT) return 4;
  return 0;
}

static u64 pm_asm_rel_field(u32 kind, i64 addend) {
  if (kind == PM_REL_REL32) return (u32)(addend + 4);
  if (kind >= PM_REL_REL32_1 && kind <= PM_REL_REL32_5) {
    // COFF types 5..9 measure from one byte past their nominal 4-byte field.
    u32 type = 4 + (kind - PM_REL_REL32);
    return (u32)(addend + (i64)type);
  }
  return (u64)addend;
}

static void pm_asm_emit_width(PmBuf* b, u64 v, u32 width) {
  for (u32 i = 0; i < width; i++) pm_emit_byte(b, (u8)(v >> (8 * i)));
}

static int pm_asm_sym_name_cmp(cstr a, cstr b) {
  if (!a) a = "";
  if (!b) b = "";
  for (u64 i = 0;; i++) {
    u8 x = (u8)a[i], y = (u8)b[i];
    if (x != y) return x < y ? -1 : 1;
    if (!x) return 0;
  }
}

static int pm_asm_sym_before(PmOutSym* a, PmOutSym* b) {
  if (a->section != b->section) return a->section < b->section;
  if (a->offset != b->offset) return a->offset < b->offset;
  return pm_asm_sym_name_cmp(a->name, b->name) < 0;
}

static void pm_asm_sort_syms(PmOutSym** a, PmOutSym** tmp, u32 n) {
  for (u32 w = 1; w < n; w *= 2) {
    for (u32 lo = 0; lo < n; lo += 2 * w) {
      u32 mid = lo + w < n ? lo + w : n;
      u32 hi = lo + 2 * w < n ? lo + 2 * w : n;
      u32 i = lo, j = mid, k = lo;
      while (i < mid && j < hi) {
        if (pm_asm_sym_before(a[i], a[j])) tmp[k++] = a[i++];
        else tmp[k++] = a[j++];
      }
      while (i < mid) tmp[k++] = a[i++];
      while (j < hi) tmp[k++] = a[j++];
    }
    for (u32 i = 0; i < n; i++) a[i] = tmp[i];
  }
}

static int pm_asm_rel_before(PmReloc* a, PmReloc* b) {
  if (a->at != b->at) return a->at < b->at;
  return a->kind < b->kind;
}

static void pm_asm_sort_rels(PmReloc* a, PmReloc* tmp, u32 n) {
  for (u32 w = 1; w < n; w *= 2) {
    for (u32 lo = 0; lo < n; lo += 2 * w) {
      u32 mid = lo + w < n ? lo + w : n;
      u32 hi = lo + 2 * w < n ? lo + 2 * w : n;
      u32 i = lo, j = mid, k = lo;
      while (i < mid && j < hi) {
        if (pm_asm_rel_before(&a[i], &a[j])) tmp[k++] = a[i++];
        else tmp[k++] = a[j++];
      }
      while (i < mid) tmp[k++] = a[i++];
      while (j < hi) tmp[k++] = a[j++];
    }
    for (u32 i = 0; i < n; i++) a[i] = tmp[i];
  }
}

static cstr pm_asm_section_name(u32 section) {
  if (section == PM_SEC_TEXT) return ".text";
  if (section == PM_SEC_RDATA) return ".rdata";
  if (section == PM_SEC_DATA) return ".data";
  if (section == PM_SEC_BSS) return ".bss";
  if (section == PM_SEC_RSRC) return ".rsrc";
  if (section == PM_SEC_DRECTVE) return ".drectve";
  return "";
}

static void pm_asm_write_symbol_header(PmBuf* b, PmOutSym* s) {
  if (s->is_weak) {
    pm_asm_put(b, ".weak ");
    pm_asm_put_name(b, s->name);
    pm_emit_byte(b, '\n');
  } else if (s->is_global) {
    pm_asm_put(b, ".globl ");
    pm_asm_put_name(b, s->name);
    pm_emit_byte(b, '\n');
  }
  if (s->is_func || s->is_global) {
    pm_asm_put(b, ".type ");
    pm_asm_put_name(b, s->name);
    pm_asm_put(b, s->is_func ? ",@function\n" : ",@object\n");
  }
  pm_asm_put_name(b, s->name);
  pm_emit_byte(b, ':');
  pm_emit_byte(b, '\n');
  if (s->size) {
    pm_asm_put(b, ".size ");
    pm_asm_put_name(b, s->name);
    pm_asm_put(b, ", ");
    pm_asm_put_u64(b, s->size);
    pm_emit_byte(b, '\n');
  }
}

static void pm_asm_write_reloc(PmBuf* b, PmObj* o, PmReloc* r) {
  PmOutSym* s = r->sym < o->nsyms ? o->syms[r->sym] : 0;
  cstr name = s && s->name ? s->name : "";
  if (r->kind == PM_REL_REL32) {
    pm_asm_put(b, ".long ");
    pm_asm_put_name(b, name);
    pm_asm_put(b, " - .");
    pm_asm_put_addend(b, r->addend + 4);
  } else if (r->kind == PM_REL_ABS64) {
    pm_asm_put(b, ".quad ");
    pm_asm_put_name(b, name);
    pm_asm_put_addend(b, r->addend);
  } else if (r->kind == PM_REL_ABS32) {
    pm_asm_put(b, ".long ");
    pm_asm_put_name(b, name);
    pm_asm_put_addend(b, r->addend);
  } else {
    pm_asm_put(b, ".reloc ");
    pm_asm_put_u64(b, r->kind);
    pm_asm_put(b, ", ");
    pm_asm_put_name(b, name);
    pm_asm_put(b, ", ");
    pm_asm_put_i64(b, r->addend);
  }
  pm_emit_byte(b, '\n');
}

static int pm_obj_write_asm_bytes(PmObj* o, cstr path, cstr* err_out) {
  *err_out = 0;
  PmBuf b;
  pm_buf_init(&b, o->arena, 0, 0);
  pm_asm_put(&b, "# cprime assembly output\n");
  pm_asm_put(&b, "# Byte-exact section bytes with symbolic relocations.\n");

  u32 ns = 0;
  for (u32 i = 0; i < o->nsyms; i++) {
    PmOutSym* s = o->syms[i];
    if (s->defined && s->section >= 1 && s->section < PM_SEC_MAX) ns++;
  }
  PmOutSym** syms = (PmOutSym**)pm_alloc0(
      o->arena, (ns ? ns : 1) * sizeof(PmOutSym*), 8);
  PmOutSym** symtmp = (PmOutSym**)pm_alloc0(
      o->arena, (ns ? ns : 1) * sizeof(PmOutSym*), 8);
  if (!syms || !symtmp) { *err_out = "out of memory writing assembly"; return 0; }
  u32 sk = 0;
  for (u32 i = 0; i < o->nsyms; i++) {
    PmOutSym* s = o->syms[i];
    if (s->defined && s->section >= 1 && s->section < PM_SEC_MAX) syms[sk++] = s;
  }
  pm_asm_sort_syms(syms, symtmp, ns);

  u32 si = 0;
  for (u32 section = PM_SEC_TEXT; section < PM_SEC_MAX; section++) {
    u64 len = o->sec[section].n;
    if (section != PM_SEC_TEXT && !len) {
      while (si < ns && syms[si]->section == section) {
        pm_asm_write_symbol_header(&b, syms[si++]);
      }
      continue;
    }
    cstr secname = pm_asm_section_name(section);
    pm_emit_byte(&b, '\n');
    if (section == PM_SEC_RSRC || section == PM_SEC_DRECTVE) {
      pm_asm_put(&b, ".section ");
      pm_asm_put(&b, secname);
      pm_asm_put(&b, ",\"r\"\n");
    } else {
      pm_asm_put(&b, secname);
      pm_emit_byte(&b, '\n');
    }

    u32 nr = 0;
    for (u32 i = 0; i < o->nrel; i++)
      if (o->rel[i].section == section) nr++;
    PmReloc* rels = (PmReloc*)pm_alloc0(
        o->arena, (nr ? nr : 1) * sizeof(PmReloc), 8);
    PmReloc* reltmp = (PmReloc*)pm_alloc0(
        o->arena, (nr ? nr : 1) * sizeof(PmReloc), 8);
    if (!rels || !reltmp) { *err_out = "out of memory writing assembly"; return 0; }
    u32 rk = 0;
    for (u32 i = 0; i < o->nrel; i++)
      if (o->rel[i].section == section) rels[rk++] = o->rel[i];
    pm_asm_sort_rels(rels, reltmp, nr);

    u64 at = 0;
    u32 rp = 0;
    for (;;) {
      while (si < ns && syms[si]->section == section
             && syms[si]->offset == at) {
        pm_asm_write_symbol_header(&b, syms[si++]);
      }
      if (at >= len) break;
      if (rp < nr && rels[rp].at == at) {
        u32 width = pm_asm_rel_width(rels[rp].kind);
        if (!width) {
          *err_out = "unknown relocation kind in assembly output";
          return 0;
        }
        pm_asm_write_reloc(&b, o, &rels[rp++]);
        at += width;
        continue;
      }
      u64 next = len;
      if (si < ns && syms[si]->section == section
          && syms[si]->offset < next) next = syms[si]->offset;
      if (rp < nr && rels[rp].at < next) next = rels[rp].at;
      if (next > at + 16) next = at + 16;
      if (next <= at) next = at + 1;
      if (section == PM_SEC_BSS) {
        pm_asm_put(&b, ".zero ");
        pm_asm_put_u64(&b, next - at);
        pm_emit_byte(&b, '\n');
      } else {
        pm_asm_put(&b, ".byte ");
        for (u64 i = at; i < next; i++) {
          if (i != at) {
            pm_emit_byte(&b, ',');
            pm_emit_byte(&b, ' ');
          }
          pm_asm_put_hex_byte(&b, o->sec[section].p[i]);
        }
        pm_emit_byte(&b, '\n');
      }
      at = next;
    }
    while (si < ns && syms[si]->section == section) {
      pm_asm_write_symbol_header(&b, syms[si++]);
    }
  }
  if (b.overflow) { *err_out = "out of memory writing assembly"; return 0; }
  if (!pm_write_file(path, b.p, b.n)) {
    *err_out = "cannot write the assembly file";
    return 0;
  }
  return 1;
}

// --- reading the same assembly back into a module -------------------------

struct PmAsm {
  PmObj* obj;
  const char* text;
  u64 len;
  u64 at;
  u64 end;
  u32 line;
  u32 section;
  cstr err;
  u32 err_line;
};

static int pm_asm_fail(PmAsm* a, cstr msg) {
  if (!a->err) {
    a->err = msg;
    a->err_line = a->line ? a->line : 1;
  }
  return 0;
}

static void pm_asm_skip_ws(PmAsm* a) {
  while (a->at < a->end
         && (a->text[a->at] == ' ' || a->text[a->at] == '\t'
             || a->text[a->at] == '\r')) a->at++;
}

static int pm_asm_take(PmAsm* a, char c) {
  pm_asm_skip_ws(a);
  if (a->at < a->end && a->text[a->at] == c) { a->at++; return 1; }
  return 0;
}

static int pm_asm_read_u64(PmAsm* a, u64* out) {
  pm_asm_skip_ws(a);
  if (a->at >= a->end) return pm_asm_fail(a, "expected a number");
  u32 base = 10;
  if (a->text[a->at] == '0' && a->at + 1 < a->end
      && (a->text[a->at + 1] == 'x' || a->text[a->at + 1] == 'X')) {
    base = 16;
    a->at += 2;
  }
  u64 v = 0;
  u32 nd = 0;
  while (a->at < a->end) {
    char c = a->text[a->at];
    u32 d = 0;
    if (c >= '0' && c <= '9') d = (u32)(c - '0');
    else if (base == 16 && c >= 'a' && c <= 'f') d = (u32)(c - 'a' + 10);
    else if (base == 16 && c >= 'A' && c <= 'F') d = (u32)(c - 'A' + 10);
    else break;
    if (d >= base) break;
    v = v * base + d;
    nd++;
    a->at++;
  }
  if (!nd) return pm_asm_fail(a, "expected a number");
  *out = v;
  return 1;
}

static int pm_asm_read_i64(PmAsm* a, i64* out) {
  pm_asm_skip_ws(a);
  int neg = 0;
  if (a->at < a->end && (a->text[a->at] == '+' || a->text[a->at] == '-')) {
    neg = a->text[a->at] == '-';
    a->at++;
  }
  u64 v = 0;
  if (!pm_asm_read_u64(a, &v)) return 0;
  *out = neg ? -(i64)v : (i64)v;
  return 1;
}

static int pm_asm_read_signed_term(PmAsm* a, i64* out) {
  pm_asm_skip_ws(a);
  if (a->at >= a->end) { *out = 0; return 1; }
  int neg = 0;
  if (a->text[a->at] == '+' || a->text[a->at] == '-') {
    neg = a->text[a->at] == '-';
    a->at++;
  } else {
    return pm_asm_fail(a, "expected '+' or '-'");
  }
  u64 v = 0;
  if (!pm_asm_read_u64(a, &v)) return 0;
  *out = neg ? -(i64)v : (i64)v;
  return 1;
}

static int pm_asm_read_quoted(PmAsm* a, cstr* out, u32* out_len) {
  if (a->at >= a->end || a->text[a->at] != '"')
    return pm_asm_fail(a, "expected a quoted string");
  a->at++;
  u64 cap = a->end - a->at + 1;
  char* s = (char*)pm_alloc(a->obj->arena, cap, 1);
  if (!s) return pm_asm_fail(a, "out of memory reading assembly");
  u64 n = 0;
  for (;;) {
    if (a->at >= a->end) return pm_asm_fail(a, "unterminated string");
    char c = a->text[a->at++];
    if (c == '"') break;
    if (c == '\\') {
      if (a->at >= a->end) return pm_asm_fail(a, "unterminated escape");
      c = a->text[a->at++];
      if (c == 'n') c = '\n';
      else if (c == 'r') c = '\r';
      else if (c == 't') c = '\t';
      else if (c == 'x') {
        if (a->at + 2 > a->end)
          return pm_asm_fail(a, "expected two hexadecimal digits");
        u32 v = 0;
        for (u32 k = 0; k < 2; k++) {
          char h = a->text[a->at++];
          u32 d = 0;
          if (h >= '0' && h <= '9') d = (u32)(h - '0');
          else if (h >= 'a' && h <= 'f') d = (u32)(h - 'a' + 10);
          else if (h >= 'A' && h <= 'F') d = (u32)(h - 'A' + 10);
          else return pm_asm_fail(a, "bad hexadecimal escape");
          v = v * 16 + d;
        }
        c = (char)v;
      }
    }
    s[n++] = c;
  }
  s[n] = 0;
  *out = s;
  if (out_len) *out_len = (u32)n;
  return 1;
}

static int pm_asm_read_name(PmAsm* a, cstr* out) {
  pm_asm_skip_ws(a);
  if (a->at >= a->end) return pm_asm_fail(a, "expected a symbol");
  if (a->text[a->at] == '"') {
    u32 n = 0;
    if (!pm_asm_read_quoted(a, out, &n)) return 0;
    if (!n) return pm_asm_fail(a, "an empty symbol name");
    return 1;
  }
  u64 start = a->at;
  while (a->at < a->end && pm_asm_is_name_char(a->text[a->at])) a->at++;
  if (a->at == start) return pm_asm_fail(a, "expected a symbol");
  u64 n = a->at - start;
  char* s = (char*)pm_alloc(a->obj->arena, n + 1, 1);
  if (!s) return pm_asm_fail(a, "out of memory reading assembly");
  for (u64 i = 0; i < n; i++) s[i] = a->text[start + i];
  s[n] = 0;
  *out = s;
  return 1;
}

static int pm_asm_section_for(cstr name) {
  if (pm_eq(name, ".text")) return PM_SEC_TEXT;
  if (pm_eq(name, ".rdata")) return PM_SEC_RDATA;
  if (pm_eq(name, ".data")) return PM_SEC_DATA;
  if (pm_eq(name, ".bss")) return PM_SEC_BSS;
  if (pm_eq(name, ".rsrc")) return PM_SEC_RSRC;
  if (pm_eq(name, ".drectve")) return PM_SEC_DRECTVE;
  return 0;
}

static void pm_asm_align_section(PmObj* o, u32 section, u64 align) {
  if (!align) return;
  PmBuf* b = &o->sec[section];
  u64 rem = b->n % align;
  if (rem) pm_emit_zeros(b, align - rem);
}

static int pm_asm_emit_expr(PmAsm* a, u32 width) {
  pm_asm_skip_ws(a);
  if (a->at >= a->end) return pm_asm_fail(a, "expected an expression");
  char c0 = a->text[a->at];
  if ((c0 >= '0' && c0 <= '9') || c0 == '+' || c0 == '-') {
    i64 v = 0;
    if (!pm_asm_read_i64(a, &v)) return 0;
    pm_asm_emit_width(&a->obj->sec[a->section], (u64)v, width);
    return 1;
  }
  cstr name = 0;
  if (!pm_asm_read_name(a, &name)) return 0;
  PmOutSym* sym = pm_obj_sym(a->obj, name);
  if (!sym) return pm_asm_fail(a, "out of memory creating a symbol");
  pm_asm_skip_ws(a);
  u64 save = a->at;
  if (a->at < a->end && a->text[a->at] == '-') {
    a->at++;
    pm_asm_skip_ws(a);
    if (a->at < a->end && a->text[a->at] == '.') {
      a->at++;
      if (width != 4)
        return pm_asm_fail(a, "a PC-relative symbolic field must be .long");
      i64 field = 0;
      pm_asm_skip_ws(a);
      if (a->at < a->end && (a->text[a->at] == '+' || a->text[a->at] == '-')) {
        if (!pm_asm_read_signed_term(a, &field)) return 0;
      }
      u64 at = a->obj->sec[a->section].n;
      pm_asm_emit_width(&a->obj->sec[a->section], (u64)(i64)(i32)field, 4);
      pm_obj_reloc_add(a->obj, at, PM_REL_REL32, a->section,
                       sym->index, field - 4);
      return 1;
    }
    a->at = save;
  }
  i64 addend = 0;
  pm_asm_skip_ws(a);
  if (a->at < a->end && (a->text[a->at] == '+' || a->text[a->at] == '-')) {
    if (!pm_asm_read_signed_term(a, &addend)) return 0;
  }
  u64 at = a->obj->sec[a->section].n;
  pm_asm_emit_width(&a->obj->sec[a->section], (u64)addend, width);
  pm_obj_reloc_add(a->obj, at, width == 8 ? PM_REL_ABS64 : PM_REL_ABS32,
                   a->section, sym->index, addend);
  return 1;
}

static int pm_asm_emit_string(PmAsm* a, int nul) {
  pm_asm_skip_ws(a);
  cstr s = 0;
  u32 n = 0;
  if (!pm_asm_read_quoted(a, &s, &n)) return 0;
  for (u32 i = 0; i < n; i++) pm_emit_byte(&a->obj->sec[a->section], (u8)s[i]);
  if (nul) pm_emit_byte(&a->obj->sec[a->section], 0);
  return 1;
}

static int pm_asm_reloc_directive(PmAsm* a) {
  u64 kv = 0;
  if (!pm_asm_read_u64(a, &kv)) return 0;
  if (!pm_asm_take(a, ',')) return pm_asm_fail(a, "expected ',' after relocation kind");
  cstr name = 0;
  if (!pm_asm_read_name(a, &name)) return 0;
  if (!pm_asm_take(a, ',')) return pm_asm_fail(a, "expected ',' after relocation symbol");
  i64 addend = 0;
  if (!pm_asm_read_i64(a, &addend)) return 0;
  u32 kind = (u32)kv;
  u32 width = pm_asm_rel_width(kind);
  if (!width || kind == PM_REL_NONE)
    return pm_asm_fail(a, "unknown relocation kind");
  PmOutSym* sym = pm_obj_sym(a->obj, name);
  if (!sym) return pm_asm_fail(a, "out of memory creating a symbol");
  u64 at = a->obj->sec[a->section].n;
  pm_asm_emit_width(&a->obj->sec[a->section],
                    pm_asm_rel_field(kind, addend), width);
  pm_obj_reloc_add(a->obj, at, kind, a->section, sym->index, addend);
  return 1;
}

static int pm_asm_directive(PmAsm* a) {
  // The leading dot has already been consumed.
  u64 start = a->at;
  while (a->at < a->end) {
    char c = a->text[a->at];
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
        || (c >= '0' && c <= '9') || c == '_') a->at++;
    else break;
  }
  char name[64];
  u32 n = 0;
  name[n++] = '.';
  for (u64 i = start; i < a->at && n + 1 < sizeof(name); i++)
    name[n++] = a->text[i];
  name[n] = 0;
  if (!pm_asm_name_safe(name)) return pm_asm_fail(a, "malformed directive");

  if (pm_eq(name, ".text") || pm_eq(name, ".data") || pm_eq(name, ".rdata")
      || pm_eq(name, ".bss") || pm_eq(name, ".rsrc")
      || pm_eq(name, ".drectve")) {
    a->section = (u32)pm_asm_section_for(name);
    return 1;
  }
  if (pm_eq(name, ".section")) {
    cstr sec = 0;
    if (!pm_asm_read_name(a, &sec)) return 0;
    int s = pm_asm_section_for(sec);
    if (!s) return pm_asm_fail(a, "unknown assembly section");
    a->section = (u32)s;
    // GAS section flags follow a comma (`,"a"` / `,"r"`).  The section's role
    // is already fixed by its name in cprime's module model.
    pm_asm_skip_ws(a);
    if (a->at < a->end) {
      if (a->text[a->at] != ',')
        return pm_asm_fail(a, "expected ',' before section flags");
      a->at = a->end;
    }
    return 1;
  }
  if (pm_eq(name, ".globl") || pm_eq(name, ".global")) {
    for (;;) {
      cstr sym = 0;
      if (!pm_asm_read_name(a, &sym)) return 0;
      PmOutSym* s = pm_obj_sym(a->obj, sym);
      if (!s) return pm_asm_fail(a, "out of memory creating a symbol");
      s->is_global = 1;
      if (!pm_asm_take(a, ',')) break;
    }
    return 1;
  }
  if (pm_eq(name, ".weak")) {
    cstr sym = 0;
    if (!pm_asm_read_name(a, &sym)) return 0;
    PmOutSym* s = pm_obj_sym(a->obj, sym);
    if (!s) return pm_asm_fail(a, "out of memory creating a symbol");
    s->is_weak = 1;
    return 1;
  }
  if (pm_eq(name, ".extern")) {
    cstr sym = 0;
    if (!pm_asm_read_name(a, &sym)) return 0;
    return pm_obj_sym(a->obj, sym) ? 1
                                   : pm_asm_fail(a, "out of memory creating a symbol");
  }
  if (pm_eq(name, ".type")) {
    cstr sym = 0;
    if (!pm_asm_read_name(a, &sym)) return 0;
    if (!pm_asm_take(a, ',')) return pm_asm_fail(a, "expected ',' after .type symbol");
    pm_asm_skip_ws(a);
    if (a->at < a->end && a->text[a->at] == '@') a->at++;
    cstr kind = 0;
    if (!pm_asm_read_name(a, &kind)) return 0;
    PmOutSym* s = pm_obj_sym(a->obj, sym);
    if (!s) return pm_asm_fail(a, "out of memory creating a symbol");
    if (pm_eq(kind, "function")) s->is_func = 1;
    else if (pm_eq(kind, "object")) s->is_func = 0;
    else return pm_asm_fail(a, "unknown .type kind");
    return 1;
  }
  if (pm_eq(name, ".size")) {
    cstr sym = 0;
    if (!pm_asm_read_name(a, &sym)) return 0;
    if (!pm_asm_take(a, ',')) return pm_asm_fail(a, "expected ',' after .size symbol");
    u64 v = 0;
    if (!pm_asm_read_u64(a, &v)) return 0;
    PmOutSym* s = pm_obj_sym(a->obj, sym);
    if (!s) return pm_asm_fail(a, "out of memory creating a symbol");
    s->size = (u32)v;
    return 1;
  }
  if (pm_eq(name, ".balign") || pm_eq(name, ".align")
      || pm_eq(name, ".p2align")) {
    u64 v = 0;
    if (!pm_asm_read_u64(a, &v)) return 0;
    if (pm_eq(name, ".p2align")) {
      if (v > 20) return pm_asm_fail(a, "alignment is too large");
      v = 1ull << v;
    }
    pm_asm_align_section(a->obj, a->section, v);
    return 1;
  }
  if (pm_eq(name, ".byte") || pm_eq(name, ".word")
      || pm_eq(name, ".short")) {
    u32 width = pm_eq(name, ".byte") ? 1 : 2;
    for (;;) {
      i64 v = 0;
      if (!pm_asm_read_i64(a, &v)) return 0;
      pm_asm_emit_width(&a->obj->sec[a->section], (u64)v, width);
      if (!pm_asm_take(a, ',')) break;
    }
    return 1;
  }
  if (pm_eq(name, ".long") || pm_eq(name, ".int")
      || pm_eq(name, ".quad")) {
    u32 width = pm_eq(name, ".quad") ? 8 : 4;
    for (;;) {
      if (!pm_asm_emit_expr(a, width)) return 0;
      if (!pm_asm_take(a, ',')) break;
    }
    return 1;
  }
  if (pm_eq(name, ".zero") || pm_eq(name, ".skip")
      || pm_eq(name, ".space")) {
    u64 count = 0;
    if (!pm_asm_read_u64(a, &count)) return 0;
    u64 fill = 0;
    if (pm_eq(name, ".skip") || pm_eq(name, ".space")) {
      if (pm_asm_take(a, ',')) {
        if (!pm_asm_read_u64(a, &fill)) return 0;
      }
    }
    PmBuf* b = &a->obj->sec[a->section];
    if (!fill) pm_emit_zeros(b, count);
    else while (count--) pm_emit_byte(b, (u8)fill);
    return 1;
  }
  if (pm_eq(name, ".ascii") || pm_eq(name, ".asciz")
      || pm_eq(name, ".string")) {
    int nul = !pm_eq(name, ".ascii");
    for (;;) {
      if (!pm_asm_emit_string(a, nul)) return 0;
      if (!pm_asm_take(a, ',')) break;
    }
    return 1;
  }
  if (pm_eq(name, ".reloc")) return pm_asm_reloc_directive(a);
  if (pm_eq(name, ".ident") || pm_eq(name, ".file")) {
    a->at = a->end;
    return 1;
  }
  return pm_asm_fail(a, "unsupported assembly directive");
}

static int pm_asm_try_label(PmAsm* a) {
  u64 save = a->at;
  cstr name = 0;
  if (!pm_asm_read_name(a, &name)) {
    a->at = save;
    a->err = 0;
    return 0;
  }
  pm_asm_skip_ws(a);
  if (a->at >= a->end || a->text[a->at] != ':') {
    a->at = save;
    return 0;
  }
  a->at++;
  PmOutSym* s = pm_obj_sym(a->obj, name);
  if (!s) return pm_asm_fail(a, "out of memory creating a symbol");
  if (s->defined) return pm_asm_fail(a, "symbol is defined more than once");
  s->defined = 1;
  s->section = a->section;
  s->offset = a->obj->sec[a->section].n;
  s->size = 0;
  return 1;
}

static int pm_asm_parse_line(PmAsm* a) {
  while (a->at < a->end) {
    pm_asm_skip_ws(a);
    if (a->at >= a->end) return 1;
    u64 save = a->at;
    if (pm_asm_try_label(a)) continue;
    if (a->err) return 0;
    a->at = save;
    if (a->text[a->at] == '.') {
      a->at++;
      if (!pm_asm_directive(a)) return 0;
      pm_asm_skip_ws(a);
      return a->at < a->end ? pm_asm_fail(a, "trailing text after directive") : 1;
    }
    return pm_asm_fail(a, "instruction mnemonics are not supported yet");
  }
  return 1;
}

static int pm_obj_assemble_legacy(PmObj* o, const u8* data, u64 len, cstr path,
                                  u32* err_line, cstr* err_out) {
  (void)path;
  if (err_line) *err_line = 0;
  *err_out = 0;
  PmAsm a;
  a.obj = o;
  a.text = (const char*)data;
  a.len = len;
  a.at = 0;
  a.end = 0;
  a.line = 0;
  a.section = PM_SEC_TEXT;
  a.err = 0;
  a.err_line = 0;
  while (a.at < a.len) {
    a.line++;
    u64 start = a.at;
    while (a.at < a.len && a.text[a.at] != '\n') a.at++;
    a.end = a.at;
    u64 next_line = a.at < a.len ? a.at + 1 : a.at;
    if (a.at < a.len) a.at++;
    if (a.end > start && a.text[a.end - 1] == '\r') a.end--;
    // Strip comments outside quoted symbol names.
    int quoted = 0, escaped = 0;
    for (u64 i = start; i < a.end; i++) {
      char c = a.text[i];
      if (escaped) { escaped = 0; continue; }
      if (quoted) {
        if (c == '\\') escaped = 1;
        else if (c == '"') quoted = 0;
        continue;
      }
      if (c == '"') { quoted = 1; continue; }
      if (c == '#' || (c == '/' && i + 1 < a.end && a.text[i + 1] == '/')) {
        a.end = i;
        break;
      }
    }
    a.at = start;
    if (!pm_asm_parse_line(&a)) {
      if (err_line) *err_line = a.err_line;
      *err_out = a.err ? a.err : "assembly syntax error";
      return 0;
    }
    a.at = next_line;
  }
  return 1;
}

// --- mnemonic assembly output from the emitter's instruction recorder ------

static int pm_asm_rec_before(PmRecEnt* a, PmRecEnt* b) {
  if (a->at != b->at) return a->at < b->at;
  if (a->kind != b->kind) return a->kind == PM_REC_LABEL;
  return a->seq < b->seq;
}

static void pm_asm_sort_rec(PmRecEnt* a, u32 n) {
  for (u32 i = 1; i < n; i++) {
    PmRecEnt v = a[i];
    u32 j = i;
    while (j && pm_asm_rec_before(&v, &a[j - 1])) {
      a[j] = a[j - 1];
      j--;
    }
    a[j] = v;
  }
}

static int pm_asm_text_has(cstr text, cstr needle) {
  if (!text || !needle || !needle[0]) return 0;
  for (u64 i = 0; text[i]; i++) {
    if (text[i] != needle[0]) continue;
    u64 k = 0;
    while (needle[k] && text[i + k] == needle[k]) k++;
    if (!needle[k]) return 1;
  }
  return 0;
}

static void pm_asm_write_sec_switch(PmBuf* b, u32 section) {
  cstr secname = pm_asm_section_name(section);
  pm_emit_byte(b, '\n');
  if (section == PM_SEC_RSRC || section == PM_SEC_DRECTVE) {
    pm_asm_put(b, ".section ");
    pm_asm_put(b, secname);
    pm_asm_put(b, ",\"r\"\n");
  } else {
    pm_asm_put(b, secname);
    pm_emit_byte(b, '\n');
  }
}

static int pm_obj_write_asm_mnemonic(PmObj* o, cstr path, cstr* err_out) {
  *err_out = 0;
  PmRec* r = o ? (PmRec*)o->asm_rec : 0;
  if (!r || r->err) {
    *err_out = r && r->err ? r->err : "no instruction recording is active";
    return 0;
  }
  PmBuf b;
  pm_buf_init(&b, o->arena, 0, 0);
  pm_asm_put(&b, "# cprime AT&T assembly output\n");
  pm_asm_put(&b, "# Mnemonics recorded while the x64 emitter wrote each instruction.\n");

  u32 ns = 0;
  for (u32 i = 0; i < o->nsyms; i++) {
    PmOutSym* s = o->syms[i];
    if (s->defined && s->section >= 1 && s->section < PM_SEC_MAX) ns++;
  }
  PmOutSym** syms = (PmOutSym**)pm_alloc0(
      o->arena, (ns ? ns : 1) * sizeof(PmOutSym*), 8);
  PmOutSym** symtmp = (PmOutSym**)pm_alloc0(
      o->arena, (ns ? ns : 1) * sizeof(PmOutSym*), 8);
  if (!syms || !symtmp) {
    *err_out = "out of memory writing mnemonic assembly";
    return 0;
  }
  u32 sk = 0;
  for (u32 i = 0; i < o->nsyms; i++) {
    PmOutSym* s = o->syms[i];
    if (s->defined && s->section >= 1 && s->section < PM_SEC_MAX) syms[sk++] = s;
  }
  pm_asm_sort_syms(syms, symtmp, ns);

  PmRecEnt* ev = (PmRecEnt*)pm_alloc0(
      o->arena, (r->n ? r->n : 1) * sizeof(PmRecEnt), 8);
  if (!ev) {
    *err_out = "out of memory writing mnemonic assembly";
    return 0;
  }
  for (u32 i = 0; i < r->n; i++) ev[i] = r->v[i];
  pm_asm_sort_rec(ev, r->n);

  u32 si = 0, ei = 0;
  for (u32 section = PM_SEC_TEXT; section < PM_SEC_MAX; section++) {
    u64 len = o->sec[section].n;
    int text = section == PM_SEC_TEXT;
    if (!text) {
      if (!len) {
        while (si < ns && syms[si]->section == section)
          pm_asm_write_symbol_header(&b, syms[si++]);
        continue;
      }
    }
    pm_asm_write_sec_switch(&b, section);
    if (!text) {
      u32 nr = 0;
      for (u32 i = 0; i < o->nrel; i++)
        if (o->rel[i].section == section) nr++;
      PmReloc* rels = (PmReloc*)pm_alloc0(
          o->arena, (nr ? nr : 1) * sizeof(PmReloc), 8);
      PmReloc* reltmp = (PmReloc*)pm_alloc0(
          o->arena, (nr ? nr : 1) * sizeof(PmReloc), 8);
      if (!rels || !reltmp) {
        *err_out = "out of memory writing mnemonic assembly";
        return 0;
      }
      u32 rk = 0;
      for (u32 i = 0; i < o->nrel; i++)
        if (o->rel[i].section == section) rels[rk++] = o->rel[i];
      pm_asm_sort_rels(rels, reltmp, nr);
      u64 at = 0;
      u32 rp = 0;
      for (;;) {
        while (si < ns && syms[si]->section == section
               && syms[si]->offset == at)
          pm_asm_write_symbol_header(&b, syms[si++]);
        if (at >= len) break;
        if (rp < nr && rels[rp].at == at) {
          u32 width = pm_asm_rel_width(rels[rp].kind);
          if (!width) {
            *err_out = "unknown relocation kind in assembly output";
            return 0;
          }
          pm_asm_write_reloc(&b, o, &rels[rp++]);
          at += width;
          continue;
        }
        u64 next = len;
        if (si < ns && syms[si]->section == section
            && syms[si]->offset < next) next = syms[si]->offset;
        if (rp < nr && rels[rp].at < next) next = rels[rp].at;
        if (next > at + 16) next = at + 16;
        if (section == PM_SEC_BSS) {
          pm_asm_put(&b, ".zero ");
          pm_asm_put_u64(&b, next - at);
          pm_emit_byte(&b, '\n');
        } else {
          pm_asm_put(&b, ".byte ");
          for (u64 i = at; i < next; i++) {
            if (i != at) pm_asm_put(&b, ", ");
            pm_asm_put_hex_byte(&b, o->sec[section].p[i]);
          }
          pm_emit_byte(&b, '\n');
        }
        at = next;
      }
      while (si < ns && syms[si]->section == section)
        pm_asm_write_symbol_header(&b, syms[si++]);
      continue;
    }

    // Text is driven by the recorded instruction stream.  Anything the direct
    // emitter wrote without a high-level helper (a tiny runtime stub or a data
    // island inside .text) appears as an exact .byte gap, so the result stays
    // complete and round-trippable.
    u64 at = 0;
    u64 ev_bytes = 0;
    for (; ev_bytes < r->n && ev[ev_bytes].at < len; ev_bytes++) {
      if (ev[ev_bytes].at + ev[ev_bytes].len > len) {
        *err_out = "recorded instruction lies outside .text";
        return 0;
      }
    }
    while (at < len || si < ns || ei < ev_bytes) {
      while (si < ns && syms[si]->section == section
             && syms[si]->offset == at)
        pm_asm_write_symbol_header(&b, syms[si++]);
      while (ei < ev_bytes && ev[ei].at == at && ev[ei].kind == PM_REC_LABEL) {
        pm_asm_put(&b, ev[ei].text);
        pm_asm_put(&b, ":\n");
        ei++;
      }
      if (at >= len) break;
      if (ei < ev_bytes && ev[ei].at == at && ev[ei].kind == PM_REC_INSN) {
        // Relocations named by this recorded operand are produced by the
        // assembler when it encodes the instruction.  Every x64 text emission
        // path funnels through a helper that includes the symbol.
        pm_asm_put(&b, ev[ei].text);
        pm_emit_byte(&b, '\n');
        u64 next = at + ev[ei].len;
        if (next > len) next = len;
        at = next;
        ei++;
        continue;
      }
      // Raw gap: stop at the next symbol, label/instruction, or relocation.
      u64 next = len;
      if (si < ns && syms[si]->section == section
          && syms[si]->offset > at && syms[si]->offset < next)
        next = syms[si]->offset;
      if (ei < ev_bytes && ev[ei].at > at && ev[ei].at < next)
        next = ev[ei].at;
      for (u32 q = 0; q < o->nrel; q++) {
        PmReloc* rr = &o->rel[q];
        if (rr->section == section && rr->at >= at && rr->at < next)
          next = rr->at;
      }
      if (next > at + 16) next = at + 16;
      if (next > at) {
        pm_asm_put(&b, ".byte ");
        for (u64 i = at; i < next; i++) {
          if (i != at) pm_asm_put(&b, ", ");
          pm_asm_put_hex_byte(&b, o->sec[section].p[i]);
        }
        pm_emit_byte(&b, '\n');
        at = next;
        continue;
      }
      // A relocation in an unrecorded gap is emitted in the byte vocabulary.
      int emitted = 0;
      for (u32 q = 0; q < o->nrel; q++) {
        PmReloc* rr = &o->rel[q];
        if (rr->section != section || rr->at != at) continue;
        u32 width = pm_asm_rel_width(rr->kind);
        if (!width) {
          *err_out = "unknown relocation kind in assembly output";
          return 0;
        }
        pm_asm_write_reloc(&b, o, rr);
        at += width;
        emitted = 1;
        break;
      }
      if (!emitted) {
        *err_out = "assembly recorder lost track of .text";
        return 0;
      }
    }
  }
  if (b.overflow) {
    *err_out = "out of memory writing mnemonic assembly";
    return 0;
  }
  if (!pm_write_file(path, b.p, b.n)) {
    *err_out = "cannot write the assembly file";
    return 0;
  }
  return 1;
}
