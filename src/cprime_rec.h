// cprime - opt-in instruction recording for mnemonic assembly output.
//
// Normal compilation emits bytes only.  When `-S` is active the encoder also
// records the instruction it just wrote, together with labels and the symbolic
// operands it already knows.  Nothing here runs for a normal compile: the
// recorder pointer is null and every call site is guarded by `cprime_rec_on`.

enum {
  CPRIME_REC_INSN = 1,
  CPRIME_REC_LABEL = 2
};

typedef struct CprimeRecEnt {
  u64  at;
  u64  len;
  u32  seq;
  u8   kind;
  cstr text;
} CprimeRecEnt;

typedef struct CprimeRec {
  CprimeArena*  arena;
  CprimeObj*    obj;
  CprimeRecEnt* v;
  u32       n;
  u32       cap;
  u32       seq;
  u64       next_fn;
  cstr      err;
} CprimeRec;

static CprimeRec* cprime_rec_active = 0;

#define cprime_rec_on (cprime_rec_active != 0)
#define cprime_rec_mark_n() (cprime_rec_active ? cprime_rec_active->n : 0u)
#define cprime_rec_mark_fn() (cprime_rec_active ? cprime_rec_active->next_fn : (u64)0)
#define cprime_rec_restore(mark_n, mark_fn) do { \
    if (cprime_rec_active) { \
      cprime_rec_active->n = (mark_n); \
      cprime_rec_active->next_fn = (mark_fn); \
    } \
  } while (0)

static CprimeRec* cprime_rec_start(CprimeObj* o) {
  if (!o || !o->arena) return 0;
  CprimeRec* r = (CprimeRec*)cprime_alloc0(o->arena, sizeof(CprimeRec), 8);
  if (!r) return 0;
  r->arena = o->arena;
  r->obj = o;
  o->asm_rec = r;
  cprime_rec_active = r;
  return r;
}

static void cprime_rec_stop(CprimeObj* o) {
  cprime_rec_active = 0;
  (void)o;
}

static void cprime_rec_set_active(CprimeObj* o) {
  cprime_rec_active = o ? (CprimeRec*)o->asm_rec : 0;
}

static cstr cprime_rec_keep(CprimeRec* r, cstr s, u64 n) {
  if (!r) return "";
  char* p = (char*)cprime_alloc(r->arena, n + 1, 1);
  if (!p) {
    if (!r->err) r->err = "out of memory recording instructions";
    return "";
  }
  for (u64 i = 0; i < n; i++) p[i] = s[i];
  p[n] = 0;
  return p;
}

static u32 cprime_rec_add(CprimeObj* o, u64 at, u64 len, u8 kind, cstr text, u64 n) {
  CprimeRec* r = o ? (CprimeRec*)o->asm_rec : 0;
  if (!r) return 0xFFFFFFFFu;
  if (r->n >= r->cap) {
    u32 cap = r->cap ? r->cap * 2 : 1024;
    CprimeRecEnt* grown = (CprimeRecEnt*)cprime_alloc(
        r->arena, (u64)cap * sizeof(CprimeRecEnt), 8);
    if (!grown) {
      if (!r->err) r->err = "out of memory recording instructions";
      return 0xFFFFFFFFu;
    }
    for (u32 i = 0; i < r->n; i++) grown[i] = r->v[i];
    r->v = grown;
    r->cap = cap;
  }
  CprimeRecEnt* e = &r->v[r->n];
  e->at = at;
  e->len = len;
  e->seq = ++r->seq;
  e->kind = kind;
  e->text = cprime_rec_keep(r, text, n);
  return r->n++;
}

static void cprime_rec_set_text(CprimeObj* o, u32 id, cstr s, u64 n) {
  CprimeRec* r = o ? (CprimeRec*)o->asm_rec : 0;
  if (!r || id >= r->n) return;
  r->v[id].text = cprime_rec_keep(r, s, n);
}

// A small non-allocating text builder for the recorder's canonical AT&T
// spelling.  It is only instantiated behind a `cprime_rec_on` guard.
typedef struct CprimeRTxt {
  char s[192];
  u32  n;
} CprimeRTxt;

static void cprime_rt_init(CprimeRTxt* t) { t->n = 0; t->s[0] = 0; }

static void cprime_rt_putn(CprimeRTxt* t, cstr s, u64 n) {
  for (u64 i = 0; i < n && t->n + 1 < sizeof(t->s); i++)
    t->s[t->n++] = s[i];
  t->s[t->n] = 0;
}

static void cprime_rt_puts(CprimeRTxt* t, cstr s) {
  u64 n = 0;
  while (s && s[n]) n++;
  cprime_rt_putn(t, s, n);
}

static void cprime_rt_ch(CprimeRTxt* t, char c) {
  if (t->n + 1 < sizeof(t->s)) {
    t->s[t->n++] = c;
    t->s[t->n] = 0;
  }
}

static void cprime_rt_u64(CprimeRTxt* t, u64 v) {
  char d[32];
  u32 n = 0;
  do { d[n++] = (char)('0' + (u32)(v % 10)); v /= 10; } while (v);
  while (n && t->n + 1 < sizeof(t->s)) t->s[t->n++] = d[--n];
  t->s[t->n] = 0;
}

static void cprime_rt_i64(CprimeRTxt* t, i64 v) {
  if (v < 0) {
    cprime_rt_ch(t, '-');
    cprime_rt_u64(t, (u64)(-(v + 1)) + 1);
  } else {
    cprime_rt_u64(t, (u64)v);
  }
}

static cstr cprime_rt_gpr_name(int r, int width) {
  static const cstr q[16] = {
    "%rax","%rcx","%rdx","%rbx","%rsp","%rbp","%rsi","%rdi",
    "%r8","%r9","%r10","%r11","%r12","%r13","%r14","%r15"
  };
  static const cstr d[16] = {
    "%eax","%ecx","%edx","%ebx","%esp","%ebp","%esi","%edi",
    "%r8d","%r9d","%r10d","%r11d","%r12d","%r13d","%r14d","%r15d"
  };
  static const cstr w[16] = {
    "%ax","%cx","%dx","%bx","%sp","%bp","%si","%di",
    "%r8w","%r9w","%r10w","%r11w","%r12w","%r13w","%r14w","%r15w"
  };
  static const cstr b[16] = {
    "%al","%cl","%dl","%bl","%spl","%bpl","%sil","%dil",
    "%r8b","%r9b","%r10b","%r11b","%r12b","%r13b","%r14b","%r15b"
  };
  r &= 15;
  if (width == 8) return q[r];
  if (width == 4) return d[r];
  if (width == 2) return w[r];
  return b[r];
}

static void cprime_rt_reg(CprimeRTxt* t, int r, int width) {
  cprime_rt_puts(t, cprime_rt_gpr_name(r, width));
}

static void cprime_rt_xmm(CprimeRTxt* t, int r) {
  cprime_rt_puts(t, "%xmm");
  cprime_rt_u64(t, (u64)(r & 15));
}

static void cprime_rt_mm(CprimeRTxt* t, int r) {
  cprime_rt_puts(t, "%mm");
  cprime_rt_u64(t, (u64)(r & 7));
}

static void cprime_rt_mem(CprimeRTxt* t, int base, i32 disp) {
  if (disp) cprime_rt_i64(t, (i64)disp);
  cprime_rt_ch(t, '(');
  cprime_rt_reg(t, base, 8);
  cprime_rt_ch(t, ')');
}

static void cprime_rt_imm(CprimeRTxt* t, i64 v) {
  cprime_rt_ch(t, '$');
  cprime_rt_i64(t, v);
}

static void cprime_rt_hex(CprimeRTxt* t, u64 v) {
  static const char hx[] = "0123456789abcdef";
  cprime_rt_puts(t, "$0x");
  char d[20];
  u32 n = 0;
  do { d[n++] = hx[v & 15]; v >>= 4; } while (v);
  while (n) cprime_rt_ch(t, d[--n]);
}

static void cprime_rt_symbol(CprimeRTxt* t, cstr s) {
  if (!s) s = "";
  int safe = s[0] && !(s[0] >= '0' && s[0] <= '9');
  for (u64 i = 0; safe && s[i]; i++) {
    char c = s[i];
    if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
          || (c >= '0' && c <= '9') || c == '_' || c == '.' || c == '$'
          || c == '?' || c == '@')) safe = 0;
  }
  if (safe) { cprime_rt_puts(t, s); return; }
  static const char hx[] = "0123456789abcdef";
  cprime_rt_ch(t, '"');
  for (u64 i = 0; s[i]; i++) {
    u8 c = (u8)s[i];
    if (c == '"' || c == '\\') { cprime_rt_ch(t, '\\'); cprime_rt_ch(t, (char)c); }
    else if (c == '\n') cprime_rt_puts(t, "\\n");
    else if (c == '\r') cprime_rt_puts(t, "\\r");
    else if (c == '\t') cprime_rt_puts(t, "\\t");
    else if (c < 32 || c >= 127) {
      cprime_rt_puts(t, "\\x");
      cprime_rt_ch(t, hx[(c >> 4) & 15]); cprime_rt_ch(t, hx[c & 15]);
    } else cprime_rt_ch(t, (char)c);
  }
  cprime_rt_ch(t, '"');
}

static void cprime_rt_symdisp(CprimeRTxt* t, cstr s, i64 add) {
  cprime_rt_symbol(t, s);
  if (add) {
    cprime_rt_puts(t, add > 0 ? " + " : " - ");
    cprime_rt_u64(t, (u64)(add > 0 ? add : -(add + 1) + 1));
  }
}

static void cprime_rt_mnem(CprimeRTxt* t, cstr base, char suffix) {
  cprime_rt_puts(t, base);
  if (suffix) cprime_rt_ch(t, suffix);
}

static char cprime_rt_suffix(u32 width) {
  if (width == 1) return 'b';
  if (width == 2) return 'w';
  if (width == 4) return 'l';
  return 'q';
}

static cstr cprime_rt_cc_name(u32 cc) {
  static const cstr n[16] = {
    "o","no","b","ae","e","ne","be","a",
    "s","ns","p","np","l","ge","le","g"
  };
  return cc < 16 ? n[cc] : "?";
}

static void cprime_rec_ins(CprimeObj* o, u64 at, u64 end, CprimeRTxt* t) {
  if (o && (CprimeRec*)o->asm_rec)
    (void)cprime_rec_add(o, at, end >= at ? end - at : 0,
                     CPRIME_REC_INSN, t->s, t->n);
}

static void cprime_rec_ins_text(CprimeObj* o, u64 at, u64 end, cstr s) {
  u64 n = 0;
  while (s && s[n]) n++;
  if (o && (CprimeRec*)o->asm_rec)
    (void)cprime_rec_add(o, at, end >= at ? end - at : 0,
                     CPRIME_REC_INSN, s, n);
}

static void cprime_rec_label(CprimeObj* o, u64 at, cstr prefix, u64 fnid, u64 lid) {
  if (!o || !(CprimeRec*)o->asm_rec) return;
  CprimeRTxt t;
  cprime_rt_init(&t);
  cprime_rt_puts(&t, prefix);
  cprime_rt_u64(&t, fnid);
  cprime_rt_ch(&t, '_');
  cprime_rt_u64(&t, lid);
  (void)cprime_rec_add(o, at, 0, CPRIME_REC_LABEL, t.s, t.n);
}

static void cprime_rec_abs_label(CprimeObj* o, u64 at, cstr prefix,
                             u64 fnid, u64 lid) {
  if (!o || !(CprimeRec*)o->asm_rec) return;
  CprimeRTxt t;
  cprime_rt_init(&t);
  cprime_rt_puts(&t, prefix);
  cprime_rt_u64(&t, fnid);
  cprime_rt_ch(&t, '_');
  cprime_rt_u64(&t, lid);
  (void)cprime_rec_add(o, at, 0, CPRIME_REC_LABEL, t.s, t.n);
}

static void cprime_rec_label_name(CprimeRTxt* t, cstr prefix, u64 fnid, u64 lid) {
  cprime_rt_puts(t, prefix);
  cprime_rt_u64(t, fnid);
  cprime_rt_ch(t, '_');
  cprime_rt_u64(t, lid);
}
