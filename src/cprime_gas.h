// cprime - x86-64 AT&T/GAS mnemonic assembler.
//
// This is deliberately a real two-phase assembler rather than a byte decoder:
// it parses expressions and operands into a small instruction shape, encodes
// them through the x64 addressing rules, relaxes local branches to a fixed
// point, and emits COFF relocations through the same module model the compiler
// uses.  It serves both standalone `.s`/`.S` files and inline assembly.

typedef struct CprimeGasVal {
  i64  v;       // resolved value when known (base + addend for a symbol)
  cstr sym;
  i64  add;
  i64  sym_v;   // the symbol's own resolved value, if known
  u32  section;
  u8   has_sym;
  u8   known;
  u8   pc_rel;
  u8   at_dot;
  u8   deferred;
} CprimeGasVal;

typedef struct CprimeGasSym {
  cstr name;
  u32  section;
  u64  off;
  i64  abs;
  u8   defined;
  u8   is_abs;
  u32  next;
} CprimeGasSym;

typedef struct CprimeGasSet {
  cstr  name;
  CprimeGasVal val;
} CprimeGasSet;

typedef struct CprimeGasBranch {
  i64 delta;
  u8  valid;
  u8  short_ok;
  u8  selected;
} CprimeGasBranch;

typedef struct CprimeGasState {
  CprimeArena*    arena;
  CprimeGasSym*   syms;
  u32         nsyms;
  u32         symcap;
  CprimeGasSet*   sets;
  u32         nsets;
  u32         setcap;
  u32*        sym_hash;
  u32         sym_hash_cap;
  CprimeGasBranch* branches;
  u32          nbranches;
  u32          branchcap;
  u32          err_pass;
  cstr         err;
  u32          err_line;
  u64          prev_sig;
} CprimeGasState;

typedef struct CprimeGas {
  CprimeObj*       obj;
  CprimeArena*     arena;
  CprimeGasState*  state;
  const char*  text;
  u64          len;
  u64          line;
  u64          pass;
  u32          section;
  u32          previous;
  u32          sec_stack[32];
  u32          nsec_stack;
  u32          pending_pfx;
  cstr         err;
  u32          err_line;
  u32          branch_no;
  u32*         num_count;
  u32          local_serial;
  CprimeGasSet*    cur_sets;
  u32          ncur_sets;
  u32          cur_setcap;
  i64          layout_saved[CPRIME_SEC_MAX];
  u8           final_pass;
  const char*  stmt;
  const char*  stmt_end;
} CprimeGas;

enum {
  CPRIME_GAS_OK = 0,
  CPRIME_GAS_REG = 1,
  CPRIME_GAS_SEG = 2,
  CPRIME_GAS_MEM = 3,
  CPRIME_GAS_IMM = 4,
  CPRIME_GAS_EXPR = 5
};

enum {
  CPRIME_GAS_CLASS_GPR = 1,
  CPRIME_GAS_CLASS_XMM,
  CPRIME_GAS_CLASS_MMX,
  CPRIME_GAS_CLASS_ST,
  CPRIME_GAS_CLASS_SEG
};

typedef struct CprimeGasOp {
  u8        kind;
  u8        cls;
  u8        width;
  u8        high;
  u8        indirect;
  u8        seg;
  u8        seg_prefix;
  u8        scale;
  int       reg;
  int       base;
  int       index;
  i32       disp_i;
  CprimeGasVal  val;
} CprimeGasOp;

typedef struct CprimeGasFix {
  u32  at;
  u32  kind;
  cstr sym;
  i64  addend;
} CprimeGasFix;

typedef struct CprimeGasEnc {
  u8        b[96];
  u32       n;
  CprimeGasFix  fix[4];
  u32       nfix;
  int       bad;
} CprimeGasEnc;

typedef struct CprimeGasRm {
  u8   mod;          // 3 for register, else memory mode 0/1/2
  u8   reg;
  u8   rm;
  u8   sib;
  u8   has_sib;
  u8   rex_r;
  u8   rex_x;
  u8   rex_b;
  u8   force_rex;
  u8   high_rm;
  u8   high_reg;
  u8   disp_bytes;
  u8   rip_rel;
  i32  disp;
  cstr sym;
  i64  addend;
  u8   seg_prefix;
  u8   addr_prefix;
} CprimeGasRm;

static int cprime_gas_eq(cstr a, cstr b) {
  if (!a || !b) return 0;
  u64 i = 0;
  while (a[i] && a[i] == b[i]) i++;
  return a[i] == b[i];
}

static int cprime_gas_is_ident(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
         || (c >= '0' && c <= '9') || c == '_' || c == '.' || c == '$'
         || c == '?' || c == '@';
}

static cstr cprime_gas_dupn(CprimeGas* a, const char* s, u64 n) {
  char* p = (char*)cprime_alloc(a->arena, n + 1, 1);
  if (!p) {
    if (!a->err) a->err = "out of memory in assembler";
    return "";
  }
  for (u64 i = 0; i < n; i++) p[i] = s[i];
  p[n] = 0;
  return p;
}

static int cprime_gas_err(CprimeGas* a, u64 line, cstr msg) {
  if (!a->err) {
    a->err = msg;
    a->err_line = (u32)(line ? line : a->line ? a->line : 1);
  }
  return 0;
}

static void cprime_gas_skip(CprimeGas* a) {
  while (a->stmt < a->stmt_end
         && (*a->stmt == ' ' || *a->stmt == '\t' || *a->stmt == '\r'))
    a->stmt++;
}

static int cprime_gas_eatc(CprimeGas* a, char c) {
  cprime_gas_skip(a);
  if (a->stmt < a->stmt_end && *a->stmt == c) {
    a->stmt++;
    return 1;
  }
  return 0;
}

static int cprime_gas_end(CprimeGas* a) {
  cprime_gas_skip(a);
  return a->stmt >= a->stmt_end || !*a->stmt;
}

static cstr cprime_gas_ident(CprimeGas* a) {
  cprime_gas_skip(a);
  const char* s = a->stmt;
  while (a->stmt < a->stmt_end && cprime_gas_is_ident(*a->stmt)) a->stmt++;
  if (a->stmt == s) return 0;
  return cprime_gas_dupn(a, s, (u64)(a->stmt - s));
}

static CprimeGasEnc* cprime_gas_enc_zero(CprimeGasEnc* e) {
  e->n = 0;
  e->nfix = 0;
  e->bad = 0;
  return e;
}

static void cprime_gas_byte(CprimeGasEnc* e, u8 v) {
  if (e->n >= sizeof(e->b)) { e->bad = 1; return; }
  e->b[e->n++] = v;
}

static void cprime_gas_put_le(CprimeGasEnc* e, u64 v, u32 n) {
  for (u32 i = 0; i < n; i++) cprime_gas_byte(e, (u8)(v >> (8 * i)));
}

static void cprime_gas_fix(CprimeGasEnc* e, u32 kind, cstr sym, i64 addend) {
  if (e->nfix >= 4) { e->bad = 1; return; }
  CprimeGasFix* f = &e->fix[e->nfix++];
  f->at = e->n;
  f->kind = kind;
  f->sym = sym;
  f->addend = addend;
}

static CprimeGasVal cprime_gas_vnum(i64 v) {
  CprimeGasVal r;
  r.v = v; r.sym = 0; r.add = 0; r.sym_v = 0; r.section = 0;
  r.has_sym = 0; r.known = 1; r.pc_rel = 0; r.at_dot = 0; r.deferred = 0;
  return r;
}

static CprimeGasVal cprime_gas_vsym(cstr name, u32 section, i64 off, int known) {
  CprimeGasVal r;
  r.v = known ? off : 0;
  r.sym = name;
  r.add = 0;
  r.sym_v = known ? off : 0;
  r.section = section;
  r.has_sym = 1;
  r.known = (u8)(known ? 1 : 0);
  r.pc_rel = 0;
  r.at_dot = 0;
  r.deferred = 0;
  return r;
}

static CprimeGasState* cprime_gas_state_new(CprimeArena* a) {
  CprimeGasState* s = (CprimeGasState*)cprime_alloc0(a, sizeof(CprimeGasState), 8);
  if (s) {
    s->arena = a;
    s->sym_hash_cap = 1024;
    s->sym_hash = (u32*)cprime_alloc0(a, s->sym_hash_cap * sizeof(u32), 8);
    if (!s->sym_hash) return 0;
  }
  return s;
}

static cstr cprime_gas_state_keep(CprimeGasState* st, cstr s) {
  if (!s) return 0;
  u64 n = 0;
  while (s[n]) n++;
  char* p = (char*)cprime_alloc(st->arena, n + 1, 1);
  if (!p) return 0;
  for (u64 i = 0; i <= n; i++) p[i] = s[i];
  return p;
}

static void cprime_gas_state_rehash(CprimeGasState* st, u32 cap) {
  u32* h = (u32*)cprime_alloc0(st->arena, (u64)cap * sizeof(u32), 8);
  if (!h) return;
  for (u32 i = 0; i < st->nsyms; i++) {
    u32 b = cprime_obj_hash(st->syms[i].name) & (cap - 1);
    st->syms[i].next = h[b];
    h[b] = i + 1;
  }
  st->sym_hash = h;
  st->sym_hash_cap = cap;
}

static int cprime_gas_state_sym_set(CprimeGasState* st, cstr name, u32 section,
                             u64 off, i64 abs, int is_abs) {
  if (!st) return 0;
  u32 b = cprime_obj_hash(name) & (st->sym_hash_cap - 1);
  for (u32 i = st->sym_hash[b]; i; ) {
    CprimeGasSym* s = &st->syms[i - 1];
    if (cprime_gas_eq(s->name, name)) {
      s->section = section;
      s->off = off;
      s->abs = abs;
      s->defined = 1;
      s->is_abs = (u8)(is_abs ? 1 : 0);
      return 1;
    }
    i = s->next;
  }
  if ((st->nsyms + 1) * 2 >= st->sym_hash_cap) {
    cprime_gas_state_rehash(st, st->sym_hash_cap * 2);
    b = cprime_obj_hash(name) & (st->sym_hash_cap - 1);
  }
  if (st->nsyms >= st->symcap) {
    u32 cap = st->symcap ? st->symcap * 2 : 256;
    CprimeGasSym* p = (CprimeGasSym*)cprime_alloc(st->arena,
                                      (u64)cap * sizeof(CprimeGasSym), 8);
    if (!p) return 0;
    for (u32 i = 0; i < st->nsyms; i++) p[i] = st->syms[i];
    st->syms = p;
    st->symcap = cap;
  }
  CprimeGasSym* s = &st->syms[st->nsyms];
  s->name = cprime_gas_state_keep(st, name);
  if (!s->name) return 0;
  st->nsyms++;
  s->section = section;
  s->off = off;
  s->abs = abs;
  s->defined = 1;
  s->is_abs = (u8)(is_abs ? 1 : 0);
  s->next = st->sym_hash[b];
  st->sym_hash[b] = st->nsyms;
  return 1;
}

static CprimeGasSym* cprime_gas_state_sym_find(CprimeGasState* st, cstr name) {
  if (!st) return 0;
  u32 b = cprime_obj_hash(name) & (st->sym_hash_cap - 1);
  for (u32 i = st->sym_hash[b]; i; ) {
    CprimeGasSym* s = &st->syms[i - 1];
    if (cprime_gas_eq(s->name, name)) return s;
    i = s->next;
  }
  return 0;
}

static int cprime_gas_state_set_put(CprimeGasState* st, cstr name, CprimeGasVal v) {
  if (!st) return 0;
  for (u32 i = 0; i < st->nsets; i++) {
    if (cprime_gas_eq(st->sets[i].name, name)) {
      if (v.sym) {
        v.sym = cprime_gas_state_keep(st, v.sym);
        if (!v.sym) return 0;
      }
      st->sets[i].val = v;
      return 1;
    }
  }
  if (st->nsets >= st->setcap) {
    u32 cap = st->setcap ? st->setcap * 2 : 128;
    CprimeGasSet* p = (CprimeGasSet*)cprime_alloc(st->arena,
                                      (u64)cap * sizeof(CprimeGasSet), 8);
    if (!p) return 0;
    for (u32 i = 0; i < st->nsets; i++) p[i] = st->sets[i];
    st->sets = p;
    st->setcap = cap;
  }
  st->sets[st->nsets].name = cprime_gas_state_keep(st, name);
  if (!st->sets[st->nsets].name) return 0;
  if (v.sym) {
    v.sym = cprime_gas_state_keep(st, v.sym);
    if (!v.sym) return 0;
  }
  st->sets[st->nsets].val = v;
  st->nsets++;
  return 1;
}

static CprimeGasSet* cprime_gas_state_set_find(CprimeGasState* st, cstr name) {
  if (!st) return 0;
  for (u32 i = 0; i < st->nsets; i++)
    if (cprime_gas_eq(st->sets[i].name, name)) return &st->sets[i];
  return 0;
}

static CprimeGasSet* cprime_gas_current_set(CprimeGas* a, cstr name) {
  for (u32 i = 0; i < a->ncur_sets; i++) {
    if (cprime_gas_eq(a->cur_sets[i].name, name)) return &a->cur_sets[i];
  }
  return 0;
}

static CprimeGasSet* cprime_gas_prior_set(CprimeGas* a, cstr name) {
  return cprime_gas_state_set_find(a->state, name);
}

static CprimeGasVal cprime_gas_lookup(CprimeGas* a, cstr name) {
  if (cprime_gas_eq(name, ".")) return cprime_gas_vnum((i64)a->obj->sec[a->section].n);
  CprimeGasSet* cv = cprime_gas_current_set(a, name);
  if (cv && !cv->val.has_sym) return cv->val;
  CprimeOutSym* s = cprime_obj_sym_find(a->obj, name);
  if (s && s->defined && s->section >= 1 && s->section < CPRIME_SEC_MAX)
    return cprime_gas_vsym(name, s->section, (i64)s->offset, 1);
  if (cv || (cv = cprime_gas_prior_set(a, name)) != 0) {
    CprimeGasVal v = cv->val;
    if (v.has_sym) {
      CprimeGasSym* ps = cprime_gas_state_sym_find(a->state, v.sym);
      if (ps && ps->defined) {
        v.known = 1;
        if (!ps->is_abs) {
          v.section = ps->section;
          v.v = (i64)ps->off + v.add;
        } else {
          v.v = ps->abs + v.add;
          v.has_sym = 0;
          v.sym = 0;
          v.add = 0;
        }
      }
    }
    return v;
  }
  CprimeGasSym* ps = cprime_gas_state_sym_find(a->state, name);
  if (ps && ps->defined) {
    if (ps->is_abs) return cprime_gas_vnum(ps->abs);
    return cprime_gas_vsym(name, ps->section, (i64)ps->off, 1);
  }
  return cprime_gas_vsym(name, 0, 0, 0);
}

// --- expressions ------------------------------------------------------------

static cstr cprime_gas_read_name_any(CprimeGas* a, int* quoted);
static int cprime_gas_expr_or(CprimeGas* a, CprimeGasVal* out, u64 line);

static int cprime_gas_number(CprimeGas* a, CprimeGasVal* out) {
  const char* s = a->stmt;
  if (s >= a->stmt_end) return 0;
  if (*s == '\'') {
    a->stmt++;
    if (a->stmt >= a->stmt_end) return cprime_gas_err(a, a->line, "unterminated character constant");
    u8 c = (u8)*a->stmt++;
    if (c == '\\' && a->stmt < a->stmt_end) {
      c = (u8)*a->stmt++;
      if (c == 'n') c = '\n';
      else if (c == 'r') c = '\r';
      else if (c == 't') c = '\t';
      else if (c == '0') c = 0;
      else if (c == 'x' && a->stmt + 2 <= a->stmt_end) {
        u32 v = 0;
        for (u32 k = 0; k < 2; k++) {
          char h = *a->stmt++;
          u32 d = h >= '0' && h <= '9' ? (u32)(h - '0')
                 : h >= 'a' && h <= 'f' ? (u32)(h - 'a' + 10)
                 : h >= 'A' && h <= 'F' ? (u32)(h - 'A' + 10) : 0;
          v = v * 16 + d;
        }
        c = (u8)v;
      }
    }
    if (a->stmt >= a->stmt_end || *a->stmt != '\'')
      return cprime_gas_err(a, a->line, "unterminated character constant");
    a->stmt++;
    *out = cprime_gas_vnum(c);
    return 1;
  }
  if (!(*s >= '0' && *s <= '9')) return 0;
  // Numeric local label references: 1f, 2b, ... (decimal only).
  const char* q = s;
  while (q < a->stmt_end && *q >= '0' && *q <= '9') q++;
  if (q < a->stmt_end && (*q == 'f' || *q == 'b')
      && (q + 1 == a->stmt_end || !cprime_gas_is_ident(q[1]))) {
    u32 num = 0;
    for (const char* p = s; p < q; p++) num = num * 10 + (u32)(*p - '0');
    if (num >= 1000) return cprime_gas_err(a, a->line, "numeric label is too large");
    u32 ord = (*q == 'f') ? a->num_count[num] + 1 : a->num_count[num];
    CprimeRTxt t;
    cprime_rt_init(&t);
    cprime_rt_puts(&t, ".Lcprime_num_");
    cprime_rt_u64(&t, num);
    cprime_rt_ch(&t, '_');
    cprime_rt_u64(&t, ord);
    cstr name = cprime_gas_dupn(a, t.s, t.n);
    a->stmt = q + 1;
    CprimeGasVal v = cprime_gas_lookup(a, name);
    if (!v.has_sym) v = cprime_gas_vsym(name, 0, 0, 0);
    *out = v;
    return 1;
  }
  u64 base = 10;
  if (s + 2 <= a->stmt_end && s[0] == '0'
      && (s[1] == 'x' || s[1] == 'X')) {
    base = 16; a->stmt += 2;
  } else if (s + 2 <= a->stmt_end && s[0] == '0'
             && (s[1] == 'b' || s[1] == 'B')) {
    base = 2; a->stmt += 2;
  } else if (s + 2 <= a->stmt_end && s[0] == '0'
             && (s[1] == 'o' || s[1] == 'O')) {
    base = 8; a->stmt += 2;
  } else if (*s == '0' && s + 1 < a->stmt_end && s[1] >= '0' && s[1] <= '7') {
    base = 8;
  }
  u64 v = 0;
  u32 nd = 0;
  while (a->stmt < a->stmt_end) {
    char c = *a->stmt;
    u32 d = 99;
    if (c >= '0' && c <= '9') d = (u32)(c - '0');
    else if (c >= 'a' && c <= 'f') d = (u32)(c - 'a' + 10);
    else if (c >= 'A' && c <= 'F') d = (u32)(c - 'A' + 10);
    if (d >= base) break;
    v = v * base + d;
    nd++;
    a->stmt++;
  }
  if (!nd) return cprime_gas_err(a, a->line, "malformed number");
  *out = cprime_gas_vnum((i64)v);
  return 1;
}

static int cprime_gas_expr_primary(CprimeGas* a, CprimeGasVal* out, u64 line) {
  cprime_gas_skip(a);
  if (a->stmt >= a->stmt_end) return cprime_gas_err(a, line, "expected an expression");
  if (*a->stmt == '(') {
    a->stmt++;
    CprimeGasVal v;
    if (!cprime_gas_expr_or(a, &v, line)) return 0;
    cprime_gas_skip(a);
    if (a->stmt >= a->stmt_end || *a->stmt != ')')
      return cprime_gas_err(a, line, "expected ')' in expression");
    a->stmt++;
    *out = v;
    return 1;
  }
  if (*a->stmt == '"') {
    cstr name = cprime_gas_read_name_any(a, 0);
    if (!name) return cprime_gas_err(a, line, "malformed quoted symbol");
    *out = cprime_gas_lookup(a, name);
    if (cprime_gas_eq(name, ".")) out->at_dot = 1;
    return 1;
  }
  CprimeGasVal n;
  const char* save = a->stmt;
  if (cprime_gas_number(a, &n)) { *out = n; return 1; }
  if (a->err) return 0;
  a->stmt = save;
  if ((*a->stmt == '.' && (a->stmt + 1 >= a->stmt_end
                           || !cprime_gas_is_ident(a->stmt[1])))
      || cprime_gas_is_ident(*a->stmt)) {
    cstr name = cprime_gas_ident(a);
    if (!name) return cprime_gas_err(a, line, "expected a symbol");
    *out = cprime_gas_lookup(a, name);
    if (cprime_gas_eq(name, ".")) out->at_dot = 1;
    return 1;
  }
  return cprime_gas_err(a, line, "malformed expression");
}

static int cprime_gas_expr_unary(CprimeGas* a, CprimeGasVal* out, u64 line) {
  cprime_gas_skip(a);
  if (a->stmt < a->stmt_end && (*a->stmt == '+' || *a->stmt == '-'
                                || *a->stmt == '~' || *a->stmt == '!')) {
    char op = *a->stmt++;
    CprimeGasVal v;
    if (!cprime_gas_expr_unary(a, &v, line)) return 0;
    if (op == '+') { *out = v; return 1; }
    if (op == '-') {
      if (v.has_sym) return cprime_gas_err(a, line, "cannot negate a relocatable value");
      v.v = -v.v;
      *out = v;
      return 1;
    }
    if (v.has_sym) return cprime_gas_err(a, line, "bitwise operator on a relocatable value");
    out->has_sym = 0; out->sym = 0; out->add = 0; out->sym_v = 0; out->known = 1;
    out->pc_rel = 0; out->at_dot = 0; out->deferred = 0;
    out->v = op == '~' ? ~v.v : !v.v;
    return 1;
  }
  return cprime_gas_expr_primary(a, out, line);
}

static int cprime_gas_expr_mul(CprimeGas* a, CprimeGasVal* out, u64 line) {
  CprimeGasVal l, r;
  if (!cprime_gas_expr_unary(a, &l, line)) return 0;
  for (;;) {
    cprime_gas_skip(a);
    char op = 0;
    if (a->stmt < a->stmt_end && (*a->stmt == '*' || *a->stmt == '/'
                                  || *a->stmt == '%')) op = *a->stmt;
    if (!op) break;
    a->stmt++;
    if (!cprime_gas_expr_unary(a, &r, line)) return 0;
    if (l.has_sym || r.has_sym)
      return cprime_gas_err(a, line, "relocatable expression cannot be multiplied");
    if ((op == '/' || op == '%') && !r.v)
      return cprime_gas_err(a, line, "division by zero in expression");
    if (op == '*') l.v *= r.v;
    else if (op == '/') l.v /= r.v;
    else l.v %= r.v;
  }
  *out = l;
  return 1;
}

static int cprime_gas_expr_add(CprimeGas* a, CprimeGasVal* out, u64 line) {
  CprimeGasVal l, r;
  if (!cprime_gas_expr_mul(a, &l, line)) return 0;
  for (;;) {
    cprime_gas_skip(a);
    char op = 0;
    if (a->stmt < a->stmt_end && (*a->stmt == '+' || *a->stmt == '-')) {
      if (*a->stmt == '+' && a->stmt + 1 < a->stmt_end
          && (a->stmt[1] == '+' || a->stmt[1] == '=')) break;
      if (*a->stmt == '-' && a->stmt + 1 < a->stmt_end
          && (a->stmt[1] == '-' || a->stmt[1] == '>')) break;
      op = *a->stmt;
    }
    if (!op) break;
    a->stmt++;
    if (!cprime_gas_expr_mul(a, &r, line)) return 0;
    if (op == '+') {
      if (l.has_sym && r.has_sym)
        return cprime_gas_err(a, line, "cannot add two relocatable symbols");
      if (r.has_sym && !l.has_sym) {
        r.add += l.v;
        if (r.known) r.v += l.v;
        l = r;
      } else if (l.has_sym) {
        l.add += r.v;
        if (l.known) l.v += r.v;
      } else {
        if (!l.deferred) l.v += r.v;
      }
      l.at_dot = 0;
    } else {
      if (!r.has_sym) {
        if (l.has_sym && r.at_dot) {
          // `symbol - .` is the PC-relative vocabulary written by -Sbytes.
          // The assembler emits REL32 and keeps the explicit trailing addend.
          l.pc_rel = 1;
        } else if (l.has_sym) {
          l.add -= r.v;
          if (l.known) l.v -= r.v;
        } else if (l.deferred) {
          // Still waiting for both labels of a first-pass forward difference.
        } else l.v -= r.v;
      } else if (l.has_sym) {
        if (!l.known || !r.known) {
          if (a->pass > 1)
            return cprime_gas_err(a, line,
                           "difference of symbols needs two labels in one section");
          l = cprime_gas_vnum(0);
          l.known = 0;
          l.deferred = 1;
        } else {
          if (l.section != r.section)
            return cprime_gas_err(a, line,
                           "difference of symbols needs two labels in one section");
          i64 dv = l.v - r.v;
          l = cprime_gas_vnum(dv);
        }
      } else if (r.known && r.section == a->section) {
        l = cprime_gas_vnum(l.v - r.v);
      } else {
        return cprime_gas_err(a, line, "cannot subtract a relocatable symbol from a number");
      }
      l.at_dot = 0;
    }
  }
  *out = l;
  return 1;
}

static int cprime_gas_expr_shift(CprimeGas* a, CprimeGasVal* out, u64 line) {
  CprimeGasVal l, r;
  if (!cprime_gas_expr_add(a, &l, line)) return 0;
  for (;;) {
    cprime_gas_skip(a);
    int dir = 0;
    if (a->stmt + 1 < a->stmt_end && a->stmt[0] == '<' && a->stmt[1] == '<') dir = 1;
    else if (a->stmt + 1 < a->stmt_end && a->stmt[0] == '>' && a->stmt[1] == '>') dir = -1;
    if (!dir) break;
    a->stmt += 2;
    if (!cprime_gas_expr_add(a, &r, line)) return 0;
    if (l.has_sym || r.has_sym) return cprime_gas_err(a, line, "invalid shift in relocatable expression");
    l.v = dir > 0 ? l.v << r.v : l.v >> r.v;
    l.at_dot = 0; l.pc_rel = 0; l.deferred = 0;
  }
  *out = l;
  return 1;
}

static int cprime_gas_expr_and(CprimeGas* a, CprimeGasVal* out, u64 line) {
  CprimeGasVal l, r;
  if (!cprime_gas_expr_shift(a, &l, line)) return 0;
  for (;;) {
    cprime_gas_skip(a);
    if (a->stmt >= a->stmt_end || *a->stmt != '&' ||
        (a->stmt + 1 < a->stmt_end && a->stmt[1] == '&')) break;
    a->stmt++;
    if (!cprime_gas_expr_shift(a, &r, line)) return 0;
    if (l.has_sym || r.has_sym) return cprime_gas_err(a, line, "invalid '&' in relocatable expression");
    l.v &= r.v;
    l.at_dot = 0; l.pc_rel = 0; l.deferred = 0;
  }
  *out = l;
  return 1;
}

static int cprime_gas_expr_xor(CprimeGas* a, CprimeGasVal* out, u64 line) {
  CprimeGasVal l, r;
  if (!cprime_gas_expr_and(a, &l, line)) return 0;
  for (;;) {
    cprime_gas_skip(a);
    if (a->stmt >= a->stmt_end || *a->stmt != '^') break;
    a->stmt++;
    if (!cprime_gas_expr_and(a, &r, line)) return 0;
    if (l.has_sym || r.has_sym) return cprime_gas_err(a, line, "invalid '^' in relocatable expression");
    l.v ^= r.v;
    l.at_dot = 0; l.pc_rel = 0; l.deferred = 0;
  }
  *out = l;
  return 1;
}

static int cprime_gas_expr_or(CprimeGas* a, CprimeGasVal* out, u64 line) {
  CprimeGasVal l, r;
  if (!cprime_gas_expr_xor(a, &l, line)) return 0;
  for (;;) {
    cprime_gas_skip(a);
    if (a->stmt >= a->stmt_end || *a->stmt != '|') break;
    a->stmt++;
    if (!cprime_gas_expr_xor(a, &r, line)) return 0;
    if (l.has_sym || r.has_sym) return cprime_gas_err(a, line, "invalid '|' in relocatable expression");
    l.v |= r.v;
    l.at_dot = 0; l.pc_rel = 0; l.deferred = 0;
  }
  *out = l;
  return 1;
}

static int cprime_gas_expr(CprimeGas* a, CprimeGasVal* out, u64 line) {
  return cprime_gas_expr_or(a, out, line);
}

// A bounded expression, used for a memory displacement before `(`.
static int cprime_gas_expr_range(CprimeGas* a, const char* s, const char* e,
                          i64* out, u64 line) {
  const char* save_s = a->stmt;
  const char* save_e = a->stmt_end;
  cstr save_err = a->err;
  a->stmt = s;
  a->stmt_end = e;
  CprimeGasVal v;
  int ok = cprime_gas_expr(a, &v, line);
  if (ok) {
    cprime_gas_skip(a);
    if (a->stmt != a->stmt_end) ok = cprime_gas_err(a, line, "trailing text in displacement");
    else if (v.has_sym) {
      // The caller needs the symbolic value, so use a second form below.
      *out = v.v;
      ok = 2;
    } else *out = v.v;
  }
  a->stmt = save_s;
  a->stmt_end = save_e;
  if (!ok && a->err == save_err && !save_err) a->err = 0;
  return ok;
}

static int cprime_gas_expr_range_val(CprimeGas* a, const char* s, const char* e,
                              CprimeGasVal* out, u64 line) {
  const char* save_s = a->stmt;
  const char* save_e = a->stmt_end;
  a->stmt = s;
  a->stmt_end = e;
  int ok = cprime_gas_expr(a, out, line);
  if (ok) {
    cprime_gas_skip(a);
    if (a->stmt != a->stmt_end) ok = cprime_gas_err(a, line, "trailing text in expression");
  }
  a->stmt = save_s;
  a->stmt_end = save_e;
  return ok;
}

static int cprime_gas_expr_required(CprimeGas* a, CprimeGasVal* out) {
  if (!cprime_gas_expr(a, out, a->line)) return 0;
  return 1;
}

// --- operands ---------------------------------------------------------------

static int cprime_gas_reg_name(cstr s, CprimeGasOp* op) {
  static const cstr r64[16] = {
    "rax","rcx","rdx","rbx","rsp","rbp","rsi","rdi",
    "r8","r9","r10","r11","r12","r13","r14","r15"
  };
  static const cstr r32[16] = {
    "eax","ecx","edx","ebx","esp","ebp","esi","edi",
    "r8d","r9d","r10d","r11d","r12d","r13d","r14d","r15d"
  };
  static const cstr r16[16] = {
    "ax","cx","dx","bx","sp","bp","si","di",
    "r8w","r9w","r10w","r11w","r12w","r13w","r14w","r15w"
  };
  static const cstr r8[16] = {
    "al","cl","dl","bl","spl","bpl","sil","dil",
    "r8b","r9b","r10b","r11b","r12b","r13b","r14b","r15b"
  };
  static const cstr rh[4] = {"ah","ch","dh","bh"};
  static const cstr seg[6] = {"es","cs","ss","ds","fs","gs"};
  for (int i = 0; i < 16; i++) {
    if (cprime_gas_eq(s, r64[i])) { op->cls = CPRIME_GAS_CLASS_GPR; op->reg = i; op->width = 8; return 1; }
    if (cprime_gas_eq(s, r32[i])) { op->cls = CPRIME_GAS_CLASS_GPR; op->reg = i; op->width = 4; return 1; }
    if (cprime_gas_eq(s, r16[i])) { op->cls = CPRIME_GAS_CLASS_GPR; op->reg = i; op->width = 2; return 1; }
    if (cprime_gas_eq(s, r8[i])) { op->cls = CPRIME_GAS_CLASS_GPR; op->reg = i; op->width = 1; return 1; }
  }
  for (int i = 0; i < 4; i++) {
    if (cprime_gas_eq(s, rh[i])) {
      op->cls = CPRIME_GAS_CLASS_GPR; op->reg = i + 4; op->width = 1; op->high = 1;
      return 1;
    }
  }
  if (s[0] == 'x' && s[1] == 'm' && s[2] == 'm') {
    int v = 0, k = 3, nd = 0;
    while (s[k] >= '0' && s[k] <= '9') { v = v * 10 + (s[k++] - '0'); nd++; }
    if (nd && !s[k] && v < 16) {
      op->cls = CPRIME_GAS_CLASS_XMM; op->reg = v; op->width = 16; return 1;
    }
  }
  if (s[0] == 'm' && s[1] == 'm') {
    int v = 0, k = 2, nd = 0;
    while (s[k] >= '0' && s[k] <= '9') { v = v * 10 + (s[k++] - '0'); nd++; }
    if (nd && !s[k] && v < 8) {
      op->cls = CPRIME_GAS_CLASS_MMX; op->reg = v; op->width = 8; return 1;
    }
  }
  if (cprime_gas_eq(s, "st")) {
    op->cls = CPRIME_GAS_CLASS_ST; op->reg = 0; op->width = 10; return 1;
  }
  for (int i = 0; i < 6; i++) {
    if (cprime_gas_eq(s, seg[i])) {
      op->cls = CPRIME_GAS_CLASS_SEG; op->reg = i; op->width = 2; return 1;
    }
  }
  return 0;
}

static int cprime_gas_is_register(cstr s) {
  CprimeGasOp o;
  u64 n = 0;
  while (s && s[n]) n++;
  u64 z = 0;
  while (z < sizeof(o)) ((u8*)&o)[z++] = 0;
  return cprime_gas_reg_name(s, &o);
}

static int cprime_gas_parse_operand(CprimeGas* a, CprimeGasOp* op, int branch_ctx) {
  u64 z = 0;
  while (z < sizeof(*op)) ((u8*)op)[z++] = 0;
  op->scale = 1;
  op->base = -1;
  op->index = -1;
  cprime_gas_skip(a);
  if (a->stmt >= a->stmt_end) return cprime_gas_err(a, a->line, "expected an operand");
  if (a->stmt < a->stmt_end && *a->stmt == '$') {
    a->stmt++;
    op->kind = CPRIME_GAS_IMM;
    if (!cprime_gas_expr_required(a, &op->val)) return 0;
    return 1;
  }
  if (*a->stmt == '*') {
    a->stmt++;
    op->indirect = 1;
    cprime_gas_skip(a);
  }
  // A segment override is part of the address operand.
  int seg_prefix = 0;
  if (*a->stmt == '%') {
    const char* save = a->stmt;
    a->stmt++;
    cstr rn = cprime_gas_ident(a);
    if (rn && a->stmt < a->stmt_end && *a->stmt == ':') {
      CprimeGasOp so;
      u64 ii = 0;
      while (ii < sizeof(so)) ((u8*)&so)[ii++] = 0;
      if (cprime_gas_reg_name(rn, &so) && so.cls == CPRIME_GAS_CLASS_SEG) {
        seg_prefix = (int)(so.reg == 4 ? 0x64 : so.reg == 5 ? 0x65
                           : so.reg == 0 ? 0x26 : so.reg == 1 ? 0x2E
                           : so.reg == 2 ? 0x36 : 0x3E);
        a->stmt++;
      } else {
        a->stmt = save;
      }
    } else a->stmt = save;
  }

  if (*a->stmt == '%') {
    const char* save = a->stmt;
    a->stmt++;
    cstr rn = cprime_gas_ident(a);
    CprimeGasOp r;
    u64 ii = 0;
    while (ii < sizeof(r)) ((u8*)&r)[ii++] = 0;
    // `%st(N)`
    if (rn && cprime_gas_eq(rn, "st") && a->stmt < a->stmt_end
        && *a->stmt == '(') {
      a->stmt++;
      int v = 0, nd = 0;
      while (a->stmt < a->stmt_end && *a->stmt >= '0' && *a->stmt <= '9') {
        v = v * 10 + (*a->stmt++ - '0'); nd++;
      }
      if (!nd || a->stmt >= a->stmt_end || *a->stmt != ')') {
        a->stmt = save;
        return cprime_gas_err(a, a->line, "malformed x87 register");
      }
      a->stmt++;
      op->kind = CPRIME_GAS_REG;
      op->cls = CPRIME_GAS_CLASS_ST;
      op->reg = v;
      op->width = 10;
      op->seg_prefix = (u8)seg_prefix;
      return 1;
    }
    if (!rn || !cprime_gas_reg_name(rn, &r)) {
      a->stmt = save;
      return cprime_gas_err(a, a->line, "unknown register");
    }
    if (a->stmt < a->stmt_end && *a->stmt == '(') {
      // A register followed by `(` is a memory base, not a register operand.
      a->stmt = save;
    } else {
      if (seg_prefix) return cprime_gas_err(a, a->line, "segment prefix on a register operand");
      *op = r;
      op->kind = CPRIME_GAS_REG;
      return 1;
    }
  }

  // Memory or a bare symbol expression.
  cprime_gas_skip(a);
  const char* start = a->stmt;
  int depth = 0;
  char quote = 0;
  while (a->stmt < a->stmt_end) {
    char c = *a->stmt;
    if (quote) {
      if (c == '\\' && a->stmt + 1 < a->stmt_end) a->stmt += 2;
      else { if (c == quote) quote = 0; a->stmt++; }
      continue;
    }
    if (c == '"' || c == '\'') { quote = c; a->stmt++; continue; }
    if (c == '(') { depth++; a->stmt++; continue; }
    if (c == ')') {
      if (!depth) break;
      depth--;
      a->stmt++;
      continue;
    }
    if (c == ',' && depth == 0) break;
    a->stmt++;
  }
  const char* end = a->stmt;
  while (end > start && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r')) end--;
  if (end == start) return cprime_gas_err(a, a->line, "expected an operand");

  // Find the addressing-mode parenthesis at depth zero.
  const char* lp = 0;
  depth = 0; quote = 0;
  for (const char* p = start; p < end; p++) {
    char c = *p;
    if (quote) {
      if (c == '\\' && p + 1 < end) { p++; continue; }
      if (c == quote) quote = 0;
      continue;
    }
    if (c == '\'' || c == '"') { quote = c; continue; }
    if (c == '(') { lp = p; break; }
  }
  if (!lp) {
    if (branch_ctx && !op->indirect) {
      op->kind = CPRIME_GAS_EXPR;
      if (!cprime_gas_expr_range_val(a, start, end, &op->val, a->line)) return 0;
      return 1;
    }
    op->kind = CPRIME_GAS_MEM;
    op->seg_prefix = (u8)seg_prefix;
    if (!cprime_gas_expr_range_val(a, start, end, &op->val, a->line)) return 0;
    return 1;
  }

  const char* rp = end - 1;
  while (rp > lp && *rp != ')') rp--;
  if (rp <= lp || *rp != ')') return cprime_gas_err(a, a->line, "expected ')' in memory operand");
  op->kind = CPRIME_GAS_MEM;
  op->seg_prefix = (u8)seg_prefix;
  if (lp > start) {
    const char* de = lp;
    while (de > start && (de[-1] == ' ' || de[-1] == '\t')) de--;
    if (de > start) {
      if (!cprime_gas_expr_range_val(a, start, de, &op->val, a->line)) return 0;
    }
  }
  const char* p = lp + 1;
  const char* q = rp;
  while (p < q && (*p == ' ' || *p == '\t')) p++;
  if (p == q) return cprime_gas_err(a, a->line, "empty memory address");
  // Split at most three address components.
  const char* parts[3];
  const char* pend[3];
  u32 np = 0;
  const char* ps = p;
  while (p <= q && np < 3) {
    if (p == q || *p == ',') {
      const char* pe = p;
      while (pe > ps && (pe[-1] == ' ' || pe[-1] == '\t')) pe--;
      parts[np] = ps;
      pend[np] = pe;
      np++;
      p++;
      while (p < q && (*p == ' ' || *p == '\t')) p++;
      ps = p;
    } else p++;
  }
  if (np < 1 || np > 3) return cprime_gas_err(a, a->line, "malformed memory operand");
  for (u32 k = 0; k < np; k++) {
    if (parts[k] == pend[k]) {
      if (k == 0) continue;
      return cprime_gas_err(a, a->line, "empty memory component");
    }
    cstr item = cprime_gas_dupn(a, parts[k], (u64)(pend[k] - parts[k]));
    if (item[0] == '%') {
      CprimeGasOp r;
      u64 ii = 0;
      while (ii < sizeof(r)) ((u8*)&r)[ii++] = 0;
      if (cprime_gas_eq(item, "%rip")) {
        if (k != 0 || np > 1) return cprime_gas_err(a, a->line, "%rip cannot be combined with an index");
        op->base = 16;
        continue;
      }
      if (!cprime_gas_reg_name(item + 1, &r) || r.cls != CPRIME_GAS_CLASS_GPR)
        return cprime_gas_err(a, a->line, "a memory address needs a general register");
      if (k == 0) {
        if (r.reg == 4 && item[1] == 'r' && !item[3]) {
          // %rsp is a real base; the index slot below rejects it separately.
        }
        op->base = r.reg;
      } else if (k == 1) {
        if (r.reg == 4) return cprime_gas_err(a, a->line, "%rsp cannot be an index register");
        op->index = r.reg;
      } else {
        return cprime_gas_err(a, a->line, "too many address registers");
      }
    } else {
      // Scale is the third, numeric component.
      if (k == 2) {
        CprimeGasVal sv;
        if (!cprime_gas_expr_range_val(a, parts[k], pend[k], &sv, a->line)) return 0;
        if (sv.has_sym || (sv.v != 1 && sv.v != 2 && sv.v != 4 && sv.v != 8))
          return cprime_gas_err(a, a->line, "memory scale must be 1, 2, 4, or 8");
        op->scale = (u8)sv.v;
      } else {
        return cprime_gas_err(a, a->line, "malformed memory address");
      }
    }
  }
  return 1;
}

static int cprime_gas_parse_ops(CprimeGas* a, CprimeGasOp* ops, u32 max, u32* nops,
                         int branch_ctx) {
  *nops = 0;
  cprime_gas_skip(a);
  if (cprime_gas_end(a)) return 1;
  for (;;) {
    if (*nops >= max) return cprime_gas_err(a, a->line, "too many instruction operands");
    if (!cprime_gas_parse_operand(a, &ops[(*nops)++], branch_ctx)) return 0;
    cprime_gas_skip(a);
    if (!cprime_gas_eatc(a, ',')) break;
  }
  cprime_gas_skip(a);
  if (!cprime_gas_end(a)) return cprime_gas_err(a, a->line, "trailing text after instruction");
  return 1;
}

// --- x64 encoding helpers ---------------------------------------------------

static void cprime_gas_rm_clear(CprimeGasRm* rm) {
  u64 i = 0;
  while (i < sizeof(*rm)) ((u8*)rm)[i++] = 0;
  rm->reg = 0;
  rm->rm = 0;
  rm->mod = 3;
  rm->force_rex = 0;
}

static void cprime_gas_rm_ext_fixed(CprimeGasRm* rm, int ext) {
  rm->reg = (u8)(ext & 7);
  rm->rex_r = 0;
  rm->high_reg = 0;
}

static void cprime_gas_rm_ext_gpr(CprimeGasRm* rm, int reg, u8 high, u8 width) {
  rm->reg = (u8)(reg & 7);
  rm->rex_r = (u8)((reg & 8) ? 4 : 0);
  rm->high_reg = high;
  (void)width;
  if (!high && reg >= 4 && reg < 8) rm->force_rex = 1;
}

static void cprime_gas_rm_ext_vec(CprimeGasRm* rm, int reg) {
  rm->reg = (u8)(reg & 7);
  rm->rex_r = (u8)((reg & 8) ? 4 : 0);
  rm->high_reg = 0;
}

static int cprime_gas_build_rm(CprimeGas* a, CprimeGasOp* op, CprimeGasRm* rm, u64 line) {
  if (op->kind == CPRIME_GAS_REG) {
    rm->mod = 3;
    rm->rm = (u8)(op->reg & 7);
    rm->high_rm = op->high;
    if (op->cls == CPRIME_GAS_CLASS_GPR) {
      if (op->reg & 8) rm->rex_b = 1;
      if (op->width == 1 && !op->high && op->reg >= 4 && op->reg < 8)
        rm->force_rex = 1;
    } else if (op->cls == CPRIME_GAS_CLASS_XMM) {
      if (op->reg & 8) rm->rex_b = 1;
    } else if (op->cls == CPRIME_GAS_CLASS_MMX) {
      if (op->reg & 8) return cprime_gas_err(a, line, "MMX registers are only %mm0..%mm7");
    }
    return 1;
  }
  if (op->kind != CPRIME_GAS_MEM)
    return cprime_gas_err(a, line, "expected a register or memory operand");
  u8 segp = op->seg_prefix;
  rm->seg_prefix = segp;
  i64 disp = op->val.has_sym ? 0 : op->val.v;
  cstr sym = op->val.has_sym ? op->val.sym : 0;
  i64 add = op->val.add;
  int base = op->base;
  int index = op->index;
  if (base == 16) {
    if (index >= 0) return cprime_gas_err(a, line, "%rip cannot have an index register");
    if (!sym) return cprime_gas_err(a, line, "a RIP-relative operand needs a symbol");
    rm->mod = 0;
    rm->rm = 5;
    rm->disp_bytes = 4;
    rm->rip_rel = 1;
    rm->sym = sym;
    rm->addend = add - 4;
    return 1;
  }
  int need_sib = index >= 0 || base < 0;
  int can_short = !sym;
  if (base < 0) {
    if (!need_sib) need_sib = 1;
    rm->mod = 0;
    rm->rm = 4;
    rm->sib = 0x25;                 // scale 1, no index, no base
    rm->has_sib = 1;
    rm->disp_bytes = 4;
    if (sym) { rm->sym = sym; rm->addend = add; }
    else rm->disp = (i32)disp;
    if (index >= 0) {
      rm->sib = (u8)((rm->sib & 0x3F) | (u8)((index & 7) << 3));
      if (index & 8) rm->rex_x = 2;    // REX.X bit (2), not REX.B (1)
      if (index == 4) return cprime_gas_err(a, line, "%rsp cannot be an index register");
    }
    return 1;
  }
  if (need_sib) {
    if (index == 4) return cprime_gas_err(a, line, "%rsp cannot be an index register");
    rm->rm = 4;
    rm->has_sib = 1;
    u32 sc = op->scale == 2 ? 1 : op->scale == 4 ? 2 : op->scale == 8 ? 3 : 0;
    u32 ix = index >= 0 ? (u32)(index & 7) : 4;
    u32 bs = (u32)(base & 7);
    if (base & 8) rm->rex_b = 1;
    if (index >= 8) rm->rex_x = 2;     // REX.X bit (2), not REX.B (1)
    if (can_short && disp == 0 && bs != 5) {
      rm->mod = 0;
      rm->disp_bytes = 0;
    } else if (can_short && disp >= -128 && disp <= 127) {
      rm->mod = 1;
      rm->disp_bytes = 1;
    } else {
      rm->mod = 2;
      rm->disp_bytes = 4;
    }
    rm->sib = (u8)((sc << 6) | (ix << 3) | bs);
    if (sym) { rm->sym = sym; rm->addend = add; rm->mod = 2; rm->disp_bytes = 4; }
    else rm->disp = (i32)disp;
    return 1;
  }
  if (base == 4) {
    // rsp/r12 need a SIB byte with index=none.
    rm->rm = 4;
    rm->has_sib = 1;
    u32 bs = (u32)(base & 7);
    if (base & 8) rm->rex_b = 1;
    if (can_short && disp == 0) {
      rm->mod = 0;
      rm->disp_bytes = 0;
    } else if (can_short && disp >= -128 && disp <= 127) {
      rm->mod = 1;
      rm->disp_bytes = 1;
    } else {
      rm->mod = 2;
      rm->disp_bytes = 4;
    }
    rm->sib = (u8)((4 << 3) | bs);
    if (sym) { rm->sym = sym; rm->addend = add; rm->mod = 2; rm->disp_bytes = 4; }
    else rm->disp = (i32)disp;
    return 1;
  }
  rm->rm = (u8)(base & 7);
  if (base & 8) rm->rex_b = 1;
  if (can_short && disp == 0 && (base & 7) != 5) {
    rm->mod = 0;
    rm->disp_bytes = 0;
  } else if (can_short && disp >= -128 && disp <= 127) {
    rm->mod = 1;
    rm->disp_bytes = 1;
  } else {
    rm->mod = 2;
    rm->disp_bytes = 4;
  }
  if (sym) { rm->sym = sym; rm->addend = add; rm->mod = 2; rm->disp_bytes = 4; }
  else rm->disp = (i32)disp;
  return 1;
}

static int cprime_gas_emit_prefixes(CprimeGas* a, CprimeGasEnc* e, CprimeGasRm* rm,
                             int rexw, int force_rex, u8 lock, u8 rep,
                             int osize, u8 seg, u64 line) {
  int rex_bits = (rm ? rm->rex_r : 0) | (rm ? rm->rex_x : 0)
                 | (rm ? rm->rex_b : 0) | (rexw ? 8 : 0);
  int force = force_rex || (rm && rm->force_rex);
  if ((rm && rm->high_rm) || (rm && rm->high_reg)) {
    if (rex_bits || force)
      return cprime_gas_err(a, line, "a high-byte register cannot be used with a REX prefix");
  }
  if (seg) cprime_gas_byte(e, seg);
  if (lock) cprime_gas_byte(e, lock);
  if (rep) cprime_gas_byte(e, rep);
  if (osize) cprime_gas_byte(e, 0x66);
  if (rm && rm->addr_prefix) cprime_gas_byte(e, 0x67);
  // A forced REX exists only to select the low-byte spellings spl/bpl/sil/dil;
  // presence of the prefix is the selector and REX.B remains zero.
  if (rex_bits || force) cprime_gas_byte(e, (u8)(0x40 | rex_bits));
  return 1;
}

static int cprime_gas_emit_modrm(CprimeGas* a, CprimeGasEnc* e, CprimeGasRm* rm, u64 line) {
  cprime_gas_byte(e, (u8)((rm->mod << 6) | ((rm->reg & 7) << 3) | (rm->rm & 7)));
  if (rm->has_sib) cprime_gas_byte(e, rm->sib);
  if (rm->disp_bytes) {
    if (rm->sym) {
      if (rm->rip_rel) {
        cprime_gas_fix(e, CPRIME_REL_REL32, rm->sym, rm->addend);
      } else {
        cprime_gas_fix(e, CPRIME_REL_ABS32, rm->sym, rm->addend);
      }
      for (u32 i = 0; i < rm->disp_bytes; i++) cprime_gas_byte(e, 0);
    } else {
      cprime_gas_put_le(e, (u64)(i64)rm->disp, rm->disp_bytes);
    }
  }
  if (e->bad) return cprime_gas_err(a, line, "instruction is too long");
  return 1;
}

static int cprime_gas_commit(CprimeGas* a, CprimeGasEnc* e, u64 line) {
  if (e->bad) return cprime_gas_err(a, line, "instruction is too long");
  CprimeBuf* b = &a->obj->sec[a->section];
  u64 base = b->n;
  while (base + e->n > b->cap) {
    cprime_buf_grow(b);
    if (b->overflow || base + e->n > b->cap)
      return cprime_gas_err(a, line, "out of memory emitting instruction");
  }
  for (u32 i = 0; i < e->n; i++) b->p[base + i] = e->b[i];
  b->n = base + e->n;
  for (u32 i = 0; i < e->nfix; i++) {
    CprimeOutSym* s = cprime_obj_sym(a->obj, e->fix[i].sym);
    if (!s) return cprime_gas_err(a, line, "out of memory creating a symbol");
    i64 addend = e->fix[i].addend;
    if (e->fix[i].kind == CPRIME_REL_REL32 && e->fix[i].at + 4 <= e->n) {
      // A RIP-relative operand is measured from the end of the whole
      // instruction, while the relocation measures from the end of its
      // four-byte field.  Subtract any trailing bytes (an immediate after the
      // ModRM/displacement, as in `cmpq $imm, sym(%rip)`).
      u64 trail = e->n - (e->fix[i].at + 4);
      if (trail) addend -= (i64)trail;
    }
    cprime_obj_reloc_add(a->obj, base + e->fix[i].at, e->fix[i].kind,
                     a->section, s->index, addend);
  }
  return 1;
}

static int cprime_gas_emit_byte_direct(CprimeGas* a, u8 v, u64 line) {
  CprimeGasEnc e;
  cprime_gas_enc_zero(&e);
  cprime_gas_byte(&e, v);
  return cprime_gas_commit(a, &e, line);
}

static int cprime_gas_emit_extended(CprimeGas* a, int rexw, u8 rep, int osize,
                             const u8* op, u32 nop, int reg, int regcls,
                             int high, CprimeGasOp* rmop, u8 lock, int force_rex,
                             u64 line) {
  CprimeGasEnc e;
  CprimeGasRm rm;
  cprime_gas_enc_zero(&e);
  cprime_gas_rm_clear(&rm);
  if (!cprime_gas_build_rm(a, rmop, &rm, line)) return 0;
  if (regcls == CPRIME_GAS_CLASS_GPR) cprime_gas_rm_ext_gpr(&rm, reg, (u8)(high ? 1 : 0),
                                         rmop->width);
  else if (regcls == CPRIME_GAS_CLASS_XMM || regcls == CPRIME_GAS_CLASS_MMX) cprime_gas_rm_ext_vec(&rm, reg);
  else cprime_gas_rm_ext_fixed(&rm, reg);
  if (!cprime_gas_emit_prefixes(a, &e, &rm, rexw, force_rex, lock, rep, osize,
                         rm.seg_prefix, line)) return 0;
  for (u32 i = 0; i < nop; i++) cprime_gas_byte(&e, op[i]);
  if (!cprime_gas_emit_modrm(a, &e, &rm, line)) return 0;
  return cprime_gas_commit(a, &e, line);
}

static int cprime_gas_emit_opcode_reg(CprimeGas* a, int rexw, u8 rep, int osize,
                               const u8* op, u32 nop, int reg, u8 high,
                               u8 seg, u8 lock, u64 line) {
  CprimeGasEnc e;
  CprimeGasRm rm;
  cprime_gas_enc_zero(&e);
  cprime_gas_rm_clear(&rm);
  rm.rex_b = (u8)((reg & 8) ? 1 : 0);
  rm.high_reg = high;
  if (high && (reg < 4 || reg > 7))
    return cprime_gas_err(a, line, "invalid high-byte register");
  if (high && (rexw || (reg & 8)))
    return cprime_gas_err(a, line, "high-byte register with REX prefix");
  if (!cprime_gas_emit_prefixes(a, &e, &rm, rexw, 0, lock, rep, osize, seg, line))
    return 0;
  if (!nop) return cprime_gas_err(a, line, "empty opcode");
  for (u32 i = 0; i < nop; i++) {
    u8 v = op[i];
    if (i + 1 == nop && !high) v = (u8)(v + (reg & 7));
    cprime_gas_byte(&e, v);
  }
  return cprime_gas_commit(a, &e, line);
}

static int cprime_gas_fits_s8(i64 v) { return v >= -128 && v <= 127; }
static int cprime_gas_fits_s32(i64 v) { return v >= -2147483647LL - 1 && v <= 2147483647LL; }

static void cprime_gas_imm_le(CprimeGasEnc* e, i64 v, u32 n) {
  cprime_gas_put_le(e, (u64)v, n);
}

static int cprime_gas_width_of(CprimeGasOp* op, int allow_implicit) {
  if (op->kind == CPRIME_GAS_REG && op->cls == CPRIME_GAS_CLASS_GPR) return op->width;
  if (op->kind == CPRIME_GAS_IMM) return allow_implicit ? 8 : 0;
  return 0;
}

// --- integer instructions ---------------------------------------------------

static int cprime_gas_gpr_mov(CprimeGas* a, CprimeGasOp* op, u32 nop, int width,
                       int movabs, u64 line) {
  if (nop != 2) return cprime_gas_err(a, line, "mov needs two operands");
  CprimeGasOp* src = &op[0];
  CprimeGasOp* dst = &op[1];
  if (src->kind == CPRIME_GAS_IMM) {
    if (dst->kind == CPRIME_GAS_REG && dst->cls != CPRIME_GAS_CLASS_GPR)
      return cprime_gas_err(a, line, "an immediate cannot be loaded into that register");
    if (dst->kind != CPRIME_GAS_REG && dst->kind != CPRIME_GAS_MEM)
      return cprime_gas_err(a, line, "invalid mov destination");
    if (dst->kind == CPRIME_GAS_REG) {
      if (dst->high && (width != 1 || src->val.has_sym))
        return cprime_gas_err(a, line, "invalid high-byte mov");
      if (src->val.has_sym)
        return cprime_gas_err(a, line, "a relocated immediate is not a machine immediate");
      if (width == 8 || movabs) {
        u8 opb = 0xB8;
        if (!movabs && (src->val.v >= 0 && src->val.v <= 0xFFFFFFFFLL)) {
          // A zero-extending 32-bit move is shorter and is what the emitter
          // uses for small non-negative qword constants.
          u8 z = 0xB8;
          if (!cprime_gas_emit_opcode_reg(a, 0, 0, 0, &z, 1, dst->reg, 0, 0, 0, line))
            return 0;
          CprimeGasEnc e; cprime_gas_enc_zero(&e);
          cprime_gas_put_le(&e, (u64)src->val.v, 4);
          return cprime_gas_commit(a, &e, line);
        }
        if (!cprime_gas_emit_opcode_reg(a, 1, 0, 0, &opb, 1, dst->reg, 0, 0, 0, line))
          return 0;
        CprimeGasEnc e; cprime_gas_enc_zero(&e);
        cprime_gas_put_le(&e, (u64)src->val.v, 8);
        return cprime_gas_commit(a, &e, line);
      }
      if (width == 4) {
        u8 opb = 0xB8;
        if (!cprime_gas_emit_opcode_reg(a, 0, 0, 0, &opb, 1, dst->reg, 0, 0, 0, line))
          return 0;
        CprimeGasEnc e; cprime_gas_enc_zero(&e);
        cprime_gas_put_le(&e, (u64)src->val.v, 4);
        return cprime_gas_commit(a, &e, line);
      }
      if (width == 2) {
        u8 opb = 0xB8;
        if (!cprime_gas_emit_opcode_reg(a, 0, 0, 1, &opb, 1, dst->reg, 0, 0, 0, line))
          return 0;
        CprimeGasEnc e; cprime_gas_enc_zero(&e);
        cprime_gas_put_le(&e, (u64)src->val.v, 2);
        return cprime_gas_commit(a, &e, line);
      }
      u8 opb = dst->high ? (u8)(0xB0 + (dst->reg & 7)) : 0xB0;
      CprimeGasEnc e; CprimeGasRm rm; cprime_gas_enc_zero(&e); cprime_gas_rm_clear(&rm);
      rm.high_reg = dst->high;
      rm.rex_b = (u8)((dst->reg & 8) ? 1 : 0);
      if (!dst->high && dst->reg >= 4 && dst->reg < 8) rm.force_rex = 1;
      if (dst->high && rm.rex_b)
        return cprime_gas_err(a, line, "high-byte register with REX prefix");
      if (!cprime_gas_emit_prefixes(a, &e, &rm, 0, dst->high ? 0 : 1, 0, 0, 0, 0, line))
        return 0;
      cprime_gas_byte(&e, opb);
      cprime_gas_byte(&e, (u8)src->val.v);
      return cprime_gas_commit(a, &e, line);
    }
    // Immediate to memory: C6/C7 /0.
    if (src->val.has_sym)
      return cprime_gas_err(a, line, "a relocated immediate is not a machine immediate");
    u32 isz = width == 1 ? 1 : width == 2 ? 2 : 4;
    if (width == 8 && !cprime_gas_fits_s32(src->val.v))
      return cprime_gas_err(a, line, "64-bit memory immediate is limited to signed 32 bits");
    CprimeGasEnc e; CprimeGasRm rm; cprime_gas_enc_zero(&e); cprime_gas_rm_clear(&rm);
    if (!cprime_gas_build_rm(a, dst, &rm, line)) return 0;
    cprime_gas_rm_ext_fixed(&rm, 0);
    if (!cprime_gas_emit_prefixes(a, &e, &rm, width == 8, 0, 0, 0, width == 2,
                           rm.seg_prefix, line)) return 0;
    cprime_gas_byte(&e, width == 1 ? 0xC6 : 0xC7);
    if (!cprime_gas_emit_modrm(a, &e, &rm, line)) return 0;
    cprime_gas_imm_le(&e, src->val.v, isz);
    return cprime_gas_commit(a, &e, line);
  }
  if (src->kind != CPRIME_GAS_REG && src->kind != CPRIME_GAS_MEM)
    return cprime_gas_err(a, line, "invalid mov source");
  if (src->kind == CPRIME_GAS_MEM && dst->kind == CPRIME_GAS_MEM)
    return cprime_gas_err(a, line, "mov cannot copy memory to memory");
  if (dst->kind == CPRIME_GAS_REG) {
    if (dst->cls != CPRIME_GAS_CLASS_GPR || (src->kind == CPRIME_GAS_REG && src->cls != CPRIME_GAS_CLASS_GPR))
      return cprime_gas_err(a, line, "integer mov needs general registers");
    if (src->kind == CPRIME_GAS_REG && src->cls == CPRIME_GAS_CLASS_GPR && src->width != width &&
        !(src->kind == CPRIME_GAS_MEM))
      return cprime_gas_err(a, line, "register widths do not match the mnemonic");
    u8 opb = width == 1 ? 0x8A : 0x8B;
    return cprime_gas_emit_extended(a, width == 8, 0, width == 2, &opb, 1,
                             dst->reg, CPRIME_GAS_CLASS_GPR, dst->high, src, 0, 0, line);
  }
  if (dst->kind == CPRIME_GAS_MEM) {
    if (src->kind != CPRIME_GAS_REG || src->cls != CPRIME_GAS_CLASS_GPR)
      return cprime_gas_err(a, line, "invalid mov source");
    if (src->width != width)
      return cprime_gas_err(a, line, "register width does not match the mnemonic");
    u8 opb = width == 1 ? 0x88 : 0x89;
    return cprime_gas_emit_extended(a, width == 8, 0, width == 2, &opb, 1,
                             src->reg, CPRIME_GAS_CLASS_GPR, src->high, dst, 0, 0, line);
  }
  return cprime_gas_err(a, line, "invalid mov operands");
}

struct CprimeGasAlu {
  cstr name;
  u8   rr;       // r/m, r
  u8   rm;       // r, r/m
  u8   ext;
};

static const struct CprimeGasAlu cprime_gas_alu[] = {
  { "add",  0x01, 0x03, 0 },
  { "or",   0x09, 0x0B, 1 },
  { "adc",  0x11, 0x13, 2 },
  { "sbb",  0x19, 0x1B, 3 },
  { "and",  0x21, 0x23, 4 },
  { "sub",  0x29, 0x2B, 5 },
  { "xor",  0x31, 0x33, 6 },
  { "cmp",  0x39, 0x3B, 7 }
};

static int cprime_gas_gpr_alu(CprimeGas* a, cstr name, CprimeGasOp* op, u32 nop,
                       int width, u64 line) {
  if (nop != 2) return cprime_gas_err(a, line, "two-operand integer instruction expected");
  const struct CprimeGasAlu* al = 0;
  for (u32 i = 0; i < sizeof(cprime_gas_alu) / sizeof(cprime_gas_alu[0]); i++)
    if (cprime_gas_eq(name, cprime_gas_alu[i].name)) { al = &cprime_gas_alu[i]; break; }
  if (!al) return cprime_gas_err(a, line, "unknown integer operation");
  CprimeGasOp* src = &op[0];
  CprimeGasOp* dst = &op[1];
  if (src->kind == CPRIME_GAS_IMM) {
    if (src->val.has_sym)
      return cprime_gas_err(a, line, "a relocated immediate is not a machine immediate");
    if (dst->kind != CPRIME_GAS_REG && dst->kind != CPRIME_GAS_MEM)
      return cprime_gas_err(a, line, "invalid immediate destination");
    if (dst->kind == CPRIME_GAS_REG && dst->cls != CPRIME_GAS_CLASS_GPR)
      return cprime_gas_err(a, line, "integer instruction needs a general register");
    if (width == 8 && !cprime_gas_fits_s32(src->val.v))
      return cprime_gas_err(a, line, "64-bit arithmetic immediate is limited to signed 32 bits");
    int short8 = width != 1 && cprime_gas_fits_s8(src->val.v);
    CprimeGasEnc e; CprimeGasRm rm; cprime_gas_enc_zero(&e); cprime_gas_rm_clear(&rm);
    if (!cprime_gas_build_rm(a, dst, &rm, line)) return 0;
    cprime_gas_rm_ext_fixed(&rm, al->ext);
    if (rm.high_rm && (width != 1 || rm.force_rex || rm.rex_r || rm.rex_x || rm.rex_b))
      return cprime_gas_err(a, line, "high-byte register with REX prefix");
    if (!cprime_gas_emit_prefixes(a, &e, &rm, width == 8, 0, 0, 0, width == 2,
                           rm.seg_prefix, line)) return 0;
    cprime_gas_byte(&e, width == 1 ? 0x80 : short8 ? 0x83 : 0x81);
    if (!cprime_gas_emit_modrm(a, &e, &rm, line)) return 0;
    cprime_gas_imm_le(&e, src->val.v, width == 1 ? 1 : short8 ? 1 : width == 2 ? 2 : 4);
    return cprime_gas_commit(a, &e, line);
  }
  if (src->kind == CPRIME_GAS_REG && src->cls == CPRIME_GAS_CLASS_GPR) {
    if (src->width != width)
      return cprime_gas_err(a, line, "register width does not match the mnemonic");
    u8 opb = al->rr;
    return cprime_gas_emit_extended(a, width == 8, 0, width == 2, &opb, 1,
                             src->reg, CPRIME_GAS_CLASS_GPR, src->high, dst, 0, 0, line);
  }
  if (src->kind == CPRIME_GAS_MEM && dst->kind == CPRIME_GAS_REG
      && dst->cls == CPRIME_GAS_CLASS_GPR && dst->width == width) {
    u8 opb = al->rm;
    return cprime_gas_emit_extended(a, width == 8, 0, width == 2, &opb, 1,
                             dst->reg, CPRIME_GAS_CLASS_GPR, dst->high, src, 0, 0, line);
  }
  return cprime_gas_err(a, line, "invalid integer instruction operands");
}

static int cprime_gas_gpr_test(CprimeGas* a, CprimeGasOp* op, u32 nop, int width, u64 line) {
  if (nop != 2) return cprime_gas_err(a, line, "test needs two operands");
  CprimeGasOp* src = &op[0];
  CprimeGasOp* dst = &op[1];
  if (src->kind == CPRIME_GAS_IMM) {
    if (src->val.has_sym)
      return cprime_gas_err(a, line, "a relocated immediate is not a machine immediate");
    if (width == 8 && !cprime_gas_fits_s32(src->val.v))
      return cprime_gas_err(a, line, "64-bit test immediate is limited to signed 32 bits");
    CprimeGasEnc e; CprimeGasRm rm; cprime_gas_enc_zero(&e); cprime_gas_rm_clear(&rm);
    if (!cprime_gas_build_rm(a, dst, &rm, line)) return 0;
    cprime_gas_rm_ext_fixed(&rm, 0);
    if (!cprime_gas_emit_prefixes(a, &e, &rm, width == 8, 0, 0, 0, width == 2,
                           rm.seg_prefix, line)) return 0;
    cprime_gas_byte(&e, width == 1 ? 0xF6 : 0xF7);
    if (!cprime_gas_emit_modrm(a, &e, &rm, line)) return 0;
    cprime_gas_imm_le(&e, src->val.v, width == 1 ? 1 : width == 2 ? 2 : 4);
    return cprime_gas_commit(a, &e, line);
  }
  if (src->kind != CPRIME_GAS_REG || dst->kind == CPRIME_GAS_IMM)
    return cprime_gas_err(a, line, "test needs a register or memory destination");
  u8 opb = width == 1 ? 0x84 : 0x85;
  return cprime_gas_emit_extended(a, width == 8, 0, width == 2, &opb, 1,
                           src->reg, CPRIME_GAS_CLASS_GPR, src->high, dst, 0, 0, line);
}

static int cprime_gas_gpr_lea(CprimeGas* a, CprimeGasOp* op, u32 nop, int width, u64 line) {
  if (nop != 2 || op[0].kind != CPRIME_GAS_MEM || op[1].kind != CPRIME_GAS_REG
      || op[1].cls != CPRIME_GAS_CLASS_GPR || op[1].width != width)
    return cprime_gas_err(a, line, "lea needs a memory source and a general-register destination");
  u8 opb = 0x8D;
  return cprime_gas_emit_extended(a, width == 8, 0, width == 2, &opb, 1,
                           op[1].reg, CPRIME_GAS_CLASS_GPR, op[1].high, &op[0], 0, 0, line);
}

static int cprime_gas_gpr_imul(CprimeGas* a, CprimeGasOp* op, u32 nop, int width, u64 line) {
  if (nop == 1) {
    CprimeGasEnc e; CprimeGasRm rm; cprime_gas_enc_zero(&e); cprime_gas_rm_clear(&rm);
    if (!cprime_gas_build_rm(a, &op[0], &rm, line)) return 0;
    cprime_gas_rm_ext_fixed(&rm, 5);
    if (!cprime_gas_emit_prefixes(a, &e, &rm, width == 8, 0, 0, 0, width == 2,
                           rm.seg_prefix, line)) return 0;
    cprime_gas_byte(&e, width == 1 ? 0xF6 : 0xF7);
    if (!cprime_gas_emit_modrm(a, &e, &rm, line)) return 0;
    return cprime_gas_commit(a, &e, line);
  }
  if (nop == 2) {
    if (op[0].kind != CPRIME_GAS_REG || op[0].cls != CPRIME_GAS_CLASS_GPR
        || op[1].kind == CPRIME_GAS_IMM)
      return cprime_gas_err(a, line, "two-operand imul needs a register and r/m operand");
    u8 opb[2] = { 0x0F, 0xAF };
    return cprime_gas_emit_extended(a, width == 8, 0, width == 2, opb, 2,
                             op[1].reg, CPRIME_GAS_CLASS_GPR, op[1].high, &op[0], 0, 0, line);
  }
  if (nop == 3) {
    if (op[0].kind != CPRIME_GAS_IMM || op[2].kind != CPRIME_GAS_REG
        || op[2].cls != CPRIME_GAS_CLASS_GPR || op[2].width != width)
      return cprime_gas_err(a, line, "three-operand imul needs $imm, r/m, register");
    if (op[0].val.has_sym)
      return cprime_gas_err(a, line, "a relocated immediate is not a machine immediate");
    if (width == 8 && !cprime_gas_fits_s32(op[0].val.v))
      return cprime_gas_err(a, line, "64-bit imul immediate is limited to signed 32 bits");
    int s8 = cprime_gas_fits_s8(op[0].val.v);
    CprimeGasEnc e; CprimeGasRm rm; cprime_gas_enc_zero(&e); cprime_gas_rm_clear(&rm);
    if (!cprime_gas_build_rm(a, &op[1], &rm, line)) return 0;
    cprime_gas_rm_ext_gpr(&rm, op[2].reg, op[2].high, op[2].width);
    if (!cprime_gas_emit_prefixes(a, &e, &rm, width == 8, 0, 0, 0, width == 2,
                           rm.seg_prefix, line)) return 0;
    cprime_gas_byte(&e, s8 ? 0x6B : 0x69);
    if (!cprime_gas_emit_modrm(a, &e, &rm, line)) return 0;
    cprime_gas_imm_le(&e, op[0].val.v, s8 ? 1 : width == 2 ? 2 : 4);
    return cprime_gas_commit(a, &e, line);
  }
  return cprime_gas_err(a, line, "imul needs one, two, or three operands");
}

static int cprime_gas_gpr_unary(CprimeGas* a, CprimeGasOp* op, u32 nop, int width,
                         int ext, u64 line) {
  if (nop != 1) return cprime_gas_err(a, line, "unary instruction needs one operand");
  CprimeGasEnc e; CprimeGasRm rm; cprime_gas_enc_zero(&e); cprime_gas_rm_clear(&rm);
  if (!cprime_gas_build_rm(a, &op[0], &rm, line)) return 0;
  cprime_gas_rm_ext_fixed(&rm, ext);
  if (!cprime_gas_emit_prefixes(a, &e, &rm, width == 8, 0, 0, 0, width == 2,
                         rm.seg_prefix, line)) return 0;
  int incdec = ext == 0 || ext == 1;
  cprime_gas_byte(&e, incdec ? (width == 1 ? 0xFE : 0xFF)
                      : (width == 1 ? 0xF6 : 0xF7));
  if (!cprime_gas_emit_modrm(a, &e, &rm, line)) return 0;
  return cprime_gas_commit(a, &e, line);
}

static int cprime_gas_gpr_shift(CprimeGas* a, CprimeGasOp* op, u32 nop, int width,
                         int ext, u64 line) {
  if (nop != 2) return cprime_gas_err(a, line, "shift needs a count and a destination");
  CprimeGasEnc e; CprimeGasRm rm; cprime_gas_enc_zero(&e); cprime_gas_rm_clear(&rm);
  if (!cprime_gas_build_rm(a, &op[1], &rm, line)) return 0;
  cprime_gas_rm_ext_fixed(&rm, ext);
  int is_cl = op[0].kind == CPRIME_GAS_REG && op[0].cls == CPRIME_GAS_CLASS_GPR
              && op[0].reg == 1 && op[0].width == 1;
  if (!is_cl && op[0].kind != CPRIME_GAS_IMM)
    return cprime_gas_err(a, line, "shift count must be an immediate or %cl");
  if (op[0].kind == CPRIME_GAS_IMM && op[0].val.has_sym)
    return cprime_gas_err(a, line, "a relocated immediate is not a machine immediate");
  if (!cprime_gas_emit_prefixes(a, &e, &rm, width == 8, 0, 0, 0, width == 2,
                         rm.seg_prefix, line)) return 0;
  cprime_gas_byte(&e, is_cl ? (width == 1 ? 0xD2 : 0xD3)
                     : (width == 1 ? 0xC0 : 0xC1));
  if (!cprime_gas_emit_modrm(a, &e, &rm, line)) return 0;
  if (!is_cl) cprime_gas_byte(&e, (u8)op[0].val.v);
  return cprime_gas_commit(a, &e, line);
}

static int cprime_gas_gpr_bswap(CprimeGas* a, CprimeGasOp* op, u32 nop, int width, u64 line) {
  if (nop != 1 || op[0].kind != CPRIME_GAS_REG || op[0].cls != CPRIME_GAS_CLASS_GPR)
    return cprime_gas_err(a, line, "bswap needs a general register");
  if (width == 2) {
    // x86 has no bswap r16; GAS spells it as rolw $8, r16.
    CprimeGasOp r = op[0];
    CprimeGasOp o2[2];
    o2[0].kind = CPRIME_GAS_IMM;
    o2[0].val = cprime_gas_vnum(8);
    o2[1] = r;
    return cprime_gas_gpr_shift(a, o2, 2, 2, 0, line);
  }
  CprimeGasEnc e; CprimeGasRm rm; cprime_gas_enc_zero(&e); cprime_gas_rm_clear(&rm);
  if (!cprime_gas_build_rm(a, &op[0], &rm, line)) return 0;
  cprime_gas_rm_ext_fixed(&rm, 0);
  if (!cprime_gas_emit_prefixes(a, &e, &rm, width == 8, 0, 0, 0, 0, 0, line)) return 0;
  cprime_gas_byte(&e, 0x0F);
  cprime_gas_byte(&e, (u8)(0xC8 + (op[0].reg & 7)));
  return cprime_gas_commit(a, &e, line);
}

static int cprime_gas_gpr_bsx(CprimeGas* a, CprimeGasOp* op, u32 nop, int width,
                       int bsr, u64 line) {
  if (nop != 2 || op[0].kind != CPRIME_GAS_REG || op[0].cls != CPRIME_GAS_CLASS_GPR
      || op[1].kind == CPRIME_GAS_IMM)
    return cprime_gas_err(a, line, "bsf/bsr need a register and an r/m operand");
  u8 opb[2] = { 0x0F, (u8)(bsr ? 0xBD : 0xBC) };
  return cprime_gas_emit_extended(a, width == 8, 0, width == 2, opb, 2,
                           op[1].reg, CPRIME_GAS_CLASS_GPR, op[1].high, &op[0], 0, 0, line);
}

static int cprime_gas_gpr_pushpop(CprimeGas* a, CprimeGasOp* op, u32 nop, int push,
                           int width, u64 line) {
  if (nop != 1) return cprime_gas_err(a, line, "push/pop need one operand");
  if (op[0].kind == CPRIME_GAS_REG && op[0].cls == CPRIME_GAS_CLASS_GPR &&
      op[0].width == 8) {
    u8 opb = (u8)((push ? 0x50 : 0x58) + (op[0].reg & 7));
    CprimeGasEnc e; CprimeGasRm rm; cprime_gas_enc_zero(&e); cprime_gas_rm_clear(&rm);
    rm.rex_b = (u8)((op[0].reg & 8) ? 1 : 0);
    if (!cprime_gas_emit_prefixes(a, &e, &rm, 0, 0, 0, 0, 0, 0, line)) return 0;
    cprime_gas_byte(&e, opb);
    return cprime_gas_commit(a, &e, line);
  }
  if (push && op[0].kind == CPRIME_GAS_IMM) {
    if (op[0].val.has_sym || !cprime_gas_fits_s32(op[0].val.v))
      return cprime_gas_err(a, line, "push immediate must fit in 32 bits");
    CprimeGasEnc e; cprime_gas_enc_zero(&e);
    int s8 = cprime_gas_fits_s8(op[0].val.v);
    cprime_gas_byte(&e, s8 ? 0x6A : 0x68);
    cprime_gas_imm_le(&e, op[0].val.v, s8 ? 1 : 4);
    return cprime_gas_commit(a, &e, line);
  }
  if (op[0].kind != CPRIME_GAS_MEM)
    return cprime_gas_err(a, line, "invalid push/pop operand");
  CprimeGasEnc e; CprimeGasRm rm; cprime_gas_enc_zero(&e); cprime_gas_rm_clear(&rm);
  if (!cprime_gas_build_rm(a, &op[0], &rm, line)) return 0;
  cprime_gas_rm_ext_fixed(&rm, push ? 6 : 0);
  if (!cprime_gas_emit_prefixes(a, &e, &rm, width == 8, 0, 0, 0, width == 2,
                         rm.seg_prefix, line)) return 0;
  cprime_gas_byte(&e, push ? 0xFF : 0x8F);
  if (!cprime_gas_emit_modrm(a, &e, &rm, line)) return 0;
  return cprime_gas_commit(a, &e, line);
}

static int cprime_gas_gpr_xchg(CprimeGas* a, CprimeGasOp* op, u32 nop, int width, u64 line) {
  if (nop != 2) return cprime_gas_err(a, line, "xchg needs two operands");
  int src_reg = op[0].kind == CPRIME_GAS_REG && op[0].cls == CPRIME_GAS_CLASS_GPR;
  int dst_reg = op[1].kind == CPRIME_GAS_REG && op[1].cls == CPRIME_GAS_CLASS_GPR;
  CprimeGasOp* regop;
  CprimeGasOp* rmop;
  if (src_reg && !dst_reg) { regop = &op[0]; rmop = &op[1]; }
  else if (dst_reg && !src_reg) { regop = &op[1]; rmop = &op[0]; }
  else if (src_reg && dst_reg) {
    // GAS puts the register written first as the r/m operand; xchg is
    // symmetric, so either order is the same operation.
    regop = &op[0]; rmop = &op[1];
  } else return cprime_gas_err(a, line, "xchg needs a register operand");
  if (regop->width != width)
    return cprime_gas_err(a, line, "register width does not match the mnemonic");
  u8 opb = width == 1 ? 0x86 : 0x87;
  return cprime_gas_emit_extended(a, width == 8, 0, width == 2, &opb, 1,
                           regop->reg, CPRIME_GAS_CLASS_GPR, regop->high, rmop, 0, 0, line);
}

struct CprimeGasSse {
  cstr name;
  u8   pfx;       // 0, 0x66, 0xF2, 0xF3
  u8   load;
  u8   store;
  u8   mmx;
};

static const struct CprimeGasSse cprime_gas_sse[] = {
  { "movss",    0xF3, 0x10, 0x11, 0 },
  { "movsd",    0xF2, 0x10, 0x11, 0 },
  { "movups",   0x00, 0x10, 0x11, 0 },
  { "movupd",   0x66, 0x10, 0x11, 0 },
  { "movaps",   0x00, 0x28, 0x29, 0 },
  { "movapd",   0x66, 0x28, 0x29, 0 },
  { "movdqu",   0xF3, 0x6F, 0x7F, 0 },
  { "movdqa",   0x66, 0x6F, 0x7F, 0 },
  { "addss",    0xF3, 0x58, 0x58, 0 },
  { "addsd",    0xF2, 0x58, 0x58, 0 },
  { "addps",    0x00, 0x58, 0x58, 0 },
  { "addpd",    0x66, 0x58, 0x58, 0 },
  { "subss",    0xF3, 0x5C, 0x5C, 0 },
  { "subsd",    0xF2, 0x5C, 0x5C, 0 },
  { "subps",    0x00, 0x5C, 0x5C, 0 },
  { "subpd",    0x66, 0x5C, 0x5C, 0 },
  { "mulss",    0xF3, 0x59, 0x59, 0 },
  { "mulsd",    0xF2, 0x59, 0x59, 0 },
  { "mulps",    0x00, 0x59, 0x59, 0 },
  { "mulpd",    0x66, 0x59, 0x59, 0 },
  { "divss",    0xF3, 0x5E, 0x5E, 0 },
  { "divsd",    0xF2, 0x5E, 0x5E, 0 },
  { "divps",    0x00, 0x5E, 0x5E, 0 },
  { "divpd",    0x66, 0x5E, 0x5E, 0 },
  { "sqrtss",   0xF3, 0x51, 0x51, 0 },
  { "sqrtsd",   0xF2, 0x51, 0x51, 0 },
  { "sqrtps",   0x00, 0x51, 0x51, 0 },
  { "sqrtpd",   0x66, 0x51, 0x51, 0 },
  { "minss",    0xF3, 0x5D, 0x5D, 0 },
  { "minsd",    0xF2, 0x5D, 0x5D, 0 },
  { "maxss",    0xF3, 0x5F, 0x5F, 0 },
  { "maxsd",    0xF2, 0x5F, 0x5F, 0 },
  { "comiss",   0x00, 0x2F, 0x2F, 0 },
  { "comisd",   0x66, 0x2F, 0x2F, 0 },
  { "ucomiss",  0x00, 0x2E, 0x2E, 0 },
  { "ucomisd",  0x66, 0x2E, 0x2E, 0 },
  { "pxor",     0x66, 0xEF, 0xEF, 1 },
  { "por",      0x66, 0xEB, 0xEB, 1 },
  { "pand",     0x66, 0xDB, 0xDB, 1 },
  { "pandn",    0x66, 0xDF, 0xDF, 1 },
  { "paddb",    0x66, 0xFC, 0xFC, 1 },
  { "paddw",    0x66, 0xFD, 0xFD, 1 },
  { "paddd",    0x66, 0xFE, 0xFE, 1 },
  { "paddq",    0x66, 0xD4, 0xD4, 1 },
  { "psubb",    0x66, 0xF8, 0xF8, 1 },
  { "psubw",    0x66, 0xF9, 0xF9, 1 },
  { "psubd",    0x66, 0xFA, 0xFA, 1 },
  { "psubq",    0x66, 0xFB, 0xFB, 1 },
  { "pmullw",   0x66, 0xD5, 0xD5, 1 },
  { "pmulhw",   0x66, 0xE5, 0xE5, 1 },
  { "pmaddwd",  0x66, 0xF5, 0xF5, 1 },
  { "psadbw",   0x66, 0xF6, 0xF6, 1 },
  { "packssdw", 0x66, 0x6B, 0x6B, 1 },
  { "packsswb", 0x66, 0x63, 0x63, 1 },
  { "packuswb", 0x66, 0x67, 0x67, 1 },
  { "punpcklbw",0x66, 0x60, 0x60, 1 },
  { "punpckhbw",0x66, 0x68, 0x68, 1 },
  { "punpcklwd",0x66, 0x61, 0x61, 1 },
  { "punpckhwd",0x66, 0x69, 0x69, 1 },
  { "punpckldq",0x66, 0x62, 0x62, 1 },
  { "punpckhdq",0x66, 0x6A, 0x6A, 1 },
  { "punpcklqdq",0x66,0x6C, 0x6C, 1 },
  { "punpckhqdq",0x66,0x6D, 0x6D, 1 },
  { "pcmpeqb",  0x66, 0x74, 0x74, 1 },
  { "pcmpeqw",  0x66, 0x75, 0x75, 1 },
  { "pcmpeqd",  0x66, 0x76, 0x76, 1 },
  { "pcmpgtb",  0x66, 0x64, 0x64, 1 },
  { "pcmpgtw",  0x66, 0x65, 0x65, 1 },
  { "pcmpgtd",  0x66, 0x66, 0x66, 1 },
  { "xorps",    0x00, 0x57, 0x57, 0 },
  { "xorpd",    0x66, 0x57, 0x57, 0 },
  { "andps",    0x00, 0x54, 0x54, 0 },
  { "andpd",    0x66, 0x54, 0x54, 0 },
  { "orps",     0x00, 0x56, 0x56, 0 },
  { "orpd",     0x66, 0x56, 0x56, 0 },
  { "andnps",   0x00, 0x55, 0x55, 0 },
  { "andnpd",   0x66, 0x55, 0x55, 0 }
};

static int cprime_gas_sse_op(CprimeGas* a, cstr mnem, CprimeGasOp* op, u32 nop, u64 line) {
  const struct CprimeGasSse* t = 0;
  for (u32 i = 0; i < sizeof(cprime_gas_sse) / sizeof(cprime_gas_sse[0]); i++)
    if (cprime_gas_eq(mnem, cprime_gas_sse[i].name)) { t = &cprime_gas_sse[i]; break; }
  if (!t) return cprime_gas_err(a, line, "unknown SIMD instruction");
  if (nop != 2) return cprime_gas_err(a, line, "SIMD instruction needs two operands");
  int is_mov = cprime_gas_eq(mnem, "movss") || cprime_gas_eq(mnem, "movsd")
               || cprime_gas_eq(mnem, "movups") || cprime_gas_eq(mnem, "movupd")
               || cprime_gas_eq(mnem, "movaps") || cprime_gas_eq(mnem, "movapd")
               || cprime_gas_eq(mnem, "movdqu") || cprime_gas_eq(mnem, "movdqa");
  CprimeGasOp* src = &op[0];
  CprimeGasOp* dst = &op[1];
  int store = is_mov && dst->kind == CPRIME_GAS_MEM;
  CprimeGasOp* vreg = store ? src : dst;
  CprimeGasOp* rmop = store ? dst : src;
  if (vreg->kind != CPRIME_GAS_REG)
    return cprime_gas_err(a, line, "SIMD destination must be a vector register");
  if (vreg->cls == CPRIME_GAS_CLASS_MMX && !t->mmx)
    return cprime_gas_err(a, line, "this instruction has no MMX form");
  if (vreg->cls != CPRIME_GAS_CLASS_XMM && vreg->cls != CPRIME_GAS_CLASS_MMX)
    return cprime_gas_err(a, line, "SIMD instruction needs an XMM or MMX register");
  if (store && src->cls != vreg->cls)
    return cprime_gas_err(a, line, "SIMD store source type mismatch");
  u8 opb[2] = { 0x0F, (u8)(store ? t->store : t->load) };
  u8 pfx = vreg->cls == CPRIME_GAS_CLASS_MMX ? 0 : t->pfx;
  u8 rep = pfx == 0xF2 || pfx == 0xF3 ? pfx : 0;
  int osize = pfx == 0x66;
  return cprime_gas_emit_extended(a, 0, rep, osize, opb, 2, vreg->reg,
                           vreg->cls, 0, rmop, 0, 0, line);
}

static int cprime_gas_movdq(CprimeGas* a, CprimeGasOp* op, u32 nop, int is_movd, u64 line) {
  if (nop != 2) return cprime_gas_err(a, line, "movd/movq needs two operands");
  CprimeGasOp* src = &op[0];
  CprimeGasOp* dst = &op[1];
  if ((src->kind == CPRIME_GAS_REG && src->cls == CPRIME_GAS_CLASS_MMX)
      || (dst->kind == CPRIME_GAS_REG && dst->cls == CPRIME_GAS_CLASS_MMX)) {
    if (is_movd && dst->kind == CPRIME_GAS_REG && dst->cls == CPRIME_GAS_CLASS_MMX) {
      u8 opb[2] = { 0x0F, 0x6E };
      return cprime_gas_emit_extended(a, 0, 0, 0, opb, 2, dst->reg, CPRIME_GAS_CLASS_MMX, 0,
                               src, 0, 0, line);
    }
    if (is_movd && src->kind == CPRIME_GAS_REG && src->cls == CPRIME_GAS_CLASS_MMX) {
      u8 opb[2] = { 0x0F, 0x7E };
      return cprime_gas_emit_extended(a, 0, 0, 0, opb, 2, src->reg, CPRIME_GAS_CLASS_MMX, 0,
                               dst, 0, 0, line);
    }
    if (src->kind == CPRIME_GAS_MEM) {
      u8 opb[2] = { 0x0F, 0x6F };
      return cprime_gas_emit_extended(a, 0, 0, 0, opb, 2, dst->reg, CPRIME_GAS_CLASS_MMX, 0,
                               src, 0, 0, line);
    }
    if (dst->kind == CPRIME_GAS_MEM) {
      u8 opb[2] = { 0x0F, 0x7F };
      return cprime_gas_emit_extended(a, 0, 0, 0, opb, 2, src->reg, CPRIME_GAS_CLASS_MMX, 0,
                               dst, 0, 0, line);
    }
    if (src->kind == CPRIME_GAS_REG && src->cls == CPRIME_GAS_CLASS_MMX
        && dst->kind == CPRIME_GAS_REG && dst->cls == CPRIME_GAS_CLASS_MMX) {
      u8 opb[2] = { 0x0F, 0x6F };
      return cprime_gas_emit_extended(a, 0, 0, 0, opb, 2, dst->reg, CPRIME_GAS_CLASS_MMX, 0,
                               src, 0, 0, line);
    }
    if (src->kind == CPRIME_GAS_REG && src->cls == CPRIME_GAS_CLASS_GPR) {
      u8 opb[2] = { 0x0F, 0x6E };
      return cprime_gas_emit_extended(a, !is_movd, 0, 0, opb, 2, dst->reg,
                               CPRIME_GAS_CLASS_MMX, 0, src, 0, 0, line);
    }
    if (dst->kind == CPRIME_GAS_REG && dst->cls == CPRIME_GAS_CLASS_GPR) {
      u8 opb[2] = { 0x0F, 0x7E };
      return cprime_gas_emit_extended(a, !is_movd, 0, 0, opb, 2, src->reg,
                               CPRIME_GAS_CLASS_MMX, 0, dst, 0, 0, line);
    }
  }
  int sx = src->kind == CPRIME_GAS_REG && src->cls == CPRIME_GAS_CLASS_XMM;
  int dx = dst->kind == CPRIME_GAS_REG && dst->cls == CPRIME_GAS_CLASS_XMM;
  if (sx || dx) {
    if (is_movd) {
      if (dx) {
        u8 opb[2] = { 0x0F, 0x6E };
        return cprime_gas_emit_extended(a, 0, 0, 1, opb, 2, dst->reg, CPRIME_GAS_CLASS_XMM, 0,
                                 src, 0, 0, line);
      }
      if (sx) {
        u8 opb[2] = { 0x0F, 0x7E };
        return cprime_gas_emit_extended(a, 0, 0, 1, opb, 2, src->reg, CPRIME_GAS_CLASS_XMM, 0,
                                 dst, 0, 0, line);
      }
    }
    if (dx && sx) {
      u8 opb[2] = { 0x0F, 0x7E };
      return cprime_gas_emit_extended(a, 0, 0xF3, 0, opb, 2, dst->reg, CPRIME_GAS_CLASS_XMM, 0,
                               src, 0, 0, line);
    }
    if (dx) {
      u8 opb[2] = { 0x0F, 0x6E };
      int w64 = !(src->kind == CPRIME_GAS_REG && src->cls == CPRIME_GAS_CLASS_GPR
                  && src->width == 4);
      return cprime_gas_emit_extended(a, w64, 0, 1, opb, 2, dst->reg, CPRIME_GAS_CLASS_XMM, 0,
                               src, 0, 0, line);
    }
    if (sx && dst->kind == CPRIME_GAS_MEM) {
      u8 opb[2] = { 0x0F, 0xD6 };
      return cprime_gas_emit_extended(a, 0, 0, 1, opb, 2, src->reg, CPRIME_GAS_CLASS_XMM, 0,
                               dst, 0, 0, line);
    }
    if (sx) {
      u8 opb[2] = { 0x0F, 0x7E };
      int w64 = !(dst->kind == CPRIME_GAS_REG && dst->cls == CPRIME_GAS_CLASS_GPR
                  && dst->width == 4);
      return cprime_gas_emit_extended(a, w64, 0, 1, opb, 2, src->reg, CPRIME_GAS_CLASS_XMM, 0,
                               dst, 0, 0, line);
    }
  }
  if (!is_movd) return cprime_gas_gpr_mov(a, op, 2, 8, 0, line);
  return cprime_gas_err(a, line, "invalid movd operands");
}

static int cprime_gas_sse_imm(CprimeGas* a, cstr mnem, CprimeGasOp* op, u32 nop, u64 line) {
  u8 pfx = 0x66;
  u8 opc = 0;
  int kind = 0;       // 1 pshufd, 2 pinsrw, 3 shift-imm
  if (cprime_gas_eq(mnem, "pshufd")) { pfx = 0x66; opc = 0x70; kind = 1; }
  else if (cprime_gas_eq(mnem, "pshuflw")) { pfx = 0xF2; opc = 0x70; kind = 1; }
  else if (cprime_gas_eq(mnem, "pshufhw")) { pfx = 0xF3; opc = 0x70; kind = 1; }
  else if (cprime_gas_eq(mnem, "pinsrw")) { pfx = 0x66; opc = 0xC4; kind = 2; }
  else if (cprime_gas_eq(mnem, "psrlw")) { pfx = 0x66; opc = 0x71; kind = 3; }
  else if (cprime_gas_eq(mnem, "psraw")) { pfx = 0x66; opc = 0x71; kind = 3; }
  else if (cprime_gas_eq(mnem, "psllw")) { pfx = 0x66; opc = 0x71; kind = 3; }
  else if (cprime_gas_eq(mnem, "psrld")) { pfx = 0x66; opc = 0x72; kind = 3; }
  else if (cprime_gas_eq(mnem, "psrad")) { pfx = 0x66; opc = 0x72; kind = 3; }
  else if (cprime_gas_eq(mnem, "pslld")) { pfx = 0x66; opc = 0x72; kind = 3; }
  else if (cprime_gas_eq(mnem, "psrlq")) { pfx = 0x66; opc = 0x73; kind = 3; }
  else if (cprime_gas_eq(mnem, "psrldq")) { pfx = 0x66; opc = 0x73; kind = 3; }
  else if (cprime_gas_eq(mnem, "psllq")) { pfx = 0x66; opc = 0x73; kind = 3; }
  else if (cprime_gas_eq(mnem, "pslldq")) { pfx = 0x66; opc = 0x73; kind = 3; }
  else return cprime_gas_err(a, line, "unknown immediate SIMD instruction");
  if ((kind == 1 || kind == 2) && (nop < 2 || nop > 3))
    return cprime_gas_err(a, line, "SIMD instruction needs an immediate and register operands");
  if (kind == 3 && nop != 2)
    return cprime_gas_err(a, line, "packed shift needs an immediate and a vector register");
  if (op[0].kind != CPRIME_GAS_IMM || op[0].val.has_sym)
    return cprime_gas_err(a, line, "SIMD immediate operand expected");
  CprimeGasOp* dst = &op[nop - 1];
  if (dst->kind != CPRIME_GAS_REG || dst->cls != CPRIME_GAS_CLASS_XMM)
    return cprime_gas_err(a, line, "SIMD destination must be an XMM register");
  if (kind == 1) {
    CprimeGasOp simm = op[0];
    CprimeGasOp ops2[2];
    ops2[0] = nop == 3 ? op[1] : *dst;
    ops2[1] = *dst;
    CprimeGasEnc e; CprimeGasRm rm; cprime_gas_enc_zero(&e); cprime_gas_rm_clear(&rm);
    if (!cprime_gas_build_rm(a, &ops2[0], &rm, line)) return 0;
    cprime_gas_rm_ext_vec(&rm, ops2[1].reg);
    u8 rep = pfx == 0xF2 || pfx == 0xF3 ? pfx : 0;
    if (!cprime_gas_emit_prefixes(a, &e, &rm, 0, 0, 0, rep, pfx == 0x66,
                           rm.seg_prefix, line)) return 0;
    cprime_gas_byte(&e, 0x0F); cprime_gas_byte(&e, opc);
    if (!cprime_gas_emit_modrm(a, &e, &rm, line)) return 0;
    cprime_gas_byte(&e, (u8)simm.val.v);
    return cprime_gas_commit(a, &e, line);
  }
  if (kind == 2) {
    CprimeGasEnc e; CprimeGasRm rm; cprime_gas_enc_zero(&e); cprime_gas_rm_clear(&rm);
    if (!cprime_gas_build_rm(a, &op[nop - 2], &rm, line)) return 0;
    cprime_gas_rm_ext_vec(&rm, dst->reg);
    if (!cprime_gas_emit_prefixes(a, &e, &rm, 0, 0, 0, 0, 1,
                           rm.seg_prefix, line)) return 0;
    cprime_gas_byte(&e, 0x0F); cprime_gas_byte(&e, opc);
    if (!cprime_gas_emit_modrm(a, &e, &rm, line)) return 0;
    cprime_gas_byte(&e, (u8)op[0].val.v);
    return cprime_gas_commit(a, &e, line);
  }
  int ext = 0;
  if (cprime_gas_eq(mnem, "psrlw") || cprime_gas_eq(mnem, "psrld") || cprime_gas_eq(mnem, "psrlq")) ext = 2;
  else if (cprime_gas_eq(mnem, "psraw") || cprime_gas_eq(mnem, "psrad")) ext = 4;
  else if (cprime_gas_eq(mnem, "psllw") || cprime_gas_eq(mnem, "pslld") || cprime_gas_eq(mnem, "psllq")) ext = 6;
  else if (cprime_gas_eq(mnem, "psrldq")) ext = 3;
  else if (cprime_gas_eq(mnem, "pslldq")) ext = 7;
  CprimeGasEnc e; CprimeGasRm rm; cprime_gas_enc_zero(&e); cprime_gas_rm_clear(&rm);
  if (!cprime_gas_build_rm(a, dst, &rm, line)) return 0;
  cprime_gas_rm_ext_fixed(&rm, ext);
  if (!cprime_gas_emit_prefixes(a, &e, &rm, 0, 0, 0, 0, 1, rm.seg_prefix, line)) return 0;
  cprime_gas_byte(&e, 0x0F); cprime_gas_byte(&e, opc);
  if (!cprime_gas_emit_modrm(a, &e, &rm, line)) return 0;
  cprime_gas_byte(&e, (u8)op[0].val.v);
  return cprime_gas_commit(a, &e, line);
}

static int cprime_gas_sse_conv(CprimeGas* a, cstr mnem, CprimeGasOp* op, u32 nop,
                        u64 line) {
  u8 pfx = 0xF2;
  u8 opc = 0;
  int to_xmm = 1;
  int w_from_dst = 0;
  cstr base = mnem;
  char suf = 0;
  u64 ml = 0;
  while (mnem[ml]) ml++;
  // Ignore the operand-size spelling used by GAS on conversion mnemonics.
  if (ml > 2 && (mnem[ml - 1] == 'l' || mnem[ml - 1] == 'q')
      && (cprime_gas_eq(mnem, "cvtsi2sdl") || cprime_gas_eq(mnem, "cvtsi2sdq")
          || cprime_gas_eq(mnem, "cvtsi2ssl") || cprime_gas_eq(mnem, "cvtsi2ssq")
          || cprime_gas_eq(mnem, "cvttsd2sil") || cprime_gas_eq(mnem, "cvttsd2siq")
          || cprime_gas_eq(mnem, "cvttss2sil") || cprime_gas_eq(mnem, "cvttss2siq")
          || cprime_gas_eq(mnem, "cvtsd2sil") || cprime_gas_eq(mnem, "cvtsd2siq")
          || cprime_gas_eq(mnem, "cvtss2sil") || cprime_gas_eq(mnem, "cvtss2siq"))) {
    suf = mnem[ml - 1];
    base = cprime_gas_dupn(a, mnem, ml - 1);
  }
  if (cprime_gas_eq(base, "cvtsi2sd")) { pfx = 0xF2; opc = 0x2A; to_xmm = 1; w_from_dst = 1; }
  else if (cprime_gas_eq(base, "cvtsi2ss")) { pfx = 0xF3; opc = 0x2A; to_xmm = 1; w_from_dst = 1; }
  else if (cprime_gas_eq(base, "cvttsd2si")) { pfx = 0xF2; opc = 0x2C; to_xmm = 0; w_from_dst = 0; }
  else if (cprime_gas_eq(base, "cvttss2si")) { pfx = 0xF3; opc = 0x2C; to_xmm = 0; w_from_dst = 0; }
  else if (cprime_gas_eq(base, "cvtsd2si")) { pfx = 0xF2; opc = 0x2D; to_xmm = 0; w_from_dst = 0; }
  else if (cprime_gas_eq(base, "cvtss2si")) { pfx = 0xF3; opc = 0x2D; to_xmm = 0; w_from_dst = 0; }
  else if (cprime_gas_eq(base, "cvtsd2ss")) { pfx = 0xF2; opc = 0x5A; to_xmm = 1; w_from_dst = 0; }
  else if (cprime_gas_eq(base, "cvtss2sd")) { pfx = 0xF3; opc = 0x5A; to_xmm = 1; w_from_dst = 0; }
  else return cprime_gas_err(a, line, "unknown conversion instruction");
  if (nop != 2) return cprime_gas_err(a, line, "conversion needs two operands");
  CprimeGasOp* src = &op[0];
  CprimeGasOp* dst = &op[1];
  u8 opb[2] = { 0x0F, opc };
  if (to_xmm) {
    if (dst->kind != CPRIME_GAS_REG || dst->cls != CPRIME_GAS_CLASS_XMM)
      return cprime_gas_err(a, line, "conversion destination must be an XMM register");
    int rexw = !w_from_dst ? 0
      : suf == 'q' ? 1 : suf == 'l' ? 0
      : src->kind == CPRIME_GAS_REG && src->cls == CPRIME_GAS_CLASS_GPR && src->width == 8;
    return cprime_gas_emit_extended(a, rexw, pfx, 0, opb, 2, dst->reg, CPRIME_GAS_CLASS_XMM,
                             0, src, 0, 0, line);
  }
  if (dst->kind != CPRIME_GAS_REG || dst->cls != CPRIME_GAS_CLASS_GPR)
    return cprime_gas_err(a, line, "conversion destination must be a general register");
  if (src->kind == CPRIME_GAS_REG && src->cls != CPRIME_GAS_CLASS_XMM)
    return cprime_gas_err(a, line, "conversion source must be an XMM register or memory");
  int rexw = suf == 'q' || (suf != 'l' && dst->width == 8);
  return cprime_gas_emit_extended(a, rexw, pfx, 0, opb, 2, dst->reg, CPRIME_GAS_CLASS_GPR,
                           dst->high, src, 0, 0, line);
}

// --- branches and control transfer -----------------------------------------

static int cprime_gas_cc(cstr s) {
  static const cstr names[16] = {
    "o","no","b","ae","e","ne","be","a",
    "s","ns","p","np","l","ge","le","g"
  };
  for (int i = 0; i < 16; i++) if (cprime_gas_eq(s, names[i])) return i;
  if (cprime_gas_eq(s, "c") || cprime_gas_eq(s, "nae")) return 2;
  if (cprime_gas_eq(s, "nb") || cprime_gas_eq(s, "nc")) return 3;
  if (cprime_gas_eq(s, "z")) return 4;
  if (cprime_gas_eq(s, "nz")) return 5;
  if (cprime_gas_eq(s, "na")) return 6;
  if (cprime_gas_eq(s, "nbe")) return 7;
  if (cprime_gas_eq(s, "pe")) return 10;
  if (cprime_gas_eq(s, "po")) return 11;
  if (cprime_gas_eq(s, "nge")) return 12;
  if (cprime_gas_eq(s, "nl")) return 13;
  if (cprime_gas_eq(s, "ng")) return 14;
  if (cprime_gas_eq(s, "nle")) return 15;
  return -1;
}

static u32 cprime_gas_branch_slot(CprimeGas* a) {
  CprimeGasState* st = a->state;
  u32 id = a->branch_no++;
  if (!st) return 0xFFFFFFFFu;
  if (id >= st->branchcap) {
    u32 cap = st->branchcap ? st->branchcap * 2 : 256;
    while (cap <= id) cap *= 2;
    CprimeGasBranch* p = (CprimeGasBranch*)cprime_alloc(st->arena,
                                             (u64)cap * sizeof(CprimeGasBranch), 8);
    if (!p) return 0xFFFFFFFFu;
    for (u32 i = 0; i < st->nbranches; i++) p[i] = st->branches[i];
    for (u32 i = st->nbranches; i < cap; i++) {
      p[i].delta = 0; p[i].valid = 0; p[i].short_ok = 0; p[i].selected = 0;
    }
    st->branches = p;
    st->branchcap = cap;
  }
  if (id >= st->nbranches) st->nbranches = id + 1;
  return id;
}

static int cprime_gas_resolved_target(CprimeGas* a, CprimeGasVal* v, u64* target) {
  if (!v->known) return 0;
  if (v->has_sym) {
    if (v->section == 0 || v->section != a->section) return 0;
  }
  *target = (u64)v->v;
  return 1;
}

static int cprime_gas_branch(CprimeGas* a, int is_call, int is_jmp, int cc,
                      CprimeGasOp* op, u32 nop, u64 line) {
  if (nop != 1) return cprime_gas_err(a, line, "branch needs one operand");
  u64 at = a->obj->sec[a->section].n;
  if (op[0].indirect || op[0].kind == CPRIME_GAS_REG || op[0].kind == CPRIME_GAS_MEM) {
    if (op[0].kind == CPRIME_GAS_REG && op[0].cls != CPRIME_GAS_CLASS_GPR)
      return cprime_gas_err(a, line, "indirect branch needs a general register");
    u8 opb = 0xFF;
    int ext = is_call ? 2 : 4;
    return cprime_gas_emit_extended(a, 0, 0, 0, &opb, 1, ext, 0, 0, &op[0],
                             0, 0, line);
  }
  if (op[0].kind != CPRIME_GAS_EXPR && op[0].kind != CPRIME_GAS_IMM)
    return cprime_gas_err(a, line, "branch target expected");
  CprimeGasVal v = op[0].val;
  u64 target = 0;
  int resolved = cprime_gas_resolved_target(a, &v, &target);
  u32 bid = cprime_gas_branch_slot(a);
  CprimeGasBranch* bs = (a->state && bid != 0xFFFFFFFFu)
                    ? &a->state->branches[bid] : 0;
  if (is_call) {
    CprimeGasEnc e; cprime_gas_enc_zero(&e);
    cprime_gas_byte(&e, 0xE8);
    if (v.has_sym) {
      cprime_gas_fix(&e, CPRIME_REL_REL32, v.sym, v.add - 4);
      cprime_gas_put_le(&e, 0, 4);
    } else if (resolved) {
      i64 d = (i64)target - (i64)(at + 5);
      if (!cprime_gas_fits_s32(d)) return cprime_gas_err(a, line, "call displacement is out of range");
      cprime_gas_put_le(&e, (u64)d, 4);
    } else {
      return cprime_gas_err(a, line, "call target is not relocatable");
    }
    return cprime_gas_commit(a, &e, line);
  }
  // Numeric local targets and same-section labels can be relaxed; external or
  // cross-section targets stay rel32.
  if (!resolved) {
    if (!v.has_sym) return cprime_gas_err(a, line, "unresolved branch target");
    CprimeGasEnc e; cprime_gas_enc_zero(&e);
    if (is_jmp) cprime_gas_byte(&e, 0xE9);
    else { cprime_gas_byte(&e, 0x0F); cprime_gas_byte(&e, (u8)(0x80 + (cc & 15))); }
    cprime_gas_fix(&e, CPRIME_REL_REL32, v.sym, v.add - 4);
    cprime_gas_put_le(&e, 0, 4);
    return cprime_gas_commit(a, &e, line);
  }
  // Earlier branches shortened in this pass also pull a forward target toward
  // the current PC.  Using that projected target collapses cascades in one
  // relaxation pass instead of moving the boundary by one branch per pass.
  i64 projected = (i64)target;
  if (a->pass > 1 && target > at)
    projected -= a->layout_saved[a->section];
  i64 dlong = projected - (i64)(at + (is_jmp ? 5 : 6));
  i64 dshort = projected - (i64)(at + 2);
  int fits = cprime_gas_fits_s8(dshort);
  int selected = 0;
  if (a->pass > 1 && fits) selected = 1;
  if (bs && bs->valid && bs->selected && !fits) selected = 0;
  CprimeGasEnc e; cprime_gas_enc_zero(&e);
  if (selected) {
    cprime_gas_byte(&e, is_jmp ? 0xEB : (u8)(0x70 + (cc & 15)));
    cprime_gas_byte(&e, (u8)(signed char)dshort);
  } else {
    if (!cprime_gas_fits_s32(dlong)) return cprime_gas_err(a, line, "branch displacement is out of range");
    if (is_jmp) cprime_gas_byte(&e, 0xE9);
    else { cprime_gas_byte(&e, 0x0F); cprime_gas_byte(&e, (u8)(0x80 + (cc & 15))); }
    cprime_gas_put_le(&e, (u64)dlong, 4);
  }
  if (bs) {
    if (a->pass > 1) {
      i64 prev_len = (bs->valid && bs->selected) ? 2 : (is_jmp ? 5 : 6);
      a->layout_saved[a->section] += prev_len - (i64)e.n;
    }
    bs->valid = 1;
    bs->selected = (u8)(selected ? 1 : 0);
    bs->short_ok = (u8)(fits ? 1 : 0);
    bs->delta = selected ? dshort : dlong;
  }
  return cprime_gas_commit(a, &e, line);
}

static int cprime_gas_gpr_setcc(CprimeGas* a, int cc, CprimeGasOp* op, u32 nop, u64 line) {
  if (nop != 1) return cprime_gas_err(a, line, "setcc needs one operand");
  u8 opb[2] = { 0x0F, (u8)(0x90 + (cc & 15)) };
  return cprime_gas_emit_extended(a, 0, 0, 0, opb, 2, 0, 0, 0, &op[0],
                           0, 0, line);
}

static int cprime_gas_gpr_rmx(CprimeGas* a, CprimeGasOp* op, u32 nop, int width,
                       u8 opc, u8 lock, u64 line) {
  if (nop != 2 || op[0].kind != CPRIME_GAS_REG || op[0].cls != CPRIME_GAS_CLASS_GPR
      || op[1].kind == CPRIME_GAS_IMM)
    return cprime_gas_err(a, line, "instruction needs a register and an r/m operand");
  if (op[0].width != width)
    return cprime_gas_err(a, line, "register width does not match the mnemonic");
  u8 opb[2] = { 0x0F, (u8)(opc + (width == 1 ? 0 : 1)) };
  return cprime_gas_emit_extended(a, width == 8, 0, width == 2, opb, 2,
                           op[0].reg, CPRIME_GAS_CLASS_GPR, op[0].high, &op[1],
                           lock, 0, line);
}

static int cprime_gas_x87(CprimeGas* a, cstr mnem, CprimeGasOp* op, u32 nop, u64 line) {
  if (cprime_gas_eq(mnem, "fldz")) return cprime_gas_emit_byte_direct(a, 0xD9, line)
                                    && cprime_gas_emit_byte_direct(a, 0xEE, line);
  if (cprime_gas_eq(mnem, "fld1")) return cprime_gas_emit_byte_direct(a, 0xD9, line)
                                    && cprime_gas_emit_byte_direct(a, 0xE8, line);
  if (cprime_gas_eq(mnem, "fldpi")) return cprime_gas_emit_byte_direct(a, 0xD9, line)
                                    && cprime_gas_emit_byte_direct(a, 0xEB, line);
  if (cprime_gas_eq(mnem, "fninit")) {
    CprimeGasEnc e; cprime_gas_enc_zero(&e); cprime_gas_byte(&e, 0xDB); cprime_gas_byte(&e, 0xE3);
    return cprime_gas_commit(a, &e, line);
  }
  if (cprime_gas_eq(mnem, "finit")) {
    CprimeGasEnc e; cprime_gas_enc_zero(&e); cprime_gas_byte(&e, 0x9B); cprime_gas_byte(&e, 0xDB);
    cprime_gas_byte(&e, 0xE3);
    return cprime_gas_commit(a, &e, line);
  }
  if (cprime_gas_eq(mnem, "wait") || cprime_gas_eq(mnem, "fwait"))
    return cprime_gas_emit_byte_direct(a, 0x9B, line);
  if (cprime_gas_eq(mnem, "fnstsw")) {
    if (nop == 1 && op[0].kind == CPRIME_GAS_REG && op[0].cls == CPRIME_GAS_CLASS_GPR
        && op[0].reg == 0) {
      CprimeGasEnc e; cprime_gas_enc_zero(&e); cprime_gas_byte(&e, 0xDF); cprime_gas_byte(&e, 0xE0);
      return cprime_gas_commit(a, &e, line);
    }
    if (nop == 1 && op[0].kind == CPRIME_GAS_MEM) {
      u8 opb = 0xDD; int ext = 7;
      return cprime_gas_emit_extended(a, 0, 0, 0, &opb, 1, ext, 0, 0, &op[0],
                               0, 0, line);
    }
  }
  if (nop == 1 && op[0].kind == CPRIME_GAS_MEM) {
    u8 opc = 0;
    int ext = 0, osize = 0;
    if (cprime_gas_eq(mnem, "flds")) { opc = 0xD9; ext = 0; }
    else if (cprime_gas_eq(mnem, "fldl")) { opc = 0xDD; ext = 0; }
    else if (cprime_gas_eq(mnem, "fldt")) { opc = 0xDB; ext = 5; }
    else if (cprime_gas_eq(mnem, "fsts")) { opc = 0xD9; ext = 2; }
    else if (cprime_gas_eq(mnem, "fstl")) { opc = 0xDD; ext = 2; }
    else if (cprime_gas_eq(mnem, "fstps")) { opc = 0xD9; ext = 3; }
    else if (cprime_gas_eq(mnem, "fstpl")) { opc = 0xDD; ext = 3; }
    else if (cprime_gas_eq(mnem, "fstpt")) { opc = 0xDB; ext = 7; }
    else if (cprime_gas_eq(mnem, "filds")) { opc = 0xDF; ext = 0; }
    else if (cprime_gas_eq(mnem, "fildl")) { opc = 0xDB; ext = 0; }
    else if (cprime_gas_eq(mnem, "fildq") || cprime_gas_eq(mnem, "fildll")) { opc = 0xDF; ext = 5; }
    else if (cprime_gas_eq(mnem, "fistps")) { opc = 0xDF; ext = 3; }
    else if (cprime_gas_eq(mnem, "fistpl")) { opc = 0xDB; ext = 3; }
    else if (cprime_gas_eq(mnem, "fistpq") || cprime_gas_eq(mnem, "fistpll")) { opc = 0xDF; ext = 7; }
    else if (cprime_gas_eq(mnem, "fadds")) { opc = 0xD8; ext = 0; }
    else if (cprime_gas_eq(mnem, "faddl")) { opc = 0xDC; ext = 0; }
    else if (cprime_gas_eq(mnem, "fmuls")) { opc = 0xD8; ext = 1; }
    else if (cprime_gas_eq(mnem, "fmull")) { opc = 0xDC; ext = 1; }
    else if (cprime_gas_eq(mnem, "fsubs")) { opc = 0xD8; ext = 4; }
    else if (cprime_gas_eq(mnem, "fsubl")) { opc = 0xDC; ext = 4; }
    else if (cprime_gas_eq(mnem, "fdivs")) { opc = 0xD8; ext = 6; }
    else if (cprime_gas_eq(mnem, "fdivl")) { opc = 0xDC; ext = 6; }
    else return 0;                 // not an x87 mnemonic this table knows
    if (!cprime_gas_emit_extended(a, 0, 0, osize, &opc, 1, ext, 0, 0,
                           &op[0], 0, 0, line)) return 0;
    return 2;
  }
  if (cprime_gas_eq(mnem, "faddp") || cprime_gas_eq(mnem, "fsubp")
      || cprime_gas_eq(mnem, "fmulp") || cprime_gas_eq(mnem, "fdivp")) {
    int si = 1;
    if (nop == 2 && op[1].kind == CPRIME_GAS_REG && op[1].cls == CPRIME_GAS_CLASS_ST)
      si = op[1].reg;
    u8 opb = cprime_gas_eq(mnem, "faddp") ? 0xC0 : cprime_gas_eq(mnem, "fsubp") ? 0xE8
           : cprime_gas_eq(mnem, "fmulp") ? 0xC8 : 0xF8;
    CprimeGasEnc e; cprime_gas_enc_zero(&e); cprime_gas_byte(&e, 0xDE); cprime_gas_byte(&e, (u8)(opb + si));
    return cprime_gas_commit(a, &e, line);
  }
  return 0;
}

static int cprime_gas_split_size(CprimeGas* a, cstr mnem, cstr* base, int* width) {
  u64 n = 0;
  while (mnem[n]) n++;
  if (!n) { *base = mnem; *width = 0; return 0; }
  char c = mnem[n - 1];
  int w = c == 'b' ? 1 : c == 'w' ? 2 : c == 'l' ? 4 : c == 'q' ? 8 : 0;
  if (!w) { *base = mnem; *width = 0; return 0; }
  *base = cprime_gas_dupn(a, mnem, n - 1);
  *width = w;
  return 1;
}

static int cprime_gas_is_family(cstr base) {
  static const cstr names[] = {
    "mov","add","or","adc","sbb","and","sub","xor","cmp","test","lea",
    "imul","neg","not","inc","dec","mul","div","idiv","shl","sal","shr",
    "sar","rol","ror","rcl","rcr","bswap","bsr","bsf","push","pop","xchg",
    "cmpxchg","xadd","nop"
  };
  for (u32 i = 0; i < sizeof(names) / sizeof(names[0]); i++)
    if (cprime_gas_eq(base, names[i])) return 1;
  return 0;
}

static int cprime_gas_instruction(CprimeGas* a) {
  u8 lock = 0, rep = 0;
  if (a->pending_pfx & 1) lock = 0xF0;
  if (a->pending_pfx & 2) rep = 0xF3;
  if (a->pending_pfx & 4) rep = 0xF2;
  a->pending_pfx = 0;
  for (;;) {
    const char* save = a->stmt;
    cstr pf = cprime_gas_ident(a);
    if (!pf) { a->stmt = save; break; }
    if (cprime_gas_eq(pf, "lock")) { lock = 0xF0; continue; }
    if (cprime_gas_eq(pf, "rep") || cprime_gas_eq(pf, "repe") || cprime_gas_eq(pf, "repz")) {
      rep = 0xF3; continue;
    }
    if (cprime_gas_eq(pf, "repne") || cprime_gas_eq(pf, "repnz")) { rep = 0xF2; continue; }
    if (cprime_gas_eq(pf, "data16")) continue;
    a->stmt = save;
    break;
  }
  cprime_gas_skip(a);
  if (cprime_gas_end(a)) {
    if (lock) a->pending_pfx |= 1;
    if (rep == 0xF3) a->pending_pfx |= 2;
    if (rep == 0xF2) a->pending_pfx |= 4;
    return 1;
  }
  cstr mnem = cprime_gas_ident(a);
  if (!mnem) return cprime_gas_err(a, a->line, "expected an instruction mnemonic");
  u64 line = a->line;

  // Operand-less instructions and exact aliases.
  if (cprime_gas_eq(mnem, "ret") || cprime_gas_eq(mnem, "retq") || cprime_gas_eq(mnem, "retl")) {
    CprimeGasOp op[1]; u32 nop = 0;
    if (!cprime_gas_parse_ops(a, op, 1, &nop, 0)) return 0;
    if (!nop) {
      CprimeGasEnc e; cprime_gas_enc_zero(&e); cprime_gas_byte(&e, 0xC3);
      return cprime_gas_commit(a, &e, line);
    }
    if (op[0].kind != CPRIME_GAS_IMM || op[0].val.has_sym)
      return cprime_gas_err(a, line, "ret expects an optional immediate");
    CprimeGasEnc e; cprime_gas_enc_zero(&e); cprime_gas_byte(&e, 0xC2);
    cprime_gas_put_le(&e, (u64)op[0].val.v, 2);
    return cprime_gas_commit(a, &e, line);
  }
  if (cprime_gas_eq(mnem, "leave") || cprime_gas_eq(mnem, "leaveq"))
    return cprime_gas_emit_byte_direct(a, 0xC9, line);
  if (cprime_gas_eq(mnem, "ud2")) {
    CprimeGasEnc e; cprime_gas_enc_zero(&e); cprime_gas_byte(&e, 0x0F); cprime_gas_byte(&e, 0x0B);
    return cprime_gas_commit(a, &e, line);
  }
  if (cprime_gas_eq(mnem, "hlt")) return cprime_gas_emit_byte_direct(a, 0xF4, line);
  if (cprime_gas_eq(mnem, "int3")) return cprime_gas_emit_byte_direct(a, 0xCC, line);
  if (cprime_gas_eq(mnem, "pause")) {
    CprimeGasEnc e; cprime_gas_enc_zero(&e); cprime_gas_byte(&e, 0xF3); cprime_gas_byte(&e, 0x90);
    return cprime_gas_commit(a, &e, line);
  }
  if (cprime_gas_eq(mnem, "mfence") || cprime_gas_eq(mnem, "lfence")
      || cprime_gas_eq(mnem, "sfence")) {
    CprimeGasEnc e; cprime_gas_enc_zero(&e); cprime_gas_byte(&e, 0x0F); cprime_gas_byte(&e, 0xAE);
    cprime_gas_byte(&e, cprime_gas_eq(mnem, "mfence") ? 0xF0
             : cprime_gas_eq(mnem, "lfence") ? 0xE8 : 0xF8);
    return cprime_gas_commit(a, &e, line);
  }
  if (cprime_gas_eq(mnem, "emms")) {
    CprimeGasEnc e; cprime_gas_enc_zero(&e); cprime_gas_byte(&e, 0x0F); cprime_gas_byte(&e, 0x77);
    return cprime_gas_commit(a, &e, line);
  }
  if (cprime_gas_eq(mnem, "cqo") || cprime_gas_eq(mnem, "cqto")) {
    CprimeGasEnc e; cprime_gas_enc_zero(&e); cprime_gas_byte(&e, 0x48); cprime_gas_byte(&e, 0x99);
    return cprime_gas_commit(a, &e, line);
  }
  if (cprime_gas_eq(mnem, "cdq") || cprime_gas_eq(mnem, "cltd"))
    return cprime_gas_emit_byte_direct(a, 0x99, line);
  if (cprime_gas_eq(mnem, "cdqe") || cprime_gas_eq(mnem, "cltq")) {
    CprimeGasEnc e; cprime_gas_enc_zero(&e); cprime_gas_byte(&e, 0x48); cprime_gas_byte(&e, 0x98);
    return cprime_gas_commit(a, &e, line);
  }
  if (cprime_gas_eq(mnem, "cwde") || cprime_gas_eq(mnem, "cwtl"))
    return cprime_gas_emit_byte_direct(a, 0x98, line);
  if (cprime_gas_eq(mnem, "cbw") || cprime_gas_eq(mnem, "cbtw")) {
    CprimeGasEnc e; cprime_gas_enc_zero(&e); cprime_gas_byte(&e, 0x66); cprime_gas_byte(&e, 0x98);
    return cprime_gas_commit(a, &e, line);
  }
  if (cprime_gas_eq(mnem, "clc")) return cprime_gas_emit_byte_direct(a, 0xF8, line);
  if (cprime_gas_eq(mnem, "stc")) return cprime_gas_emit_byte_direct(a, 0xF9, line);
  if (cprime_gas_eq(mnem, "cmc")) return cprime_gas_emit_byte_direct(a, 0xF5, line);
  if (cprime_gas_eq(mnem, "cld")) return cprime_gas_emit_byte_direct(a, 0xFC, line);
  if (cprime_gas_eq(mnem, "std")) return cprime_gas_emit_byte_direct(a, 0xFD, line);
  if (cprime_gas_eq(mnem, "cpuid")) {
    CprimeGasEnc e; cprime_gas_enc_zero(&e); cprime_gas_byte(&e, 0x0F); cprime_gas_byte(&e, 0xA2);
    return cprime_gas_commit(a, &e, line);
  }
  if (cprime_gas_eq(mnem, "rdtsc")) {
    CprimeGasEnc e; cprime_gas_enc_zero(&e); cprime_gas_byte(&e, 0x0F); cprime_gas_byte(&e, 0x31);
    return cprime_gas_commit(a, &e, line);
  }

  // String instructions.  `movsd` here is the no-operand string form; the
  // operand-bearing spelling is scalar SSE and is dispatched below.
  cprime_gas_skip(a);
  int no_ops = cprime_gas_end(a);
  if (no_ops) {
    u8 opc = 0;
    int os = 0, rw = 0;
    if (cprime_gas_eq(mnem, "movsb")) opc = 0xA4;
    else if (cprime_gas_eq(mnem, "movsw")) { opc = 0xA5; os = 1; }
    else if (cprime_gas_eq(mnem, "movsl") || cprime_gas_eq(mnem, "movsd")) opc = 0xA5;
    else if (cprime_gas_eq(mnem, "movsq")) { opc = 0xA5; rw = 1; }
    else if (cprime_gas_eq(mnem, "stosb")) opc = 0xAA;
    else if (cprime_gas_eq(mnem, "stosw")) { opc = 0xAB; os = 1; }
    else if (cprime_gas_eq(mnem, "stosl")) opc = 0xAB;
    else if (cprime_gas_eq(mnem, "stosq")) { opc = 0xAB; rw = 1; }
    else if (cprime_gas_eq(mnem, "lodsb")) opc = 0xAC;
    else if (cprime_gas_eq(mnem, "lodsw")) { opc = 0xAD; os = 1; }
    else if (cprime_gas_eq(mnem, "lodsl")) opc = 0xAD;
    else if (cprime_gas_eq(mnem, "lodsq")) { opc = 0xAD; rw = 1; }
    else if (cprime_gas_eq(mnem, "scasb")) opc = 0xAE;
    else if (cprime_gas_eq(mnem, "scasw")) { opc = 0xAF; os = 1; }
    else if (cprime_gas_eq(mnem, "scasl")) opc = 0xAF;
    else if (cprime_gas_eq(mnem, "scasq")) { opc = 0xAF; rw = 1; }
    else if (cprime_gas_eq(mnem, "cmpsb")) opc = 0xA6;
    else if (cprime_gas_eq(mnem, "cmpsw")) { opc = 0xA7; os = 1; }
    else if (cprime_gas_eq(mnem, "cmpsl")) opc = 0xA7;
    else if (cprime_gas_eq(mnem, "cmpsq")) { opc = 0xA7; rw = 1; }
    if (opc) {
      CprimeGasEnc e; CprimeGasRm rm; cprime_gas_enc_zero(&e); cprime_gas_rm_clear(&rm);
      if (!cprime_gas_emit_prefixes(a, &e, &rm, rw, 0, lock, rep, os, 0, line))
        return 0;
      cprime_gas_byte(&e, opc);
      return cprime_gas_commit(a, &e, line);
    }
  }

  if (cprime_gas_eq(mnem, "nop")) {
    CprimeGasOp op[1]; u32 nop = 0;
    if (!cprime_gas_parse_ops(a, op, 1, &nop, 0)) return 0;
    if (!nop) return cprime_gas_emit_byte_direct(a, 0x90, line);
    u8 opb[2] = { 0x0F, 0x1F };
    return cprime_gas_emit_extended(a, 0, 0, 0, opb, 2, 0, 0, 0, &op[0],
                             0, 0, line);
  }

  // Branches, calls, and conditional aliases.
  int branch_ctx = 1;
  int is_call = cprime_gas_eq(mnem, "call") || cprime_gas_eq(mnem, "callq");
  int is_jmp = cprime_gas_eq(mnem, "jmp") || cprime_gas_eq(mnem, "jmpq");
  int jcc = -1;
  if (mnem[0] == 'j' && mnem[1] && !is_jmp) {
    cstr ccname = mnem + 1;
    if (cprime_gas_eq(ccname, "mpq")) { is_jmp = 1; jcc = -2; }
    else jcc = cprime_gas_cc(ccname);
  }
  if (is_call || is_jmp || jcc >= 0) {
    CprimeGasOp op[1]; u32 nop = 0;
    if (!cprime_gas_parse_ops(a, op, 1, &nop, branch_ctx)) return 0;
    if (lock) return cprime_gas_err(a, line, "lock prefix on a branch");
    return cprime_gas_branch(a, is_call ? 1 : 0, is_jmp ? 1 : 0,
                      jcc < 0 ? 0 : jcc, op, nop, line);
  }

  // Conditional set.
  if (mnem[0] == 's' && mnem[1] == 'e' && mnem[2] == 't') {
    int cc = cprime_gas_cc(mnem + 3);
    if (cc >= 0) {
      CprimeGasOp op[1]; u32 nop = 0;
      if (!cprime_gas_parse_ops(a, op, 1, &nop, 0)) return 0;
      return cprime_gas_gpr_setcc(a, cc, op, nop, line);
    }
  }

  // SIMD instructions need the operand spelling, but jump over the size
  // splitter for fixed names so `movsd` with operands stays scalar SSE.
  int is_sse = 0;
  for (u32 i = 0; i < sizeof(cprime_gas_sse) / sizeof(cprime_gas_sse[0]); i++)
    if (cprime_gas_eq(mnem, cprime_gas_sse[i].name)) { is_sse = 1; break; }
  if (is_sse) {
    CprimeGasOp op[3]; u32 nop = 0;
    if (!cprime_gas_parse_ops(a, op, 3, &nop, 0)) return 0;
    return cprime_gas_sse_op(a, mnem, op, nop, line);
  }
  if (cprime_gas_eq(mnem, "pshufd") || cprime_gas_eq(mnem, "pshuflw")
      || cprime_gas_eq(mnem, "pshufhw") || cprime_gas_eq(mnem, "pinsrw")
      || cprime_gas_eq(mnem, "psrlw") || cprime_gas_eq(mnem, "psraw")
      || cprime_gas_eq(mnem, "psllw") || cprime_gas_eq(mnem, "psrld")
      || cprime_gas_eq(mnem, "psrad") || cprime_gas_eq(mnem, "pslld")
      || cprime_gas_eq(mnem, "psrlq") || cprime_gas_eq(mnem, "psrldq")
      || cprime_gas_eq(mnem, "psllq") || cprime_gas_eq(mnem, "pslldq")) {
    CprimeGasOp op[3]; u32 nop = 0;
    if (!cprime_gas_parse_ops(a, op, 3, &nop, 0)) return 0;
    // Register-source packed shifts use the 0F D1..F3 forms.
    if ((cprime_gas_eq(mnem, "psrlw") || cprime_gas_eq(mnem, "psraw")
         || cprime_gas_eq(mnem, "psllw") || cprime_gas_eq(mnem, "psrld")
         || cprime_gas_eq(mnem, "psrad") || cprime_gas_eq(mnem, "pslld")
         || cprime_gas_eq(mnem, "psrlq") || cprime_gas_eq(mnem, "psllq"))
        && nop == 2 && op[0].kind != CPRIME_GAS_IMM) {
      u8 opc = 0;
      if (cprime_gas_eq(mnem, "psrlw")) opc = 0xD1;
      else if (cprime_gas_eq(mnem, "psraw")) opc = 0xE1;
      else if (cprime_gas_eq(mnem, "psllw")) opc = 0xF1;
      else if (cprime_gas_eq(mnem, "psrld")) opc = 0xD2;
      else if (cprime_gas_eq(mnem, "psrad")) opc = 0xE2;
      else if (cprime_gas_eq(mnem, "pslld")) opc = 0xF2;
      else if (cprime_gas_eq(mnem, "psrlq")) opc = 0xD3;
      else opc = 0xF3;
      u8 opb[2] = { 0x0F, opc };
      return cprime_gas_emit_extended(a, 0, 0, 1, opb, 2, op[1].reg, CPRIME_GAS_CLASS_XMM,
                               0, &op[0], 0, 0, line);
    }
    return cprime_gas_sse_imm(a, mnem, op, nop, line);
  }
  if (cprime_gas_eq(mnem, "movq") || cprime_gas_eq(mnem, "movd")) {
    CprimeGasOp op[2]; u32 nop = 0;
    if (!cprime_gas_parse_ops(a, op, 2, &nop, 0)) return 0;
    return cprime_gas_movdq(a, op, nop, cprime_gas_eq(mnem, "movd"), line);
  }
  if (cprime_gas_eq(mnem, "cvtsi2sd") || cprime_gas_eq(mnem, "cvtsi2ss")
      || cprime_gas_eq(mnem, "cvttsd2si") || cprime_gas_eq(mnem, "cvttss2si")
      || cprime_gas_eq(mnem, "cvtsd2si") || cprime_gas_eq(mnem, "cvtss2si")
      || cprime_gas_eq(mnem, "cvtsd2ss") || cprime_gas_eq(mnem, "cvtss2sd")
      || cprime_gas_eq(mnem, "cvtsi2sdl") || cprime_gas_eq(mnem, "cvtsi2sdq")
      || cprime_gas_eq(mnem, "cvtsi2ssl") || cprime_gas_eq(mnem, "cvtsi2ssq")
      || cprime_gas_eq(mnem, "cvttsd2sil") || cprime_gas_eq(mnem, "cvttsd2siq")
      || cprime_gas_eq(mnem, "cvttss2sil") || cprime_gas_eq(mnem, "cvttss2siq")
      || cprime_gas_eq(mnem, "cvtsd2sil") || cprime_gas_eq(mnem, "cvtsd2siq")
      || cprime_gas_eq(mnem, "cvtss2sil") || cprime_gas_eq(mnem, "cvtss2siq")) {
    CprimeGasOp op[2]; u32 nop = 0;
    if (!cprime_gas_parse_ops(a, op, 2, &nop, 0)) return 0;
    return cprime_gas_sse_conv(a, mnem, op, nop, line);
  }
  if (cprime_gas_eq(mnem, "movabsq") || cprime_gas_eq(mnem, "movabs")) {
    CprimeGasOp op[2]; u32 nop = 0;
    if (!cprime_gas_parse_ops(a, op, 2, &nop, 0)) return 0;
    return cprime_gas_gpr_mov(a, op, nop, 8, 1, line);
  }

  // x87 instructions are recognizable by their mnemonics and memory suffix.
  if ((mnem[0] == 'f' || cprime_gas_eq(mnem, "wait"))) {
    CprimeGasOp op[2]; u32 nop = 0;
    if (!cprime_gas_parse_ops(a, op, 2, &nop, 0)) return 0;
    int xr = cprime_gas_x87(a, mnem, op, nop, line);
    if (xr) return xr > 0 ? 1 : 0;
  }

  // Signed/zero-extending moves have two widths in their spelling.
  {
    cstr extbase = 0; int dstw = 0, srcw = 0;
    if (cprime_gas_eq(mnem, "movslq") || cprime_gas_eq(mnem, "movsxd")) { extbase = "movsxd"; dstw = 8; srcw = 4; }
    else if (cprime_gas_eq(mnem, "movsbw")) { extbase = "movsx"; dstw = 2; srcw = 1; }
    else if (cprime_gas_eq(mnem, "movsbl")) { extbase = "movsx"; dstw = 4; srcw = 1; }
    else if (cprime_gas_eq(mnem, "movsbq")) { extbase = "movsx"; dstw = 8; srcw = 1; }
    else if (cprime_gas_eq(mnem, "movswl")) { extbase = "movsx"; dstw = 4; srcw = 2; }
    else if (cprime_gas_eq(mnem, "movswq")) { extbase = "movsx"; dstw = 8; srcw = 2; }
    else if (cprime_gas_eq(mnem, "movzbw")) { extbase = "movzx"; dstw = 2; srcw = 1; }
    else if (cprime_gas_eq(mnem, "movzbl")) { extbase = "movzx"; dstw = 4; srcw = 1; }
    else if (cprime_gas_eq(mnem, "movzbq")) { extbase = "movzx"; dstw = 8; srcw = 1; }
    else if (cprime_gas_eq(mnem, "movzwl")) { extbase = "movzx"; dstw = 4; srcw = 2; }
    else if (cprime_gas_eq(mnem, "movzwq")) { extbase = "movzx"; dstw = 8; srcw = 2; }
    if (extbase) {
      CprimeGasOp op[2]; u32 nop = 0;
      if (!cprime_gas_parse_ops(a, op, 2, &nop, 0)) return 0;
      if (nop != 2 || op[1].kind != CPRIME_GAS_REG || op[1].cls != CPRIME_GAS_CLASS_GPR
          || op[1].width != dstw)
        return cprime_gas_err(a, line, "extension move needs a matching destination register");
      if (op[0].kind == CPRIME_GAS_REG && op[0].width != srcw)
        return cprime_gas_err(a, line, "extension move source width mismatch");
      if (cprime_gas_eq(extbase, "movsxd")) {
        u8 opb = 0x63;
        return cprime_gas_emit_extended(a, 1, 0, 0, &opb, 1, op[1].reg, CPRIME_GAS_CLASS_GPR,
                                 op[1].high, &op[0], 0, 0, line);
      }
      u8 opb[2] = { 0x0F, (u8)(cprime_gas_eq(extbase, "movsx")
                                ? (srcw == 1 ? 0xBE : 0xBF)
                                : (srcw == 1 ? 0xB6 : 0xB7)) };
      return cprime_gas_emit_extended(a, dstw == 8, 0, dstw == 2, opb, 2,
                               op[1].reg, CPRIME_GAS_CLASS_GPR, op[1].high, &op[0],
                               0, 0, line);
    }
  }

  // Integer families with an explicit b/w/l/q suffix.
  cstr base = 0;
  int width = 0;
  int has_suffix = cprime_gas_split_size(a, mnem, &base, &width);
  // An unsuffixed mnemonic may itself end in b/w/l/q (`sub`, `shl`, `imul`,
  // `mul`, `sbb`).  The suffix splitter must not turn those names into a
  // non-family stem when the complete spelling is already a family.
  if (!cprime_gas_is_family(base) && cprime_gas_is_family(mnem)) {
    base = mnem;
    width = 0;
    has_suffix = 0;
  }
  if (!cprime_gas_is_family(base)) {
    cprime_gas_skip(a);
    if (cprime_gas_end(a) && cprime_gas_eq(mnem, "nop"))
      return cprime_gas_emit_byte_direct(a, 0x90, line);
    // `movq $imm, %rax` is handled by the has-suffix branch; reaching here is
    // an unsupported mnemonic rather than a malformed operand.
    return cprime_gas_err(a, line, "unsupported assembly mnemonic");
  }
  CprimeGasOp op[3];
  u32 nop = 0;
  if (!cprime_gas_parse_ops(a, op, 3, &nop, 0)) return 0;
  if (!width) {
    for (u32 i = 0; i < nop; i++) {
      int w = cprime_gas_width_of(&op[i], 1);
      if (w) { width = w; break; }
    }
  }
  if (!width) return cprime_gas_err(a, line, "instruction needs an operand size suffix");

  if (cprime_gas_eq(base, "nop")) {
    if (nop != 1 || op[0].kind != CPRIME_GAS_MEM)
      return cprime_gas_err(a, line, "nop with operands needs a memory operand");
    u8 opb[2] = { 0x0F, 0x1F };
    return cprime_gas_emit_extended(a, width == 8, 0, 0, opb, 2, 0, 0, 0,
                             &op[0], 0, 0, line);
  }
  if (cprime_gas_eq(base, "mov")) return cprime_gas_gpr_mov(a, op, nop, width, 0, line);
  if (cprime_gas_eq(base, "lea")) return cprime_gas_gpr_lea(a, op, nop, width, line);
  if (cprime_gas_eq(base, "test")) return cprime_gas_gpr_test(a, op, nop, width, line);
  if (cprime_gas_eq(base, "imul")) return cprime_gas_gpr_imul(a, op, nop, width, line);
  if (cprime_gas_eq(base, "push")) return cprime_gas_gpr_pushpop(a, op, nop, 1, width, line);
  if (cprime_gas_eq(base, "pop")) return cprime_gas_gpr_pushpop(a, op, nop, 0, width, line);
  if (cprime_gas_eq(base, "xchg")) return cprime_gas_gpr_xchg(a, op, nop, width, line);
  if (cprime_gas_eq(base, "bswap")) return cprime_gas_gpr_bswap(a, op, nop, width, line);
  if (cprime_gas_eq(base, "bsf")) return cprime_gas_gpr_bsx(a, op, nop, width, 0, line);
  if (cprime_gas_eq(base, "bsr")) return cprime_gas_gpr_bsx(a, op, nop, width, 1, line);
  if (cprime_gas_eq(base, "cmpxchg"))
    return cprime_gas_gpr_rmx(a, op, nop, width, 0xB0, lock, line);
  if (cprime_gas_eq(base, "xadd"))
    return cprime_gas_gpr_rmx(a, op, nop, width, 0xC0, lock, line);
  if (cprime_gas_eq(base, "neg")) return cprime_gas_gpr_unary(a, op, nop, width, 3, line);
  if (cprime_gas_eq(base, "not")) return cprime_gas_gpr_unary(a, op, nop, width, 2, line);
  if (cprime_gas_eq(base, "mul")) return cprime_gas_gpr_unary(a, op, nop, width, 4, line);
  if (cprime_gas_eq(base, "div")) return cprime_gas_gpr_unary(a, op, nop, width, 6, line);
  if (cprime_gas_eq(base, "idiv")) return cprime_gas_gpr_unary(a, op, nop, width, 7, line);
  if (cprime_gas_eq(base, "inc")) return cprime_gas_gpr_unary(a, op, nop, width, 0, line);
  if (cprime_gas_eq(base, "dec")) return cprime_gas_gpr_unary(a, op, nop, width, 1, line);
  int sext = -1;
  if (cprime_gas_eq(base, "rol")) sext = 0;
  else if (cprime_gas_eq(base, "ror")) sext = 1;
  else if (cprime_gas_eq(base, "rcl")) sext = 2;
  else if (cprime_gas_eq(base, "rcr")) sext = 3;
  else if (cprime_gas_eq(base, "shl") || cprime_gas_eq(base, "sal")) sext = 4;
  else if (cprime_gas_eq(base, "shr")) sext = 5;
  else if (cprime_gas_eq(base, "sar")) sext = 7;
  if (sext >= 0) return cprime_gas_gpr_shift(a, op, nop, width, sext, line);
  for (u32 i = 0; i < sizeof(cprime_gas_alu) / sizeof(cprime_gas_alu[0]); i++)
    if (cprime_gas_eq(base, cprime_gas_alu[i].name))
      return cprime_gas_gpr_alu(a, base, op, nop, width, line);
  return cprime_gas_err(a, line, "unsupported integer instruction");
}

// --- directives and section state ------------------------------------------

static int cprime_gas_section_for(cstr name, cstr flags) {
  if (cprime_gas_eq(name, ".text")) return CPRIME_SEC_TEXT;
  if (cprime_gas_eq(name, ".rdata") || cprime_gas_eq(name, ".rodata")) return CPRIME_SEC_RDATA;
  if (cprime_gas_eq(name, ".data")) return CPRIME_SEC_DATA;
  if (cprime_gas_eq(name, ".bss")) return CPRIME_SEC_BSS;
  if (cprime_gas_eq(name, ".rsrc")) return CPRIME_SEC_RSRC;
  if (cprime_gas_eq(name, ".drectve")) return CPRIME_SEC_DRECTVE;
  if (flags) {
    int x = 0, w = 0, b = 0;
    for (cstr p = flags; *p; p++) {
      if (*p == 'x') x = 1;
      if (*p == 'w') w = 1;
      if (*p == 'b') b = 1;
    }
    if (x) return CPRIME_SEC_TEXT;
    if (w) return CPRIME_SEC_DATA;
    if (b) return CPRIME_SEC_BSS;
  }
  if (name && name[0] == '.' && cprime_gas_eq(name, ".bss")) return CPRIME_SEC_BSS;
  return CPRIME_SEC_RDATA;
}

static cstr cprime_gas_read_name_any(CprimeGas* a, int* quoted) {
  if (quoted) *quoted = 0;
  cprime_gas_skip(a);
  if (a->stmt >= a->stmt_end) return 0;
  if (*a->stmt == '"') {
    a->stmt++;
    u64 cap = (u64)(a->stmt_end - a->stmt) + 1;
    char* out = (char*)cprime_alloc(a->arena, cap, 1);
    if (!out) return (cprime_gas_err(a, a->line, "out of memory reading a name"), (cstr)0);
    u64 n = 0;
    while (a->stmt < a->stmt_end && *a->stmt != '"') {
      char c = *a->stmt++;
      if (c == '\\' && a->stmt < a->stmt_end) {
        c = *a->stmt++;
        if (c == 'x' && a->stmt + 2 <= a->stmt_end) {
          u32 v = 0;
          for (u32 k = 0; k < 2; k++) {
            char h = *a->stmt++;
            u32 d = h >= '0' && h <= '9' ? (u32)(h - '0')
                   : h >= 'a' && h <= 'f' ? (u32)(h - 'a' + 10)
                   : h >= 'A' && h <= 'F' ? (u32)(h - 'A' + 10) : 0;
            v = v * 16 + d;
          }
          c = (char)v;
        } else if (c == 'n') c = '\n';
        else if (c == 'r') c = '\r';
        else if (c == 't') c = '\t';
      }
      if (n + 1 < cap) out[n++] = c;
    }
    if (a->stmt >= a->stmt_end)
      return (cprime_gas_err(a, a->line, "unterminated section name"), (cstr)0);
    a->stmt++;
    out[n] = 0;
    if (quoted) *quoted = 1;
    return out;
  }
  const char* s = a->stmt;
  while (a->stmt < a->stmt_end
         && (cprime_gas_is_ident(*a->stmt) || *a->stmt == '-' || *a->stmt == '+'))
    a->stmt++;
  if (a->stmt == s) return 0;
  return cprime_gas_dupn(a, s, (u64)(a->stmt - s));
}

static void cprime_gas_text_emit(CprimeGas* a, u8 v) {
  CprimeBuf* b = &a->obj->sec[a->section];
  cprime_emit_byte(b, v);
}

static int cprime_gas_align_to(CprimeGas* a, u64 align, i64 fill, int has_fill,
                        u64 max_skip, int has_max, u64 line) {
  if (!align) return cprime_gas_err(a, line, "alignment must be non-zero");
  if (align & (align - 1)) return cprime_gas_err(a, line, "alignment must be a power of two");
  u64 at = a->obj->sec[a->section].n;
  u64 pad = (align - (at % align)) % align;
  if (has_max && max_skip && pad > max_skip) pad = 0;
  if (!pad) return 1;
  u8 v = (u8)(has_fill ? fill : (a->section == CPRIME_SEC_TEXT ? 0x90 : 0));
  for (u64 i = 0; i < pad; i++) cprime_gas_text_emit(a, v);
  return !a->obj->sec[a->section].overflow;
}

static int cprime_gas_emit_value(CprimeGas* a, CprimeGasVal v, u32 width, int reloc_ok,
                          u64 line) {
  if (v.has_sym) {
    if (!reloc_ok || (width != 4 && width != 8))
      return cprime_gas_err(a, line, "symbolic value is not encodable at this width");
    if (v.pc_rel && width != 4)
      return cprime_gas_err(a, line, "a PC-relative expression must be four bytes");
    u64 at = a->obj->sec[a->section].n;
    if (v.pc_rel) {
      u32 f = (u32)(v.add + 4);
      for (u32 i = 0; i < 4; i++) cprime_gas_text_emit(a, (u8)(f >> (8 * i)));
    } else {
      for (u32 i = 0; i < width; i++) cprime_gas_text_emit(a, 0);
    }
    CprimeOutSym* s = cprime_obj_sym(a->obj, v.sym);
    if (!s) return cprime_gas_err(a, line, "out of memory creating a symbol");
    cprime_obj_reloc_add(a->obj, at,
                     v.pc_rel ? CPRIME_REL_REL32
                              : (width == 8 ? CPRIME_REL_ABS64 : CPRIME_REL_ABS32),
                     a->section, s->index, v.pc_rel ? v.add - 4 : v.add);
    return 1;
  }
  if (!v.known && v.deferred) {
    for (u32 i = 0; i < width; i++) cprime_gas_text_emit(a, 0);
    return 1;
  }
  for (u32 i = 0; i < width; i++) cprime_gas_text_emit(a, (u8)((u64)v.v >> (8 * i)));
  return 1;
}

static int cprime_gas_emit_string(CprimeGas* a, int nul, u64 line) {
  cprime_gas_skip(a);
  if (a->stmt >= a->stmt_end || *a->stmt != '"')
    return cprime_gas_err(a, line, "expected a quoted string");
  a->stmt++;
  while (a->stmt < a->stmt_end && *a->stmt != '"') {
    u8 c = (u8)*a->stmt++;
    if (c == '\\') {
      if (a->stmt >= a->stmt_end)
        return cprime_gas_err(a, line, "unterminated string escape");
      c = (u8)*a->stmt++;
      if (c == 'n') c = '\n';
      else if (c == 'r') c = '\r';
      else if (c == 't') c = '\t';
      else if (c == 'b') c = '\b';
      else if (c == 'f') c = '\f';
      else if (c == 'v') c = '\v';
      else if (c == 'a') c = '\a';
      else if (c >= '0' && c <= '7') {
        u32 v = c - '0';
        for (u32 k = 0; k < 2 && a->stmt < a->stmt_end
             && *a->stmt >= '0' && *a->stmt <= '7'; k++)
          v = v * 8 + (u32)(*a->stmt++ - '0');
        c = (u8)v;
      } else if (c == 'x') {
        u32 v = 0, nd = 0;
        while (nd < 2 && a->stmt < a->stmt_end) {
          char h = *a->stmt;
          u32 d = h >= '0' && h <= '9' ? (u32)(h - '0')
                 : h >= 'a' && h <= 'f' ? (u32)(h - 'a' + 10)
                 : h >= 'A' && h <= 'F' ? (u32)(h - 'A' + 10) : 99;
          if (d > 15) break;
          v = v * 16 + d; nd++; a->stmt++;
        }
        c = (u8)v;
      }
    }
    cprime_gas_text_emit(a, c);
  }
  if (a->stmt >= a->stmt_end || *a->stmt != '"')
    return cprime_gas_err(a, line, "unterminated string");
  a->stmt++;
  if (nul) cprime_gas_text_emit(a, 0);
  return 1;
}

static int cprime_gas_set_symbol(CprimeGas* a, cstr name, CprimeGasVal v) {
  for (u32 i = 0; i < a->ncur_sets; i++) {
    if (cprime_gas_eq(a->cur_sets[i].name, name)) {
      a->cur_sets[i].val = v;
      return 1;
    }
  }
  if (a->ncur_sets >= a->cur_setcap) {
    u32 cap = a->cur_setcap ? a->cur_setcap * 2 : 128;
    CprimeGasSet* p = (CprimeGasSet*)cprime_alloc(a->arena,
                                      (u64)cap * sizeof(CprimeGasSet), 8);
    if (!p) return cprime_gas_err(a, a->line, "out of memory storing assembler symbol");
    for (u32 i = 0; i < a->ncur_sets; i++) p[i] = a->cur_sets[i];
    a->cur_sets = p;
    a->cur_setcap = cap;
  }
  a->cur_sets[a->ncur_sets].name = name;
  a->cur_sets[a->ncur_sets].val = v;
  a->ncur_sets++;
  return 1;
}

static int cprime_gas_define_label(CprimeGas* a, cstr name) {
  CprimeOutSym* prior = cprime_obj_sym_find(a->obj, name);
  CprimeOutSym* s = cprime_obj_sym(a->obj, name);
  if (!s) return cprime_gas_err(a, a->line, "out of memory creating a label");
  if (prior && prior->defined)
    return cprime_gas_err(a, a->line, "symbol is defined more than once");
  if (!prior) s->is_global = 0;
  if (name[0] == '.' && name[1] == 'L') s->is_global = 0;
  s->defined = 1;
  s->section = a->section;
  s->offset = a->obj->sec[a->section].n;
  return 1;
}

static int cprime_gas_directive(CprimeGas* a, cstr d) {
  u64 line = a->line;
  if (cprime_gas_eq(d, ".text")) { a->previous = a->section; a->section = CPRIME_SEC_TEXT; return 1; }
  if (cprime_gas_eq(d, ".data")) { a->previous = a->section; a->section = CPRIME_SEC_DATA; return 1; }
  if (cprime_gas_eq(d, ".bss")) { a->previous = a->section; a->section = CPRIME_SEC_BSS; return 1; }
  if (cprime_gas_eq(d, ".rdata") || cprime_gas_eq(d, ".rodata")) {
    a->previous = a->section; a->section = CPRIME_SEC_RDATA; return 1;
  }
  if (cprime_gas_eq(d, ".section") || cprime_gas_eq(d, ".pushsection")) {
    cstr sec = cprime_gas_read_name_any(a, 0);
    if (!sec) return cprime_gas_err(a, line, "expected a section name");
    cstr flags = 0;
    cprime_gas_skip(a);
    if (cprime_gas_eatc(a, ',')) {
      cprime_gas_skip(a);
      if (a->stmt < a->stmt_end && *a->stmt == '"')
        flags = cprime_gas_read_name_any(a, 0);
      else flags = cprime_gas_ident(a);
    }
    if (cprime_gas_eq(d, ".pushsection")) {
      if (a->nsec_stack >= 32)
        return cprime_gas_err(a, line, "section stack is too deep");
      a->sec_stack[a->nsec_stack++] = a->section;
      a->previous = a->section;
    } else {
      a->previous = a->section;
    }
    a->section = (u32)cprime_gas_section_for(sec, flags);
    // Flags, @progbits, and section-specific settings follow the name; the
    // module's canonical section category has already captured their meaning.
    a->stmt = a->stmt_end;
    return 1;
  }
  if (cprime_gas_eq(d, ".popsection")) {
    if (!a->nsec_stack) return cprime_gas_err(a, line, ".popsection without .pushsection");
    a->previous = a->section;
    a->section = a->sec_stack[--a->nsec_stack];
    return 1;
  }
  if (cprime_gas_eq(d, ".previous")) {
    u32 t = a->section;
    a->section = a->previous;
    a->previous = t;
    return 1;
  }
  if (cprime_gas_eq(d, ".globl") || cprime_gas_eq(d, ".global")
      || cprime_gas_eq(d, ".weak") || cprime_gas_eq(d, ".hidden")
      || cprime_gas_eq(d, ".local") || cprime_gas_eq(d, ".extern")) {
    int weak = cprime_gas_eq(d, ".weak");
    int local = cprime_gas_eq(d, ".local");
    for (;;) {
      cstr name = cprime_gas_read_name_any(a, 0);
      if (!name) return cprime_gas_err(a, line, "expected a symbol name");
      CprimeOutSym* s = cprime_obj_sym(a->obj, name);
      if (!s) return cprime_gas_err(a, line, "out of memory creating a symbol");
      if (weak) { s->is_weak = 1; s->is_global = 1; }
      else if (local) s->is_global = 0;
      else if (cprime_gas_eq(d, ".globl") || cprime_gas_eq(d, ".global")) s->is_global = 1;
      // .hidden and .extern are linkage declarations.  cprime's module model
      // has no export table, so hidden deliberately stays link-visible.
      if (!cprime_gas_eatc(a, ',')) break;
    }
    return 1;
  }
  if (cprime_gas_eq(d, ".type")) {
    cstr name = cprime_gas_read_name_any(a, 0);
    if (!name || !cprime_gas_eatc(a, ',')) return cprime_gas_err(a, line, "malformed .type");
    cprime_gas_skip(a);
    if (a->stmt < a->stmt_end && *a->stmt == '@') a->stmt++;
    cstr kind = cprime_gas_ident(a);
    CprimeOutSym* s = cprime_obj_sym(a->obj, name);
    if (!s || !kind) return cprime_gas_err(a, line, "malformed .type");
    if (cprime_gas_eq(kind, "function")) s->is_func = 1;
    else if (cprime_gas_eq(kind, "object") || cprime_gas_eq(kind, "notype")) s->is_func = 0;
    else if (cprime_gas_eq(kind, "tls_object")) s->is_func = 0;
    else return cprime_gas_err(a, line, "unknown .type kind");
    return 1;
  }
  if (cprime_gas_eq(d, ".size")) {
    cstr name = cprime_gas_read_name_any(a, 0);
    if (!name || !cprime_gas_eatc(a, ',')) return cprime_gas_err(a, line, "malformed .size");
    CprimeGasVal v;
    if (!cprime_gas_expr_required(a, &v)) return 0;
    if (v.has_sym) return cprime_gas_err(a, line, ".size needs an absolute expression");
    CprimeOutSym* s = cprime_obj_sym(a->obj, name);
    if (!s) return cprime_gas_err(a, line, "out of memory creating a symbol");
    s->size = (u32)v.v;
    return 1;
  }
  if (cprime_gas_eq(d, ".set") || cprime_gas_eq(d, ".equ") || cprime_gas_eq(d, ".equiv")) {
    cstr name = cprime_gas_read_name_any(a, 0);
    if (!name || !cprime_gas_eatc(a, ',')) return cprime_gas_err(a, line, "malformed symbol assignment");
    CprimeGasVal v;
    if (!cprime_gas_expr_required(a, &v)) return 0;
    return cprime_gas_set_symbol(a, name, v);
  }
  if (cprime_gas_eq(d, ".byte") || cprime_gas_eq(d, ".word") || cprime_gas_eq(d, ".short")
      || cprime_gas_eq(d, ".value") || cprime_gas_eq(d, ".long") || cprime_gas_eq(d, ".int")
      || cprime_gas_eq(d, ".quad")) {
    u32 width = (cprime_gas_eq(d, ".byte")) ? 1
              : (cprime_gas_eq(d, ".word") || cprime_gas_eq(d, ".short")
                 || cprime_gas_eq(d, ".value")) ? 2
              : cprime_gas_eq(d, ".quad") ? 8 : 4;
    for (;;) {
      CprimeGasVal v;
      if (!cprime_gas_expr_required(a, &v)) return 0;
      if (!cprime_gas_emit_value(a, v, width, width >= 4, line)) return 0;
      if (!cprime_gas_eatc(a, ',')) break;
    }
    return 1;
  }
  if (cprime_gas_eq(d, ".fill")) {
    CprimeGasVal rv, sv, fv;
    if (!cprime_gas_expr_required(a, &rv)) return 0;
    if (!cprime_gas_eatc(a, ',')) return cprime_gas_err(a, line, ".fill needs a size");
    if (!cprime_gas_expr_required(a, &sv)) return 0;
    if (cprime_gas_eatc(a, ',')) { if (!cprime_gas_expr_required(a, &fv)) return 0; }
    else fv = cprime_gas_vnum(0);
    if (rv.has_sym || sv.has_sym || fv.has_sym || rv.v < 0 || sv.v < 0)
      return cprime_gas_err(a, line, ".fill needs absolute non-negative values");
    u64 count = (u64)rv.v, size = (u64)sv.v;
    if (!size) return 1;
    if (count > 16777216ull / size)
      return cprime_gas_err(a, line, ".fill count is too large");
    for (u64 i = 0; i < count; i++)
      for (u64 k = 0; k < size; k++)
        cprime_gas_text_emit(a, (u8)((u64)fv.v >> (8 * (k & 7))));
    return 1;
  }
  if (cprime_gas_eq(d, ".zero") || cprime_gas_eq(d, ".skip") || cprime_gas_eq(d, ".space")) {
    CprimeGasVal nv, fv;
    if (!cprime_gas_expr_required(a, &nv)) return 0;
    if (cprime_gas_eatc(a, ',')) { if (!cprime_gas_expr_required(a, &fv)) return 0; }
    else fv = cprime_gas_vnum(0);
    if (nv.has_sym || fv.has_sym || nv.v < 0 || (u64)nv.v > (1u << 26))
      return cprime_gas_err(a, line, ".zero/.skip size is out of range");
    for (i64 i = 0; i < nv.v; i++) cprime_gas_text_emit(a, (u8)fv.v);
    return 1;
  }
  if (cprime_gas_eq(d, ".org")) {
    CprimeGasVal ov, fv;
    if (!cprime_gas_expr_required(a, &ov)) return 0;
    if (cprime_gas_eatc(a, ',')) { if (!cprime_gas_expr_required(a, &fv)) return 0; }
    else fv = cprime_gas_vnum(a->section == CPRIME_SEC_TEXT ? 0x90 : 0);
    if (ov.has_sym || fv.has_sym || ov.v < 0)
      return cprime_gas_err(a, line, ".org needs an absolute offset");
    CprimeBuf* b = &a->obj->sec[a->section];
    if ((u64)ov.v < b->n)
      return cprime_gas_err(a, line, ".org cannot move backwards in a section");
    while (b->n < (u64)ov.v) cprime_gas_text_emit(a, (u8)fv.v);
    return 1;
  }
  if (cprime_gas_eq(d, ".balign") || cprime_gas_eq(d, ".align")
      || cprime_gas_eq(d, ".p2align")) {
    CprimeGasVal av, fv, mv;
    if (!cprime_gas_expr_required(a, &av)) return 0;
    if (cprime_gas_eatc(a, ',')) {
      cprime_gas_skip(a);
      if (a->stmt < a->stmt_end && *a->stmt != ',') {
        if (!cprime_gas_expr_required(a, &fv)) return 0;
      } else fv = cprime_gas_vnum(-1);
    } else fv = cprime_gas_vnum(-1);
    int hasmax = 0;
    mv = cprime_gas_vnum(0);
    if (cprime_gas_eatc(a, ',')) {
      if (!cprime_gas_expr_required(a, &mv)) return 0;
      hasmax = 1;
    }
    if (av.has_sym || av.v < 0)
      return cprime_gas_err(a, line, "alignment must be absolute");
    u64 align = (u64)av.v;
    if (cprime_gas_eq(d, ".p2align")) {
      if (align > 20) return cprime_gas_err(a, line, "alignment is too large");
      align = 1ull << align;
    }
    int has_fill = !fv.has_sym && fv.v >= 0;
    return cprime_gas_align_to(a, align, fv.v, has_fill,
                        mv.has_sym ? 0 : (u64)mv.v, hasmax, line);
  }
  if (cprime_gas_eq(d, ".ascii") || cprime_gas_eq(d, ".asciz") || cprime_gas_eq(d, ".string")) {
    int nul = !cprime_gas_eq(d, ".ascii");
    for (;;) {
      if (!cprime_gas_emit_string(a, nul, line)) return 0;
      if (!cprime_gas_eatc(a, ',')) break;
    }
    return 1;
  }
  if (cprime_gas_eq(d, ".comm") || cprime_gas_eq(d, ".lcomm")) {
    cstr name = cprime_gas_read_name_any(a, 0);
    if (!name || !cprime_gas_eatc(a, ',')) return cprime_gas_err(a, line, "malformed .comm");
    CprimeGasVal sz, al;
    if (!cprime_gas_expr_required(a, &sz)) return 0;
    al = cprime_gas_vnum(1);
    if (cprime_gas_eatc(a, ',')) { if (!cprime_gas_expr_required(a, &al)) return 0; }
    if (sz.has_sym || al.has_sym || sz.v < 0 || al.v < 0)
      return cprime_gas_err(a, line, ".comm needs absolute sizes");
    u64 align = al.v ? (u64)al.v : 1;
    u64 at = cprime_obj_sec_zeros(a->obj, CPRIME_SEC_BSS, (u64)sz.v, align);
    CprimeOutSym* s = cprime_obj_sym(a->obj, name);
    if (!s) return cprime_gas_err(a, line, "out of memory creating a symbol");
    s->section = CPRIME_SEC_BSS;
    s->offset = at;
    s->size = (u32)sz.v;
    s->defined = 1;
    s->is_global = (u8)(cprime_gas_eq(d, ".comm") ? 1 : 0);
    return 1;
  }
  if (cprime_gas_eq(d, ".reloc")) {
    // Byte-section vocabulary retained for -Sbytes round trips.
    CprimeGasVal kv, av;
    if (!cprime_gas_expr_required(a, &kv) || !cprime_gas_eatc(a, ','))
      return cprime_gas_err(a, line, "malformed .reloc");
    cstr sym = cprime_gas_read_name_any(a, 0);
    if (!sym || !cprime_gas_eatc(a, ',')) return cprime_gas_err(a, line, "malformed .reloc");
    if (!cprime_gas_expr_required(a, &av)) return 0;
    if (kv.has_sym || av.has_sym) return cprime_gas_err(a, line, ".reloc needs absolute values");
    u32 kind = (u32)kv.v;
    u32 width = kind == CPRIME_REL_ABS64 ? 8
               : kind == CPRIME_REL_SECTION ? 2
               : (kind >= CPRIME_REL_REL32 && kind <= CPRIME_REL_IMPORT) ? 4 : 0;
    if (!width) return cprime_gas_err(a, line, "unknown relocation kind");
    u64 field = kind == CPRIME_REL_REL32 ? (u64)(av.v + 4)
               : (kind >= CPRIME_REL_REL32_1 && kind <= CPRIME_REL_REL32_5)
                 ? (u64)(av.v + 4 + (i64)(kind - CPRIME_REL_REL32)) : (u64)av.v;
    u64 at = a->obj->sec[a->section].n;
    for (u32 i = 0; i < width; i++) cprime_gas_text_emit(a, (u8)(field >> (8 * i)));
    CprimeOutSym* s = cprime_obj_sym(a->obj, sym);
    if (!s) return cprime_gas_err(a, line, "out of memory creating a symbol");
    cprime_obj_reloc_add(a->obj, at, kind, a->section, s->index, av.v);
    return 1;
  }
  if (cprime_gas_eq(d, ".file") || cprime_gas_eq(d, ".ident") || cprime_gas_eq(d, ".loc")
      || cprime_gas_eq(d, ".line") || cprime_gas_eq(d, ".option") || cprime_gas_eq(d, ".code64")
      || cprime_gas_eq(d, ".att_syntax") || cprime_gas_eq(d, ".intel_syntax")
      || cprime_gas_eq(d, ".addrsig") || cprime_gas_eq(d, ".addrsig_sym"))
    return 1;
  return cprime_gas_err(a, line, "unsupported assembly directive");
}

static int cprime_gas_statement(CprimeGas* a) {
  cprime_gas_skip(a);
  if (cprime_gas_end(a)) return 1;
  u64 line = a->line;
  // Labels, including GAS numeric local labels.
  for (;;) {
    const char* save = a->stmt;
    cstr name = (a->stmt < a->stmt_end && *a->stmt == '"')
                ? cprime_gas_read_name_any(a, 0) : cprime_gas_ident(a);
    if (!name) { a->stmt = save; break; }
    cprime_gas_skip(a);
    if (a->stmt >= a->stmt_end || *a->stmt != ':') {
      a->stmt = save;
      break;
    }
    a->stmt++;
    int digits = name[0] >= '0' && name[0] <= '9';
    for (u64 i = 0; digits && name[i]; i++)
      if (name[i] < '0' || name[i] > '9') digits = 0;
    if (digits) {
      u32 num = 0;
      for (u64 i = 0; name[i]; i++) num = num * 10 + (u32)(name[i] - '0');
      if (num >= 1000) return cprime_gas_err(a, line, "numeric label is too large");
      a->num_count[num]++;
      CprimeRTxt t; cprime_rt_init(&t);
      cprime_rt_puts(&t, ".Lcprime_num_");
      cprime_rt_u64(&t, num);
      cprime_rt_ch(&t, '_');
      cprime_rt_u64(&t, a->num_count[num]);
      name = cprime_gas_dupn(a, t.s, t.n);
    }
    if (!cprime_gas_define_label(a, name)) return 0;
    cprime_gas_skip(a);
    if (cprime_gas_end(a)) return 1;
  }
  if (cprime_gas_end(a)) return 1;
  // Assembler variable assignment: NAME = EXPR.
  {
    const char* save = a->stmt;
    cstr name = cprime_gas_ident(a);
    if (name) {
      cprime_gas_skip(a);
      if (a->stmt < a->stmt_end && *a->stmt == '=') {
        a->stmt++;
        CprimeGasVal v;
        if (!cprime_gas_expr_required(a, &v)) return 0;
        return cprime_gas_set_symbol(a, name, v);
      }
    }
    a->stmt = save;
  }
  if (*a->stmt == '.') {
    cstr d = cprime_gas_ident(a);
    if (!d || !cprime_gas_directive(a, d)) return 0;
  } else {
    if (!cprime_gas_instruction(a)) return 0;
  }
  cprime_gas_skip(a);
  if (!cprime_gas_end(a))
    return cprime_gas_err(a, line, "trailing text after statement");
  return 1;
}

static void cprime_gas_trim(const char* s, const char* e,
                     const char** a, const char** b) {
  while (s < e && (*s == ' ' || *s == '\t' || *s == '\r')) s++;
  while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r')) e--;
  *a = s; *b = e;
}

static int cprime_gas_line_is(const char* s, const char* e, cstr d) {
  const char* a; const char* b;
  cprime_gas_trim(s, e, &a, &b);
  u64 n = 0;
  while (d[n]) n++;
  if ((u64)(b - a) < n) return 0;
  for (u64 i = 0; i < n; i++) if (a[i] != d[i]) return 0;
  return (u64)(b - a) == n || a[n] == ' ' || a[n] == '\t'
         || a[n] == '#' || a[n] == ';';
}

static int cprime_gas_process_range(CprimeGas* a, u64 start, u64 end, u32 depth) {
  if (depth > 64) return cprime_gas_err(a, a->line, ".rept nesting is too deep");
  u64 p = start;
  u64 line_no = 0;
  while (p < end) {
    line_no++;
    u64 ls = p;
    while (p < end && a->text[p] != '\n') p++;
    u64 le = p;
    if (le > ls && a->text[le - 1] == '\r') le--;
    u64 next = p < end ? p + 1 : p;
    a->line = (u32)line_no;
    // Strip GAS comments outside quoted strings.  A '#' at the start of a
    // line is also the preprocessor's `# 1 "file"` marker in `.S` output.
    {
      char quote = 0;
      for (u64 i = ls; i < le; i++) {
        char c = a->text[i];
        if (quote) {
          if (c == '\\' && i + 1 < le) i++;
          else if (c == quote) quote = 0;
          continue;
        }
        if (c == '"' || c == '\'') { quote = c; continue; }
        if (c == '#' || (c == '/' && i + 1 < le && a->text[i + 1] == '/')) {
          le = i;
          break;
        }
      }
    }
    const char* ta; const char* tb;
    cprime_gas_trim(a->text + ls, a->text + le, &ta, &tb);
    if (ta == tb || *ta == '#') { p = next; continue; }
    if (cprime_gas_line_is(ta, tb, ".rept")) {
      const char* pstart = ta + 5;
      const char* pend = tb;
      while (pstart < pend && (*pstart == ' ' || *pstart == '\t')) pstart++;
      u64 save_e = (u64)(a->stmt_end - a->text);
      const char* old_s = a->stmt;
      a->stmt = pstart;
      a->stmt_end = pend;
      CprimeGasVal count;
      int ok = cprime_gas_expr_required(a, &count);
      a->stmt = old_s;
      a->stmt_end = a->text + save_e;
      if (!ok) return 0;
      if (count.has_sym || count.v < 0 || count.v > 1000000)
        return cprime_gas_err(a, line_no, ".rept count is out of range");
      // Find the matching .endr, counting nested .rept directives.
      u64 q = next;
      u32 nest = 1;
      u64 body_end = 0, after = 0;
      while (q < end) {
        u64 qs = q;
        while (q < end && a->text[q] != '\n') q++;
        u64 qe = q;
        if (qe > qs && a->text[qe - 1] == '\r') qe--;
        u64 qn = q < end ? q + 1 : q;
        if (cprime_gas_line_is(a->text + qs, a->text + qe, ".rept")) nest++;
        else if (cprime_gas_line_is(a->text + qs, a->text + qe, ".endr")) {
          nest--;
          if (!nest) { body_end = qs; after = qn; break; }
        }
        q = qn;
      }
      if (!body_end) return cprime_gas_err(a, line_no, ".rept without .endr");
      for (i64 rep = 0; rep < count.v; rep++) {
        a->line = (u32)line_no;
        if (!cprime_gas_process_range(a, next, body_end, depth + 1)) return 0;
      }
      p = after;
      continue;
    }
    if (cprime_gas_line_is(ta, tb, ".endr"))
      return cprime_gas_err(a, line_no, ".endr without .rept");
    // Split a physical line at semicolons outside quotes and parentheses.
    const char* q = ta;
    const char* seg = q;
    int par = 0; char quote = 0;
    while (q <= tb) {
      char c = q < tb ? *q : '\0';
      int split = (q == tb) || (c == ';' && !par && !quote);
      if (split) {
        const char* sa; const char* sb;
        cprime_gas_trim(seg, q, &sa, &sb);
        if (sa < sb) {
          a->stmt = sa;
          a->stmt_end = sb;
          if (!cprime_gas_statement(a)) return 0;
        }
        seg = q + 1;
      } else if (quote) {
        if (c == '\\' && q + 1 < tb) { q++; }
        else if (c == quote) quote = 0;
      } else if (c == '"' || c == '\'') {
        quote = c;
      } else if (c == '(') par++;
      else if (c == ')' && par) par--;
      q++;
    }
    p = next;
  }
  return 1;
}

static u64 cprime_gas_hash_bytes(u64 h, const void* p, u64 n) {
  const u8* b = (const u8*)p;
  for (u64 i = 0; i < n; i++) { h ^= b[i]; h *= 1099511628211ull; }
  return h;
}

static u64 cprime_gas_hash_cstr(u64 h, cstr s) {
  if (!s) return cprime_gas_hash_bytes(h, "", 1);
  while (*s) { h ^= (u8)*s++; h *= 1099511628211ull; }
  return h;
}

static u64 cprime_gas_obj_sig(CprimeObj* o, CprimeGas* a) {
  u64 h = 1469598103934665603ull;
  for (u32 s = 0; s < CPRIME_SEC_MAX; s++) h = cprime_gas_hash_bytes(h, &o->sec[s].n, sizeof(u64));
  for (u32 i = 0; i < o->nsyms; i++) {
    CprimeOutSym* s = o->syms[i];
    h = cprime_gas_hash_cstr(h, s->name);
    h = cprime_gas_hash_bytes(h, &s->defined, sizeof(s->defined));
    h = cprime_gas_hash_bytes(h, &s->section, sizeof(s->section));
    h = cprime_gas_hash_bytes(h, &s->offset, sizeof(s->offset));
    h = cprime_gas_hash_bytes(h, &s->size, sizeof(s->size));
    h = cprime_gas_hash_bytes(h, &s->is_func, sizeof(s->is_func));
  }
  h = cprime_gas_hash_bytes(h, &o->nrel, sizeof(o->nrel));
  for (u32 i = 0; i < o->nrel; i++) {
    CprimeReloc* r = &o->rel[i];
    h = cprime_gas_hash_bytes(h, &r->at, sizeof(r->at));
    h = cprime_gas_hash_bytes(h, &r->kind, sizeof(r->kind));
    h = cprime_gas_hash_bytes(h, &r->section, sizeof(r->section));
    h = cprime_gas_hash_bytes(h, &r->addend, sizeof(r->addend));
    if (r->sym < o->nsyms) h = cprime_gas_hash_cstr(h, o->syms[r->sym]->name);
  }
  for (u32 i = 0; i < a->ncur_sets; i++) {
    h = cprime_gas_hash_cstr(h, a->cur_sets[i].name);
    h = cprime_gas_hash_bytes(h, &a->cur_sets[i].val.v, sizeof(i64));
    h = cprime_gas_hash_bytes(h, &a->cur_sets[i].val.add, sizeof(i64));
    h = cprime_gas_hash_bytes(h, &a->cur_sets[i].val.sym, sizeof(cstr));
    h = cprime_gas_hash_bytes(h, &a->cur_sets[i].val.has_sym, sizeof(u8));
  }
  return h;
}

static void cprime_gas_snapshot(CprimeObj* o, CprimeGasState* st) {
  if (!st) return;
  for (u32 i = 0; i < o->nsyms; i++) {
    CprimeOutSym* s = o->syms[i];
    if (!s || !s->name || !s->defined) continue;
    cprime_gas_state_sym_set(st, s->name, s->section, s->offset, 0, 0);
  }
}

static void cprime_gas_snapshot_sets(CprimeGas* a) {
  if (!a->state) return;
  for (u32 i = 0; i < a->ncur_sets; i++)
    (void)cprime_gas_state_set_put(a->state, a->cur_sets[i].name, a->cur_sets[i].val);
}

static int cprime_gas_assemble(CprimeObj* o, const u8* data, u64 len,
                        u32* err_line, cstr* err_out) {
  if (err_line) *err_line = 0;
  if (err_out) *err_out = 0;
  if (!o || !o->arena) return 0;
  CprimeArena* final_arena = o->arena;
  CprimeGasState* st = cprime_gas_state_new(final_arena);
  if (!st) {
    if (err_out) *err_out = "assembler could not allocate state";
    return 0;
  }
  for (u32 pass = 1; pass <= 12; pass++) {
    CprimeArena scratch;
    cprime_arena_init(&scratch, 64 * 1024);
    if (cprime_arena_full(&scratch)) {
      if (err_out) *err_out = "assembler could not allocate a pass arena";
      return 0;
    }
    CprimeObj work;
    cprime_obj_init(&work, &scratch);
    CprimeGas a;
    u64 z = 0;
    while (z < sizeof(a)) ((u8*)&a)[z++] = 0;
    a.obj = &work;
    a.arena = &scratch;
    a.state = st;
    a.text = (const char*)data;
    a.len = len;
    a.pass = pass;
    a.section = CPRIME_SEC_TEXT;
    a.previous = CPRIME_SEC_TEXT;
    a.num_count = (u32*)cprime_alloc0(&scratch, 1000 * sizeof(u32), 4);
    if (!a.num_count) {
      cprime_arena_free(&scratch);
      if (err_out) *err_out = "assembler could not allocate numeric labels";
      return 0;
    }
    if (!cprime_gas_process_range(&a, 0, len, 0)) {
      if (err_line) *err_line = a.err_line;
      if (err_out) {
        cstr msg = a.err ? a.err : "assembly syntax error";
        u64 n = 0; while (msg[n]) n++;
        char* keep = (char*)cprime_alloc(final_arena, n + 1, 1);
        if (keep) {
          for (u64 i = 0; i <= n; i++) keep[i] = msg[i];
          *err_out = keep;
        } else *err_out = "assembly syntax error";
      }
      cprime_arena_free(&scratch);
      return 0;
    }
    u64 sig = cprime_gas_obj_sig(&work, &a);
    cprime_gas_snapshot_sets(&a);
    cprime_gas_snapshot(&work, st);
    int stable = pass >= 3 && sig == st->prev_sig;
    cprime_arena_free(&scratch);
    if (stable) {
      // Re-run the converged pass into the caller's module.  Earlier passes
      // used disposable arenas, so a million-line assembly cannot accumulate
      // several copies of every label and relocation in the main arena.
      cprime_obj_init(o, final_arena);
      CprimeGas fin;
      z = 0;
      while (z < sizeof(fin)) ((u8*)&fin)[z++] = 0;
      fin.obj = o;
      fin.arena = final_arena;
      fin.state = st;
      fin.text = (const char*)data;
      fin.len = len;
      fin.pass = pass;
      fin.section = CPRIME_SEC_TEXT;
      fin.previous = CPRIME_SEC_TEXT;
      fin.num_count = (u32*)cprime_alloc0(final_arena, 1000 * sizeof(u32), 4);
      if (!fin.num_count) {
        if (err_out) *err_out = "assembler could not allocate numeric labels";
        return 0;
      }
      if (!cprime_gas_process_range(&fin, 0, len, 0)) {
        if (err_line) *err_line = fin.err_line;
        if (err_out) *err_out = fin.err ? fin.err : "assembly syntax error";
        return 0;
      }
      return 1;
    }
    st->prev_sig = sig;
  }
  if (err_line) *err_line = 0;
  if (err_out) *err_out = "assembly did not reach a fixed point";
  return 0;
}

// Public entry used by the driver.  It keeps the old name because the module
// model and every caller are shared with the compiler's own emitter.
static int cprime_obj_assemble(CprimeObj* o, const u8* data, u64 len, cstr path,
                           u32* err_line, cstr* err_out) {
  (void)path;
  return cprime_gas_assemble(o, data, len, err_line, err_out);
}

// Assemble an inline-asm template into a throwaway module, then splice its
// .text bytes and relocations into the translation unit at the current cursor.
// Local labels are given private names in the destination module; references
// to named C/C++ objects stay mapped to the unit's own symbol table.
static int cprime_gas_emit_inline(CprimeObj* dst, const u8* text, u64 len,
                              u32* err_line, cstr* err_out) {
  if (err_line) *err_line = 0;
  if (err_out) *err_out = 0;
  CprimeObj tmp;
  cprime_obj_init(&tmp, dst->arena);
  if (!cprime_gas_assemble(&tmp, text, len, err_line, err_out)) return 0;
  u64 base[CPRIME_SEC_MAX];
  for (u32 s = 0; s < CPRIME_SEC_MAX; s++) {
    if (s != CPRIME_SEC_TEXT && dst->sec[s].n) {
      u64 aligned = (dst->sec[s].n + 15) & ~15ull;
      while (dst->sec[s].n < aligned) cprime_emit_byte(&dst->sec[s], 0);
    }
    base[s] = dst->sec[s].n;
    if (!tmp.sec[s].n) continue;
    if (s == CPRIME_SEC_BSS) {
      base[s] = cprime_obj_sec_zeros(dst, s, tmp.sec[s].n, 1);
    } else {
      base[s] = cprime_obj_sec_append(dst, s, tmp.sec[s].p, tmp.sec[s].n, 1);
    }
    if (dst->sec[s].overflow) {
      if (err_out) *err_out = "out of memory appending inline assembly";
      return 0;
    }
  }
  u32* smap = (u32*)cprime_alloc0(dst->arena,
                              (u64)(tmp.nsyms + 1) * sizeof(u32), 8);
  if (!smap) {
    if (err_out) *err_out = "out of memory appending inline assembly";
    return 0;
  }
  u64 serial = dst->nsyms + 1;
  for (u32 i = 0; i < tmp.nsyms; i++) {
    CprimeOutSym* s = tmp.syms[i];
    CprimeOutSym* d = 0;
    int local = !s->is_global || (s->name && s->name[0] == '.'
                                  && s->name[1] == 'L');
    if (s->defined && local) {
      d = cprime_obj_sym_unique(dst, s->name, (u32)serial++);
      if (d) {
        d->defined = 1;
        d->section = s->section;
        d->offset = (s->section < CPRIME_SEC_MAX ? base[s->section] : 0) + s->offset;
        d->is_func = s->is_func;
        d->is_global = 0;
        d->size = s->size;
      }
    } else if (s->defined) {
      d = cprime_obj_sym(dst, s->name);
      if (d && !d->defined) {
        d->defined = 1;
        d->section = s->section;
        d->offset = (s->section < CPRIME_SEC_MAX ? base[s->section] : 0) + s->offset;
        d->is_func = s->is_func;
        d->is_global = 1;
        d->size = s->size;
      }
    } else {
      d = cprime_obj_sym(dst, s->name);
    }
    if (!d) {
      if (err_out) *err_out = "out of memory mapping inline assembly symbols";
      return 0;
    }
    smap[i] = d->index;
  }
  for (u32 i = 0; i < tmp.nrel; i++) {
    CprimeReloc* r = &tmp.rel[i];
    if (r->section >= CPRIME_SEC_MAX || r->sym >= tmp.nsyms) continue;
    cprime_obj_reloc_add(dst, base[r->section] + r->at, r->kind, r->section,
                     smap[r->sym], r->addend);
  }
  return 1;
}
