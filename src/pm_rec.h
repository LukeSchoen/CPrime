// cprime - opt-in instruction recording for mnemonic assembly output.
//
// Normal compilation emits bytes only.  When `-S` is active the encoder also
// records the instruction it just wrote, together with labels and the symbolic
// operands it already knows.  Nothing here runs for a normal compile: the
// recorder pointer is null and every call site is guarded by `pm_rec_on`.

enum {
  PM_REC_INSN = 1,
  PM_REC_LABEL = 2
};

typedef struct PmRecEnt {
  u64  at;
  u64  len;
  u32  seq;
  u8   kind;
  cstr text;
} PmRecEnt;

typedef struct PmRec {
  PmArena*  arena;
  PmObj*    obj;
  PmRecEnt* v;
  u32       n;
  u32       cap;
  u32       seq;
  u64       next_fn;
  cstr      err;
} PmRec;

static PmRec* pm_rec_active = 0;

#define pm_rec_on (pm_rec_active != 0)
#define pm_rec_mark_n() (pm_rec_active ? pm_rec_active->n : 0u)
#define pm_rec_mark_fn() (pm_rec_active ? pm_rec_active->next_fn : (u64)0)
#define pm_rec_restore(mark_n, mark_fn) do { \
    if (pm_rec_active) { \
      pm_rec_active->n = (mark_n); \
      pm_rec_active->next_fn = (mark_fn); \
    } \
  } while (0)

static PmRec* pm_rec_start(PmObj* o) {
  if (!o || !o->arena) return 0;
  PmRec* r = (PmRec*)pm_alloc0(o->arena, sizeof(PmRec), 8);
  if (!r) return 0;
  r->arena = o->arena;
  r->obj = o;
  o->asm_rec = r;
  pm_rec_active = r;
  return r;
}

static void pm_rec_stop(PmObj* o) {
  pm_rec_active = 0;
  (void)o;
}

static void pm_rec_set_active(PmObj* o) {
  pm_rec_active = o ? (PmRec*)o->asm_rec : 0;
}

static cstr pm_rec_keep(PmRec* r, cstr s, u64 n) {
  if (!r) return "";
  char* p = (char*)pm_alloc(r->arena, n + 1, 1);
  if (!p) {
    if (!r->err) r->err = "out of memory recording instructions";
    return "";
  }
  for (u64 i = 0; i < n; i++) p[i] = s[i];
  p[n] = 0;
  return p;
}

static u32 pm_rec_add(PmObj* o, u64 at, u64 len, u8 kind, cstr text, u64 n) {
  PmRec* r = o ? (PmRec*)o->asm_rec : 0;
  if (!r) return 0xFFFFFFFFu;
  if (r->n >= r->cap) {
    u32 cap = r->cap ? r->cap * 2 : 1024;
    PmRecEnt* grown = (PmRecEnt*)pm_alloc(
        r->arena, (u64)cap * sizeof(PmRecEnt), 8);
    if (!grown) {
      if (!r->err) r->err = "out of memory recording instructions";
      return 0xFFFFFFFFu;
    }
    for (u32 i = 0; i < r->n; i++) grown[i] = r->v[i];
    r->v = grown;
    r->cap = cap;
  }
  PmRecEnt* e = &r->v[r->n];
  e->at = at;
  e->len = len;
  e->seq = ++r->seq;
  e->kind = kind;
  e->text = pm_rec_keep(r, text, n);
  return r->n++;
}

static void pm_rec_set_text(PmObj* o, u32 id, cstr s, u64 n) {
  PmRec* r = o ? (PmRec*)o->asm_rec : 0;
  if (!r || id >= r->n) return;
  r->v[id].text = pm_rec_keep(r, s, n);
}

// A small non-allocating text builder for the recorder's canonical AT&T
// spelling.  It is only instantiated behind a `pm_rec_on` guard.
typedef struct PmRTxt {
  char s[192];
  u32  n;
} PmRTxt;

static void pm_rt_init(PmRTxt* t) { t->n = 0; t->s[0] = 0; }

static void pm_rt_putn(PmRTxt* t, cstr s, u64 n) {
  for (u64 i = 0; i < n && t->n + 1 < sizeof(t->s); i++)
    t->s[t->n++] = s[i];
  t->s[t->n] = 0;
}

static void pm_rt_puts(PmRTxt* t, cstr s) {
  u64 n = 0;
  while (s && s[n]) n++;
  pm_rt_putn(t, s, n);
}

static void pm_rt_ch(PmRTxt* t, char c) {
  if (t->n + 1 < sizeof(t->s)) {
    t->s[t->n++] = c;
    t->s[t->n] = 0;
  }
}

static void pm_rt_u64(PmRTxt* t, u64 v) {
  char d[32];
  u32 n = 0;
  do { d[n++] = (char)('0' + (u32)(v % 10)); v /= 10; } while (v);
  while (n && t->n + 1 < sizeof(t->s)) t->s[t->n++] = d[--n];
  t->s[t->n] = 0;
}

static void pm_rt_i64(PmRTxt* t, i64 v) {
  if (v < 0) {
    pm_rt_ch(t, '-');
    pm_rt_u64(t, (u64)(-(v + 1)) + 1);
  } else {
    pm_rt_u64(t, (u64)v);
  }
}

static cstr pm_rt_gpr_name(int r, int width) {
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

static void pm_rt_reg(PmRTxt* t, int r, int width) {
  pm_rt_puts(t, pm_rt_gpr_name(r, width));
}

static void pm_rt_xmm(PmRTxt* t, int r) {
  pm_rt_puts(t, "%xmm");
  pm_rt_u64(t, (u64)(r & 15));
}

static void pm_rt_mm(PmRTxt* t, int r) {
  pm_rt_puts(t, "%mm");
  pm_rt_u64(t, (u64)(r & 7));
}

static void pm_rt_mem(PmRTxt* t, int base, i32 disp) {
  if (disp) pm_rt_i64(t, (i64)disp);
  pm_rt_ch(t, '(');
  pm_rt_reg(t, base, 8);
  pm_rt_ch(t, ')');
}

static void pm_rt_imm(PmRTxt* t, i64 v) {
  pm_rt_ch(t, '$');
  pm_rt_i64(t, v);
}

static void pm_rt_hex(PmRTxt* t, u64 v) {
  static const char hx[] = "0123456789abcdef";
  pm_rt_puts(t, "$0x");
  char d[20];
  u32 n = 0;
  do { d[n++] = hx[v & 15]; v >>= 4; } while (v);
  while (n) pm_rt_ch(t, d[--n]);
}

static void pm_rt_symbol(PmRTxt* t, cstr s) {
  if (!s) s = "";
  int safe = s[0] && !(s[0] >= '0' && s[0] <= '9');
  for (u64 i = 0; safe && s[i]; i++) {
    char c = s[i];
    if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
          || (c >= '0' && c <= '9') || c == '_' || c == '.' || c == '$'
          || c == '?' || c == '@')) safe = 0;
  }
  if (safe) { pm_rt_puts(t, s); return; }
  static const char hx[] = "0123456789abcdef";
  pm_rt_ch(t, '"');
  for (u64 i = 0; s[i]; i++) {
    u8 c = (u8)s[i];
    if (c == '"' || c == '\\') { pm_rt_ch(t, '\\'); pm_rt_ch(t, (char)c); }
    else if (c == '\n') pm_rt_puts(t, "\\n");
    else if (c == '\r') pm_rt_puts(t, "\\r");
    else if (c == '\t') pm_rt_puts(t, "\\t");
    else if (c < 32 || c >= 127) {
      pm_rt_puts(t, "\\x");
      pm_rt_ch(t, hx[(c >> 4) & 15]); pm_rt_ch(t, hx[c & 15]);
    } else pm_rt_ch(t, (char)c);
  }
  pm_rt_ch(t, '"');
}

static void pm_rt_symdisp(PmRTxt* t, cstr s, i64 add) {
  pm_rt_symbol(t, s);
  if (add) {
    pm_rt_puts(t, add > 0 ? " + " : " - ");
    pm_rt_u64(t, (u64)(add > 0 ? add : -(add + 1) + 1));
  }
}

static void pm_rt_mnem(PmRTxt* t, cstr base, char suffix) {
  pm_rt_puts(t, base);
  if (suffix) pm_rt_ch(t, suffix);
}

static char pm_rt_suffix(u32 width) {
  if (width == 1) return 'b';
  if (width == 2) return 'w';
  if (width == 4) return 'l';
  return 'q';
}

static cstr pm_rt_cc_name(u32 cc) {
  static const cstr n[16] = {
    "o","no","b","ae","e","ne","be","a",
    "s","ns","p","np","l","ge","le","g"
  };
  return cc < 16 ? n[cc] : "?";
}

static void pm_rec_ins(PmObj* o, u64 at, u64 end, PmRTxt* t) {
  if (o && (PmRec*)o->asm_rec)
    (void)pm_rec_add(o, at, end >= at ? end - at : 0,
                     PM_REC_INSN, t->s, t->n);
}

static void pm_rec_ins_text(PmObj* o, u64 at, u64 end, cstr s) {
  u64 n = 0;
  while (s && s[n]) n++;
  if (o && (PmRec*)o->asm_rec)
    (void)pm_rec_add(o, at, end >= at ? end - at : 0,
                     PM_REC_INSN, s, n);
}

static void pm_rec_label(PmObj* o, u64 at, cstr prefix, u64 fnid, u64 lid) {
  if (!o || !(PmRec*)o->asm_rec) return;
  PmRTxt t;
  pm_rt_init(&t);
  pm_rt_puts(&t, prefix);
  pm_rt_u64(&t, fnid);
  pm_rt_ch(&t, '_');
  pm_rt_u64(&t, lid);
  (void)pm_rec_add(o, at, 0, PM_REC_LABEL, t.s, t.n);
}

static void pm_rec_abs_label(PmObj* o, u64 at, cstr prefix,
                             u64 fnid, u64 lid) {
  if (!o || !(PmRec*)o->asm_rec) return;
  PmRTxt t;
  pm_rt_init(&t);
  pm_rt_puts(&t, prefix);
  pm_rt_u64(&t, fnid);
  pm_rt_ch(&t, '_');
  pm_rt_u64(&t, lid);
  (void)pm_rec_add(o, at, 0, PM_REC_LABEL, t.s, t.n);
}

static void pm_rec_label_name(PmRTxt* t, cstr prefix, u64 fnid, u64 lid) {
  pm_rt_puts(t, prefix);
  pm_rt_u64(t, fnid);
  pm_rt_ch(t, '_');
  pm_rt_u64(t, lid);
}
