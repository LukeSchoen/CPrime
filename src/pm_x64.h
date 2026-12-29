// cprime - the x86-64 encoder.
//
// This is the "how" half of the backend: it lays bytes down and records the
// relocations the object writer needs.  It knows nothing about the language,
// which is the whole point of keeping it behind one surface (architecture.md,
// section 6).  Only the forms the code generator asks for are here, because a
// byte nobody emits is a byte nobody has to maintain.

enum {
  X_AX = 0, X_CX = 1, X_DX = 2, X_BX = 3, X_SP = 4, X_BP = 5, X_SI = 6, X_DI = 7,
  X_8 = 8, X_9 = 9, X_10 = 10, X_11 = 11, X_12 = 12, X_13 = 13, X_14 = 14, X_15 = 15
};

// condition codes, as the low nibble of a jcc/setcc
enum {
  XC_O = 0, XC_NO = 1, XC_B = 2, XC_AE = 3, XC_E = 4, XC_NE = 5,
  XC_BE = 6, XC_A = 7, XC_S = 8, XC_NS = 9, XC_P = 10, XC_NP = 11,
  XC_L = 12, XC_GE = 13, XC_LE = 14, XC_G = 15,
  XC_NONE = 16   // not a condition: an unconditional jump
};

// Synthetic labels in mnemonic output live in a namespace no compiler label
// id can reach, so a large generated function cannot collide with them.
enum {
  PM_REC_SYN_EH_ENTRY = 0x70000001u,
  PM_REC_SYN_EH_POP = 0x70000100u,
  PM_REC_SYN_PROBE = 0x70000200u,
  PM_REC_SYN_PROBE_DONE = 0x70000201u,
  PM_REC_SYN_PROBE_WALK = 0x70000202u,
  PM_REC_SYN_PROBE_BACK = 0x70000203u
};

static void x_rec_finish_on(PmBuf* b, u64 at, PmRTxt* t);
static void x_rec_text_on(PmBuf* b, u64 at, cstr text);
static void x_rec_rr_on(PmBuf* b, u64 at, cstr base, int width, int src, int dst);
static void x_rec_rr_op_on(PmBuf* b, u64 at, cstr mnem, int width, int src, int dst);
static void x_rec_r_on(PmBuf* b, u64 at, cstr mnem, int width, int reg);
static void x_rec_ri_on(PmBuf* b, u64 at, cstr base, int width, i64 imm, int dst);
static void x_rec_rm_on(PmBuf* b, u64 at, cstr base, int width, int dst,
                        int mem_base, i32 disp);
static void x_rec_mr_on(PmBuf* b, u64 at, cstr base, int width, int mem_base,
                        i32 disp, int src);
static void x_rec_mi_on(PmBuf* b, u64 at, cstr base, int width, int mem_base,
                        i32 disp, i64 imm);
static void x_rec_xr_on(PmBuf* b, u64 at, cstr mnem, int gpr_width, int gpr, int xmm);
static void x_rec_rx_on(PmBuf* b, u64 at, cstr mnem, int gpr_width, int gpr, int xmm);

// Normal compilation only executes a pointer test here.  The parameter lives
// in the conditional and is never evaluated while recording is off.
#define x_rec_begin(b) (pm_rec_on ? (b)->n : (u64)0)
#define x_rec_finish(b, at, t) \
  ((void)(pm_rec_on ? x_rec_finish_on((b), (at), (t)) : (void)0))
#define x_rec_text(b, at, text) \
  ((void)(pm_rec_on ? x_rec_text_on((b), (at), (text)) : (void)0))
#define x_rec_rr(b, at, base, width, src, dst) \
  ((void)(pm_rec_on ? x_rec_rr_on((b), (at), (base), (width), (src), (dst)) : (void)0))
#define x_rec_rr_op(b, at, mnem, width, src, dst) \
  ((void)(pm_rec_on ? x_rec_rr_op_on((b), (at), (mnem), (width), (src), (dst)) : (void)0))
#define x_rec_r(b, at, mnem, width, reg) \
  ((void)(pm_rec_on ? x_rec_r_on((b), (at), (mnem), (width), (reg)) : (void)0))
#define x_rec_ri(b, at, base, width, imm, dst) \
  ((void)(pm_rec_on ? x_rec_ri_on((b), (at), (base), (width), (imm), (dst)) : (void)0))
#define x_rec_rm(b, at, base, width, dst, mem_base, disp) \
  ((void)(pm_rec_on ? x_rec_rm_on((b), (at), (base), (width), (dst), (mem_base), (disp)) : (void)0))
#define x_rec_mr(b, at, base, width, mem_base, disp, src) \
  ((void)(pm_rec_on ? x_rec_mr_on((b), (at), (base), (width), (mem_base), (disp), (src)) : (void)0))
#define x_rec_mi(b, at, base, width, mem_base, disp, imm) \
  ((void)(pm_rec_on ? x_rec_mi_on((b), (at), (base), (width), (mem_base), (disp), (imm)) : (void)0))
#define x_rec_xr(b, at, mnem, gpr_width, gpr, xmm) \
  ((void)(pm_rec_on ? x_rec_xr_on((b), (at), (mnem), (gpr_width), (gpr), (xmm)) : (void)0))
#define x_rec_rx(b, at, mnem, gpr_width, gpr, xmm) \
  ((void)(pm_rec_on ? x_rec_rx_on((b), (at), (mnem), (gpr_width), (gpr), (xmm)) : (void)0))

static void x_rex(PmBuf* b, int w, int r, int x, int bse) {
  u8 rex = (u8)(0x40 | ((w & 1) << 3) | ((r & 8) ? 4 : 0)
                | ((x & 8) ? 2 : 0) | ((bse & 8) ? 1 : 0));
  if (rex != 0x40 || w) pm_emit_byte(b, rex);
}

static void x_modrm(PmBuf* b, int mod, int reg, int rm) {
  pm_emit_byte(b, (u8)((mod << 6) | ((reg & 7) << 3) | (rm & 7)));
}

// [base + disp], with the SIB byte when the base register needs one.
static void x_mem(PmBuf* b, int reg, int base, i32 disp) {
  int need_sib = ((base & 7) == X_SP);
  int mod;
  if (disp == 0 && (base & 7) != X_BP) mod = 0;
  else if (disp >= -128 && disp <= 127) mod = 1;
  else mod = 2;
  x_modrm(b, mod, reg, need_sib ? 4 : (base & 7));
  if (need_sib) pm_emit_byte(b, (u8)((0 << 6) | (4 << 3) | (base & 7)));
  if (mod == 1) pm_emit_byte(b, (u8)disp);
  else if (mod == 2) pm_emit_u32(b, (u32)disp);
}

// [rip + disp32]: the only way this compiler reaches a symbol, which is what
// keeps the image free of absolute addresses in code.
static void x_mem_rip(PmBuf* b, int reg, i32 disp) {
  x_modrm(b, 0, reg, 5);
  pm_emit_u32(b, (u32)disp);
}

// --- the forms -------------------------------------------------------------

static void x_mov_ri(PmBuf* b, int dst, u64 imm) {
  // Prefer the shortest form that still produces the exact 64-bit value.
  // The direct emitter uses this for every integer literal, including the
  // very common 0/1 and small signed constants that previously each cost the
  // ten-byte movabs encoding.
  u64 ra = x_rec_begin(b);
  if ((imm >> 32) == 0) {
    if (dst >= 8) pm_emit_byte(b, 0x41);
    pm_emit_byte(b, (u8)(0xB8 + (dst & 7)));
    pm_emit_u32(b, (u32)imm);
    x_rec_ri(b, ra, "mov", 8, (i64)(u32)imm, dst);
    return;
  }
  if ((i64)imm >= -2147483647LL - 1 && (i64)imm <= 2147483647LL) {
    x_rex(b, 1, 0, 0, dst);
    pm_emit_byte(b, 0xC7);
    x_modrm(b, 3, 0, dst);
    pm_emit_u32(b, (u32)imm);
    x_rec_ri(b, ra, "mov", 8, (i64)(i32)imm, dst);
    return;
  }
  x_rex(b, 1, 0, 0, dst);
  pm_emit_byte(b, (u8)(0xB8 + (dst & 7)));
  for (u32 i = 0; i < 8; i++) pm_emit_byte(b, (u8)(imm >> (8 * i)));
  x_rec_ri(b, ra, "mov", 8, (i64)imm, dst);
}

static void x_mov_ri32(PmBuf* b, int dst, i32 imm) {
  // The 32-bit form: it zero-extends into the full register, which is what
  // every caller wants, and it needs no REX.W.  Writing REX.W with a four-byte
  // immediate would make the processor read the next instruction as data.
  u64 ra = x_rec_begin(b);
  if (dst >= 8) pm_emit_byte(b, 0x41);
  pm_emit_byte(b, (u8)(0xB8 + (dst & 7)));
  pm_emit_u32(b, (u32)imm);
  x_rec_ri(b, ra, "mov", 4, (i64)imm, dst);
}

// A 64-bit register set from a sign-extended 32-bit immediate.
static void x_mov_ri_sx(PmBuf* b, int dst, i32 imm) {
  u64 ra = x_rec_begin(b);
  x_rex(b, 1, 0, 0, dst);
  pm_emit_byte(b, 0xC7);
  x_modrm(b, 3, 0, dst);
  pm_emit_u32(b, (u32)imm);
  x_rec_ri(b, ra, "mov", 8, (i64)imm, dst);
}

static void x_mov_rr(PmBuf* b, int dst, int src) {
  u64 ra = x_rec_begin(b);
  x_rex(b, 1, src, 0, dst);
  pm_emit_byte(b, 0x89);
  x_modrm(b, 3, src, dst);
  x_rec_rr(b, ra, "mov", 8, src, dst);
}

static void x_mov_rm(PmBuf* b, int dst, int base, i32 disp) {
  u64 ra = x_rec_begin(b);
  x_rex(b, 1, dst, 0, base);
  pm_emit_byte(b, 0x8B);
  x_mem(b, dst, base, disp);
  x_rec_rm(b, ra, "mov", 8, dst, base, disp);
}

static void x_mov_mr(PmBuf* b, int base, i32 disp, int src) {
  u64 ra = x_rec_begin(b);
  x_rex(b, 1, src, 0, base);
  pm_emit_byte(b, 0x89);
  x_mem(b, src, base, disp);
  x_rec_mr(b, ra, "mov", 8, base, disp, src);
}

static void x_mov_mi32(PmBuf* b, int base, i32 disp, i32 imm) {
  u64 ra = x_rec_begin(b);
  x_rex(b, 1, 0, 0, base);
  pm_emit_byte(b, 0xC7);
  x_mem(b, 0, base, disp);
  pm_emit_u32(b, (u32)imm);
  x_rec_mi(b, ra, "mov", 8, base, disp, (i64)imm);
}

// The narrow loads and stores.  A one-byte store is what a char local wants;
// using the 64-bit form would write three bytes it does not own.
static void x_mov_rm_sz(PmBuf* b, int dst, int base, i32 disp, u32 size, int is_signed) {
  if (size == 8) { x_mov_rm(b, dst, base, disp); return; }
  u64 ra = x_rec_begin(b);
  if (size == 4) {
    // One instruction, not two: `movsxd r64, r/m32` loads and sign-extends in a
    // single form, and the plain 32-bit load is already zero-extending.  The
    // path this replaces loaded into the low half and then extended it with a
    // second instruction, which is one instruction per variable read - and a
    // read is the most common thing the generator emits.
    if (is_signed) {
      x_rex(b, 1, dst, 0, base);
      pm_emit_byte(b, 0x63);
      x_mem(b, dst, base, disp);
      if (pm_rec_on) {
        PmRTxt t; pm_rt_init(&t);
        pm_rt_puts(&t, "movslq "); pm_rt_mem(&t, base, disp);
        pm_rt_puts(&t, ", "); pm_rt_reg(&t, dst, 8);
        x_rec_finish(b, ra, &t);
      }
    } else {
      x_rex(b, 0, dst, 0, base);
      pm_emit_byte(b, 0x8B);
      x_mem(b, dst, base, disp);
      x_rec_rm(b, ra, "mov", 4, dst, base, disp);
    }
    return;
  }
  if (size == 2) {
    x_rex(b, 1, dst, 0, base);
    pm_emit_byte(b, 0x0F);
    pm_emit_byte(b, (u8)(is_signed ? 0xBF : 0xB7));
    x_mem(b, dst, base, disp);
    if (pm_rec_on) {
      PmRTxt t; pm_rt_init(&t);
      pm_rt_puts(&t, is_signed ? "movswq " : "movzwq ");
      pm_rt_mem(&t, base, disp); pm_rt_puts(&t, ", ");
      pm_rt_reg(&t, dst, 8);
      x_rec_finish(b, ra, &t);
    }
    return;
  }
  x_rex(b, 1, dst, 0, base);
  pm_emit_byte(b, 0x0F);
  pm_emit_byte(b, (u8)(is_signed ? 0xBE : 0xB6));
  x_mem(b, dst, base, disp);
  if (pm_rec_on) {
    PmRTxt t; pm_rt_init(&t);
    pm_rt_puts(&t, is_signed ? "movsbq " : "movzbq ");
    pm_rt_mem(&t, base, disp); pm_rt_puts(&t, ", ");
    pm_rt_reg(&t, dst, 8);
    x_rec_finish(b, ra, &t);
  }
}

static void x_mov_mr_sz(PmBuf* b, int base, i32 disp, int src, u32 size) {
  if (size == 8) { x_mov_mr(b, base, disp, src); return; }
  u64 ra = x_rec_begin(b);
  // The store must be the width of the object: a four-byte store of a one-byte
  // value writes three bytes the object does not own.
  if (size == 2) pm_emit_byte(b, 0x66);
  x_rex(b, 0, src, 0, base);
  pm_emit_byte(b, (u8)(size == 1 ? 0x88 : 0x89));
  x_mem(b, src, base, disp);
  x_rec_mr(b, ra, "mov", (int)size, base, disp, src);
}

// Atomic x86 forms.  xchg with a memory destination is atomic without an
// explicit LOCK prefix; cmpxchg needs one.  The compare-exchange keeps its
// comparand in RAX and returns the old value there, which is the processor's
// own contract.
static void x_xchg_mr_sz(PmBuf* b, int base, i32 disp, int reg, u32 size) {
  u64 ra = x_rec_begin(b);
  if (size == 2) pm_emit_byte(b, 0x66);
  x_rex(b, size == 8, reg, 0, base);
  pm_emit_byte(b, (u8)(size == 1 ? 0x86 : 0x87));
  x_mem(b, reg, base, disp);
  if (pm_rec_on) {
    PmRTxt t; pm_rt_init(&t);
    pm_rt_mnem(&t, "xchg", pm_rt_suffix(size)); pm_rt_ch(&t, ' ');
    pm_rt_reg(&t, reg, (int)size); pm_rt_puts(&t, ", ");
    pm_rt_mem(&t, base, disp);
    x_rec_finish(b, ra, &t);
  }
}

static void x_cmpxchg_mr_sz(PmBuf* b, int base, i32 disp, int reg, u32 size) {
  u64 ra = x_rec_begin(b);
  pm_emit_byte(b, 0xF0);                 // LOCK
  if (size == 2) pm_emit_byte(b, 0x66);
  x_rex(b, size == 8, reg, 0, base);
  pm_emit_byte(b, 0x0F);
  pm_emit_byte(b, (u8)(size == 1 ? 0xB0 : 0xB1));
  x_mem(b, reg, base, disp);
  if (pm_rec_on) {
    PmRTxt t; pm_rt_init(&t);
    pm_rt_puts(&t, "lock cmpxchg");
    pm_rt_ch(&t, pm_rt_suffix(size)); pm_rt_ch(&t, ' ');
    pm_rt_reg(&t, reg, (int)size); pm_rt_puts(&t, ", ");
    pm_rt_mem(&t, base, disp);
    x_rec_finish(b, ra, &t);
  }
}

static void x_mfence(PmBuf* b) {
  u64 ra = x_rec_begin(b);
  pm_emit_byte(b, 0x0F);
  pm_emit_byte(b, 0xAE);
  pm_emit_byte(b, 0xF0);
  x_rec_text(b, ra, "mfence");
}

static void x_lea(PmBuf* b, int dst, int base, i32 disp) {
  u64 ra = x_rec_begin(b);
  x_rex(b, 1, dst, 0, base);
  pm_emit_byte(b, 0x8D);
  x_mem(b, dst, base, disp);
  x_rec_rm(b, ra, "lea", 8, dst, base, disp);
}

static void x_lea_rip(PmBuf* b, int dst, i32 disp) {
  u64 ra = x_rec_begin(b);
  x_rex(b, 1, dst, 0, 0);
  pm_emit_byte(b, 0x8D);
  x_mem_rip(b, dst, disp);
  if (pm_rec_on) {
    PmRTxt t; pm_rt_init(&t);
    pm_rt_puts(&t, "leaq "); pm_rt_i64(&t, disp); pm_rt_puts(&t, "(%rip), ");
    pm_rt_reg(&t, dst, 8);
    x_rec_finish(b, ra, &t);
  }
}

static void x_alu_rr(PmBuf* b, u8 op, int dst, int src) {   // op: 01 add, 29 sub, ...
  u64 ra = x_rec_begin(b);
  x_rex(b, 1, src, 0, dst);
  pm_emit_byte(b, op);
  x_modrm(b, 3, src, dst);
  cstr nm = op == 0x01 ? "add" : op == 0x29 ? "sub" : op == 0x21 ? "and"
           : op == 0x09 ? "or" : op == 0x31 ? "xor" : op == 0x39 ? "cmp" : 0;
  if (nm) x_rec_rr(b, ra, nm, 8, src, dst);
}

static void x_alu_ri32(PmBuf* b, u8 ext, int dst, i32 imm) {  // 81 /ext id
  u64 ra = x_rec_begin(b);
  if (imm >= -128 && imm <= 127) {
    x_rex(b, 1, 0, 0, dst);
    pm_emit_byte(b, 0x83);
    x_modrm(b, 3, ext, dst);
    pm_emit_byte(b, (u8)imm);
    cstr nm = ext == 0 ? "add" : ext == 5 ? "sub" : ext == 4 ? "and"
             : ext == 1 ? "or" : ext == 6 ? "xor" : ext == 7 ? "cmp" : 0;
    if (nm) x_rec_ri(b, ra, nm, 8, imm, dst);
    return;
  }
  x_rex(b, 1, 0, 0, dst);
  pm_emit_byte(b, 0x81);
  x_modrm(b, 3, ext, dst);
  pm_emit_u32(b, (u32)imm);
  cstr nm = ext == 0 ? "add" : ext == 5 ? "sub" : ext == 4 ? "and"
           : ext == 1 ? "or" : ext == 6 ? "xor" : ext == 7 ? "cmp" : 0;
  if (nm) x_rec_ri(b, ra, nm, 8, imm, dst);
}

static void x_add_rr(PmBuf* b, int d, int s) { x_alu_rr(b, 0x01, d, s); }
static void x_sub_rr(PmBuf* b, int d, int s) { x_alu_rr(b, 0x29, d, s); }
static void x_and_rr(PmBuf* b, int d, int s) { x_alu_rr(b, 0x21, d, s); }
static void x_or_rr(PmBuf* b, int d, int s)  { x_alu_rr(b, 0x09, d, s); }
static void x_xor_rr(PmBuf* b, int d, int s) { x_alu_rr(b, 0x31, d, s); }
static void x_xor_rr32(PmBuf* b, int d, int s) {
  u64 ra = x_rec_begin(b);
  x_rex(b, 0, s, 0, d);
  pm_emit_byte(b, 0x31);
  x_modrm(b, 3, s, d);
  x_rec_rr(b, ra, "xor", 4, s, d);
}
static void x_cmp_rr(PmBuf* b, int d, int s) { x_alu_rr(b, 0x39, d, s); }
static void x_test_rr(PmBuf* b, int d, int s) {
  u64 ra = x_rec_begin(b);
  x_rex(b, 1, s, 0, d);
  pm_emit_byte(b, 0x85);
  x_modrm(b, 3, s, d);
  x_rec_rr(b, ra, "test", 8, s, d);
}
static void x_add_ri(PmBuf* b, int d, i32 v) { x_alu_ri32(b, 0, d, v); }
static void x_sub_ri(PmBuf* b, int d, i32 v) { x_alu_ri32(b, 5, d, v); }
static void x_and_ri(PmBuf* b, int d, i32 v) { x_alu_ri32(b, 4, d, v); }
static void x_or_ri(PmBuf* b, int d, i32 v)  { x_alu_ri32(b, 1, d, v); }
static void x_xor_ri(PmBuf* b, int d, i32 v) { x_alu_ri32(b, 6, d, v); }
static void x_cmp_ri(PmBuf* b, int d, i32 v) { x_alu_ri32(b, 7, d, v); }

static void x_imul_rr(PmBuf* b, int d, int s) {
  u64 ra = x_rec_begin(b);
  x_rex(b, 1, d, 0, s);
  pm_emit_byte(b, 0x0F);
  pm_emit_byte(b, 0xAF);
  x_modrm(b, 3, d, s);
  x_rec_rr_op(b, ra, "imulq", 8, s, d);
}

// imul r64, r/m64, imm: the three-operand form, which is how a constant
// multiplication becomes one instruction instead of a move into a scratch
// register and a two-operand multiply.
static void x_imul_ri(PmBuf* b, int d, i32 v) {
  u64 ra = x_rec_begin(b);
  if (v >= -128 && v <= 127) {
    x_rex(b, 1, d, 0, d);
    pm_emit_byte(b, 0x6B);
    x_modrm(b, 3, d, d);
    pm_emit_byte(b, (u8)v);
    if (pm_rec_on) {
      PmRTxt t; pm_rt_init(&t);
      pm_rt_puts(&t, "imulq "); pm_rt_imm(&t, v); pm_rt_puts(&t, ", ");
      pm_rt_reg(&t, d, 8); pm_rt_puts(&t, ", "); pm_rt_reg(&t, d, 8);
      x_rec_finish(b, ra, &t);
    }
    return;
  }
  x_rex(b, 1, d, 0, d);
  pm_emit_byte(b, 0x69);
  x_modrm(b, 3, d, d);
  pm_emit_u32(b, (u32)v);
  if (pm_rec_on) {
    PmRTxt t; pm_rt_init(&t);
    pm_rt_puts(&t, "imulq "); pm_rt_imm(&t, v); pm_rt_puts(&t, ", ");
    pm_rt_reg(&t, d, 8); pm_rt_puts(&t, ", "); pm_rt_reg(&t, d, 8);
    x_rec_finish(b, ra, &t);
  }
}

// Unary group F7: /2 not, /3 neg, /6 div, /7 idiv, /5 imul (one operand).
static void x_unary(PmBuf* b, u8 ext, int r) {
  u64 ra = x_rec_begin(b);
  x_rex(b, 1, 0, 0, r);
  pm_emit_byte(b, 0xF7);
  x_modrm(b, 3, ext, r);
  cstr nm = ext == 2 ? "notq" : ext == 3 ? "negq" : ext == 6 ? "divq"
           : ext == 7 ? "idivq" : 0;
  if (nm) x_rec_r(b, ra, nm, 8, r);
}

static void x_neg(PmBuf* b, int r) { x_unary(b, 3, r); }
static void x_not(PmBuf* b, int r) { x_unary(b, 2, r); }
static void x_cqo(PmBuf* b) {
  u64 ra = x_rec_begin(b);
  pm_emit_byte(b, 0x48); pm_emit_byte(b, 0x99);
  x_rec_text(b, ra, "cqo");
}

// Register-to-register extension of the low byte or word.  The narrowing casts
// need this without touching memory, because the frame's temporaries may be
// live across a conversion.
static void x_movsx8(PmBuf* b, int dst, int src) {
  u64 ra = x_rec_begin(b);
  x_rex(b, 1, dst, 0, src);
  pm_emit_byte(b, 0x0F); pm_emit_byte(b, 0xBE);
  x_modrm(b, 3, dst, src);
  if (pm_rec_on) {
    PmRTxt t; pm_rt_init(&t);
    pm_rt_puts(&t, "movsbq "); pm_rt_reg(&t, src, 1);
    pm_rt_puts(&t, ", "); pm_rt_reg(&t, dst, 8);
    x_rec_finish(b, ra, &t);
  }
}
static void x_movsx16(PmBuf* b, int dst, int src) {
  u64 ra = x_rec_begin(b);
  x_rex(b, 1, dst, 0, src);
  pm_emit_byte(b, 0x0F); pm_emit_byte(b, 0xBF);
  x_modrm(b, 3, dst, src);
  if (pm_rec_on) {
    PmRTxt t; pm_rt_init(&t);
    pm_rt_puts(&t, "movswq "); pm_rt_reg(&t, src, 2);
    pm_rt_puts(&t, ", "); pm_rt_reg(&t, dst, 8);
    x_rec_finish(b, ra, &t);
  }
}
static void x_movzx8(PmBuf* b, int dst, int src) {
  u64 ra = x_rec_begin(b);
  x_rex(b, 1, dst, 0, src);
  pm_emit_byte(b, 0x0F); pm_emit_byte(b, 0xB6);
  x_modrm(b, 3, dst, src);
  if (pm_rec_on) {
    PmRTxt t; pm_rt_init(&t);
    pm_rt_puts(&t, "movzbq "); pm_rt_reg(&t, src, 1);
    pm_rt_puts(&t, ", "); pm_rt_reg(&t, dst, 8);
    x_rec_finish(b, ra, &t);
  }
}
static void x_movzx16(PmBuf* b, int dst, int src) {
  u64 ra = x_rec_begin(b);
  x_rex(b, 1, dst, 0, src);
  pm_emit_byte(b, 0x0F); pm_emit_byte(b, 0xB7);
  x_modrm(b, 3, dst, src);
  if (pm_rec_on) {
    PmRTxt t; pm_rt_init(&t);
    pm_rt_puts(&t, "movzwq "); pm_rt_reg(&t, src, 2);
    pm_rt_puts(&t, ", "); pm_rt_reg(&t, dst, 8);
    x_rec_finish(b, ra, &t);
  }
}
static void x_movsxd(PmBuf* b, int dst, int src) {
  u64 ra = x_rec_begin(b);
  x_rex(b, 1, dst, 0, src);
  pm_emit_byte(b, 0x63);
  x_modrm(b, 3, dst, src);
  if (pm_rec_on) {
    PmRTxt t; pm_rt_init(&t);
    pm_rt_puts(&t, "movslq "); pm_rt_reg(&t, src, 4);
    pm_rt_puts(&t, ", "); pm_rt_reg(&t, dst, 8);
    x_rec_finish(b, ra, &t);
  }
}
static void x_zero_ext32(PmBuf* b, int r) {
  u64 ra = x_rec_begin(b);
  // A 32-bit self-move clears the upper half without a REX prefix.
  x_rex(b, 0, r, 0, r);
  pm_emit_byte(b, 0x89);
  x_modrm(b, 3, r, r);
  x_rec_rr(b, ra, "mov", 4, r, r);
}

// idiv rcx: the dividend is rdx:rax, so the caller must load and sign-extend.
static void x_idiv(PmBuf* b, int r) { x_unary(b, 7, r); }
static void x_div(PmBuf* b, int r) { x_unary(b, 6, r); }

static void x_shift_cl(PmBuf* b, u8 ext, int r) {
  u64 ra = x_rec_begin(b);
  x_rex(b, 1, 0, 0, r);
  pm_emit_byte(b, 0xD3);
  x_modrm(b, 3, ext, r);
  cstr nm = ext == 4 ? "shl" : ext == 5 ? "shr" : ext == 7 ? "sar" : 0;
  if (nm && pm_rec_on) {
    PmRTxt t; pm_rt_init(&t);
    pm_rt_mnem(&t, nm, 'q'); pm_rt_puts(&t, " %cl, ");
    pm_rt_reg(&t, r, 8);
    x_rec_finish(b, ra, &t);
  }
}
static void x_shl_cl(PmBuf* b, int r) { x_shift_cl(b, 4, r); }
static void x_shr_cl(PmBuf* b, int r) { x_shift_cl(b, 5, r); }
static void x_sar_cl(PmBuf* b, int r) { x_shift_cl(b, 7, r); }
static void x_shl_imm(PmBuf* b, int r, u8 n) {
  u64 ra = x_rec_begin(b);
  x_rex(b, 1, 0, 0, r);
  pm_emit_byte(b, 0xC1);
  x_modrm(b, 3, 4, r);
  pm_emit_byte(b, n);
  if (pm_rec_on) {
    PmRTxt t; pm_rt_init(&t);
    pm_rt_puts(&t, "shlq "); pm_rt_imm(&t, n); pm_rt_puts(&t, ", ");
    pm_rt_reg(&t, r, 8); x_rec_finish(b, ra, &t);
  }
}
static void x_sar_imm(PmBuf* b, int r, u8 n) {
  u64 ra = x_rec_begin(b);
  x_rex(b, 1, 0, 0, r);
  pm_emit_byte(b, 0xC1);
  x_modrm(b, 3, 7, r);
  pm_emit_byte(b, n);
  if (pm_rec_on) {
    PmRTxt t; pm_rt_init(&t);
    pm_rt_puts(&t, "sarq "); pm_rt_imm(&t, n); pm_rt_puts(&t, ", ");
    pm_rt_reg(&t, r, 8); x_rec_finish(b, ra, &t);
  }
}
static void x_shr_imm(PmBuf* b, int r, u8 n) {
  u64 ra = x_rec_begin(b);
  x_rex(b, 1, 0, 0, r);
  pm_emit_byte(b, 0xC1);
  x_modrm(b, 3, 5, r);
  pm_emit_byte(b, n);
  if (pm_rec_on) {
    PmRTxt t; pm_rt_init(&t);
    pm_rt_puts(&t, "shrq "); pm_rt_imm(&t, n); pm_rt_puts(&t, ", ");
    pm_rt_reg(&t, r, 8); x_rec_finish(b, ra, &t);
  }
}

// Byte-order reversals.  The 16-bit form is `rol r16, 8`; x86 has no BSWAP
// for words.  The two longer forms are the architectural BSWAP instructions.
static void x_bswap16(PmBuf* b, int r) {
  u64 ra = x_rec_begin(b);
  pm_emit_byte(b, 0x66);
  if (r >= 8) pm_emit_byte(b, 0x41);
  pm_emit_byte(b, 0xC1);
  x_modrm(b, 3, 0, r);
  pm_emit_byte(b, 8);
  if (pm_rec_on) {
    PmRTxt t; pm_rt_init(&t);
    pm_rt_puts(&t, "rolw $8, "); pm_rt_reg(&t, r, 2);
    x_rec_finish(b, ra, &t);
  }
}

static void x_bswap32(PmBuf* b, int r) {
  u64 ra = x_rec_begin(b);
  if (r >= 8) pm_emit_byte(b, 0x41);
  pm_emit_byte(b, 0x0F);
  pm_emit_byte(b, (u8)(0xC8 + (r & 7)));
  if (pm_rec_on) {
    PmRTxt t; pm_rt_init(&t);
    pm_rt_puts(&t, "bswapl "); pm_rt_reg(&t, r, 4);
    x_rec_finish(b, ra, &t);
  }
}

static void x_bswap64(PmBuf* b, int r) {
  u64 ra = x_rec_begin(b);
  x_rex(b, 1, 0, 0, r);
  pm_emit_byte(b, 0x0F);
  pm_emit_byte(b, (u8)(0xC8 + (r & 7)));
  if (pm_rec_on) {
    PmRTxt t; pm_rt_init(&t);
    pm_rt_puts(&t, "bswapq "); pm_rt_reg(&t, r, 8);
    x_rec_finish(b, ra, &t);
  }
}

// `bsr dst, src` / `bsf dst, src`: the index of the most (least) significant set
// bit of the source.  Both are *undefined* for a zero source, so every caller
// tests the source first - which is exactly what the `*g` bit-query builtins do
// (their zero case is the fallback, or 0).
static void x_bsr(PmBuf* b, int dst, int src) {
  u64 ra = x_rec_begin(b);
  x_rex(b, 1, dst, 0, src);
  pm_emit_byte(b, 0x0F); pm_emit_byte(b, 0xBD);
  x_modrm(b, 3, dst, src);
  x_rec_rr_op(b, ra, "bsrq", 8, src, dst);
}
static void x_bsf(PmBuf* b, int dst, int src) {
  u64 ra = x_rec_begin(b);
  x_rex(b, 1, dst, 0, src);
  pm_emit_byte(b, 0x0F); pm_emit_byte(b, 0xBC);
  x_modrm(b, 3, dst, src);
  x_rec_rr_op(b, ra, "bsfq", 8, src, dst);
}

static void x_inc(PmBuf* b, int r) {
  u64 ra = x_rec_begin(b);
  x_rex(b, 1, 0, 0, r);
  pm_emit_byte(b, 0xFF);
  x_modrm(b, 3, 0, r);
  x_rec_r(b, ra, "incq", 8, r);
}
static void x_dec(PmBuf* b, int r) {
  u64 ra = x_rec_begin(b);
  x_rex(b, 1, 0, 0, r);
  pm_emit_byte(b, 0xFF);
  x_modrm(b, 3, 1, r);
  x_rec_r(b, ra, "decq", 8, r);
}
static void x_inc_mem_sz(PmBuf* b, int base, i32 disp, u32 size, int dec) {
  u64 ra = x_rec_begin(b);
  if (size == 2) pm_emit_byte(b, 0x66);
  x_rex(b, size == 8, 0, 0, base);
  pm_emit_byte(b, (u8)(size == 1 ? 0xFE : 0xFF));
  x_mem(b, dec ? 1 : 0, base, disp);
  if (pm_rec_on) {
    PmRTxt t; pm_rt_init(&t);
    pm_rt_mnem(&t, dec ? "dec" : "inc", pm_rt_suffix(size));
    pm_rt_ch(&t, ' '); pm_rt_mem(&t, base, disp);
    x_rec_finish(b, ra, &t);
  }
}

static void x_push(PmBuf* b, int r) {
  u64 ra = x_rec_begin(b);
  if (r >= 8) pm_emit_byte(b, 0x41);
  pm_emit_byte(b, (u8)(0x50 + (r & 7)));
  x_rec_r(b, ra, "pushq", 8, r);
}
static void x_pop(PmBuf* b, int r) {
  u64 ra = x_rec_begin(b);
  if (r >= 8) pm_emit_byte(b, 0x41);
  pm_emit_byte(b, (u8)(0x58 + (r & 7)));
  x_rec_r(b, ra, "popq", 8, r);
}

static void x_setcc(PmBuf* b, u32 cc, int r) {
  u64 ra = x_rec_begin(b);
  if (r >= 4) x_rex(b, 0, 0, 0, r);
  pm_emit_byte(b, 0x0F);
  pm_emit_byte(b, (u8)(0x90 + (cc & 15)));
  x_modrm(b, 3, 0, r);
  if (pm_rec_on) {
    PmRTxt t; pm_rt_init(&t);
    pm_rt_puts(&t, "set"); pm_rt_puts(&t, pm_rt_cc_name(cc));
    pm_rt_ch(&t, ' '); pm_rt_reg(&t, r, 1);
    x_rec_finish(b, ra, &t);
  }
  // `setcc` writes one byte.  The value this compiler computes with it is a
  // bool, and callers test the whole register, so the rest is cleared - a
  // negative operand otherwise leaves its high bits behind (-5 > 0 read as
  // 0xFFFFFFFFFFFFFF00, which is nonzero).
  if (r < 4) x_movzx8(b, r, r);
}

// --- branches --------------------------------------------------------------
//
// Every branch is a 4-byte displacement: a displacement the encoder cannot
// work out yet is recorded as a fixup and patched when the function ends, which
// is the only post-hoc work the backend does.

struct PmJmp {
  u64 at;      // the offset of the 4-byte displacement
  u32 label;
};

struct PmFnLocal;

struct PmFnState {
  u64        start;        // .text offset of the entry point
  // The label tables grow on demand.  They used to be fixed 256-entry arrays,
  // and a function that ran out silently got label 0 - the entry point - for
  // every later branch, which is a wrong answer rather than a diagnostic.  A
  // large translation unit has large functions (this compiler's own class-body
  // parser passes 256), so the tables live in the arena and double.
  PmArena*   arena;
  u64*       label_at;
  u8*        label_def;
  u32        label_cap;
  u32        nlabels;
  PmJmp*     jumps;
  u32        njumps;
  u32        jcap;
  u32        local_size;   // bytes of locals, grown as declarations are parsed
  u32        temp_max;     // deepest expression temporary
  u32        out_args;     // most stack arguments any one call needed
  u64        frame_at;     // the immediate of `sub rsp, imm32`
  u64        probe_at;     // the 5-byte page-probe slot after the frame
  u64        r15_at;       // the displacement of `lea r15, [rbp + disp]`
  u8         saved_rbx;    // prologue saved RBX and the body keeps `this` in it
  u32        ret_bytes;    // set in the prologue, used by return
  // Exception handling: one handler frame per function, and the number of live
  // destructor cleanups at the current point (read by a landing pad).
  u32        eh_slot;      // frame offset of this function's handler frame
  u32        eh_n_off;     // frame offset of the live-cleanup counter
  u32        eh_pad_sym;   // symbol of this function's cleanup landing pad
  u32        max_cleanups; // how many cleanups this function ever had live
  // EH prologue/epilogue calls are guarded by patchable five-byte jumps.
  // Functions with no cleanup and no noexcept boundary turn those into skips.
  u64        eh_entry_guard;
  u64        eh_entry_end;
  u64*       eh_pop_guard;
  u64*       eh_pop_end;
  u32        neh_pop_guards;
  u32        eh_pop_cap;
  // Scalar locals the bounded x64 pass may keep in registers.  The optimizer
  // owns the layout after emission; the emitter only records what each slot is.
  PmFnLocal* opt_locals;
  u32        opt_local_cap;
  u32        nopt_locals;
  u32        opt_frame_bytes;
  u8         opt_frameless;
  // Mnemonic recorder handles.  All are zero when recording is disabled.
  u64        rec_id;
  u32        rec_frame;
  u32        rec_probe;
  u32        rec_r15;
  u32        rec_eh_entry;
  u32*       eh_pop_rec;
  u32*       eh_pop_label;
};

// The frame is two regions that never move: a bank of temporaries at the top,
// addressed from rbp by index alone, and the locals below it.  A temporary's
// address therefore does not depend on how many locals the function later turns
// out to need, so reserving storage mid-expression (a returned large record's
// buffer, say) cannot silently invalidate a live temporary.
//
// The bank used to be the *maximum* one (PM_TEMP_AREA bytes) in every function,
// which made every frame at least 8 KB: a forwarding template of a few locals
// then nested about 96 deep in the default 1 MB stack where cpc's build of the
// same source nests thousands (probes `build/rd.cpp` and the X7 spelling).
// PM_TEMP_MAX is now only the nesting diagnostic; the *reserved* bank is the
// function's own high-water mark, and the locals are addressed from R15, which
// the prologue sets to the top of that bank (rbp - 8*temp_max).  Locals keep
// the displacements they always had and only their base register changes, so
// the reserved bank shrinks without moving a single temporary.
enum { PM_TEMP_MAX = 1024 };

// The register holding the locals' base: rbp minus this function's temp bank.
enum { X_LOC = X_15 };

// Make room for `need` labels, doubling the tables.  The jump list stores label
// *ids*, so moving the tables is safe.
static int x_label_room(PmFnState* f, u32 need) {
  if (f->label_cap >= need) return 1;
  u32 cap = f->label_cap ? f->label_cap : 256;
  while (cap < need) cap *= 2;
  PmArena* a = f->arena;
  u64* lat = (u64*)pm_alloc(a, (u64)cap * sizeof(u64), 8);
  u8*  ldf = (u8*)pm_alloc0(a, cap, 8);
  if (!lat || !ldf) return 0;
  for (u32 i = 0; i < f->nlabels && i < f->label_cap; i++) {
    lat[i] = f->label_at[i];
    ldf[i] = f->label_def[i];
  }
  f->label_at = lat;
  f->label_def = ldf;
  f->label_cap = cap;
  return 1;
}

static void x_fn_init(PmFnState* f, u64 start, PmArena* a) {
  f->arena = a;
  f->label_at = 0;
  f->label_def = 0;
  f->label_cap = 0;
  f->nlabels = 0;
  // Label 0 is the entry point, defined here.
  if (x_label_room(f, 1)) {
    f->label_def[0] = 1;
    f->label_at[0] = start;
  }
  f->nlabels = 1;
  f->start = start;
  f->jumps = 0;
  f->njumps = 0;
  f->jcap = 0;
  f->local_size = 0;
  f->temp_max = 0;
  f->out_args = 0;
  f->frame_at = 0;
  f->probe_at = 0;
  f->r15_at = 0;
  f->saved_rbx = 0;
  f->ret_bytes = 0;
  f->eh_slot = 0;
  f->eh_n_off = 0;
  f->eh_pad_sym = 0;
  f->max_cleanups = 0;
  f->eh_entry_guard = 0;
  f->eh_entry_end = 0;
  f->eh_pop_guard = 0;
  f->eh_pop_end = 0;
  f->neh_pop_guards = 0;
  f->eh_pop_cap = 0;
  f->opt_locals = 0;
  f->opt_local_cap = 0;
  f->nopt_locals = 0;
  f->opt_frame_bytes = 0;
  f->opt_frameless = 0;
  f->rec_id = pm_rec_on ? ++pm_rec_active->next_fn : 0;
  f->rec_frame = 0xFFFFFFFFu;
  f->rec_probe = 0xFFFFFFFFu;
  f->rec_r15 = 0xFFFFFFFFu;
  f->rec_eh_entry = 0xFFFFFFFFu;
  f->eh_pop_rec = 0;
  f->eh_pop_label = 0;
  if (pm_rec_on && pm_rec_active->obj)
    pm_rec_label(pm_rec_active->obj, start, ".LPM", f->rec_id, 0);
}

static u32 x_label(PmFnState* f) {
  if (!x_label_room(f, f->nlabels + 1)) return 0;
  u32 id = f->nlabels++;
  f->label_def[id] = 0;
  f->label_at[id] = 0;
  return id;
}

static void x_bind(PmObj* o, PmFnState* f, u32 id) {
  if (id < f->label_cap) {
    f->label_at[id] = o->sec[PM_SEC_TEXT].n;
    f->label_def[id] = 1;
  }
  if (pm_rec_on && f->rec_id) pm_rec_label(o, o->sec[PM_SEC_TEXT].n,
                                           ".LPM", f->rec_id, id);
}

// A patchable five-byte jump around EH prologue/epilogue work.  If the
// completed function has neither a destructor cleanup nor a noexcept boundary,
// the marker becomes a direct jump and the EH instructions are never executed.
static void x_eh_emit_jump(PmBuf* b) {
  pm_emit_byte(b, 0xE9);
  pm_emit_u32(b, 0);
}

static void x_eh_entry_begin(PmFnState* f, PmBuf* b) {
  f->eh_entry_guard = b->n;
  u64 at = b->n;
  x_eh_emit_jump(b);
  if (pm_rec_on && pm_rec_active->obj) {
    PmRTxt t; pm_rt_init(&t);
    pm_rt_puts(&t, "jmp .LPM"); pm_rt_u64(&t, f->rec_id);
    pm_rt_ch(&t, '_'); pm_rt_u64(&t, PM_REC_SYN_EH_ENTRY);
    f->rec_eh_entry = pm_rec_add(pm_rec_active->obj, at, b->n - at,
                                 PM_REC_INSN, t.s, t.n);
  }
}

static void x_eh_entry_end(PmFnState* f, PmBuf* b) {
  f->eh_entry_end = b->n;
  if (pm_rec_on && pm_rec_active->obj)
    pm_rec_abs_label(pm_rec_active->obj, b->n, ".LPM", f->rec_id,
                     PM_REC_SYN_EH_ENTRY);
}

static void x_eh_pop_begin(PmFnState* f, PmBuf* b) {
  if (f->neh_pop_guards >= f->eh_pop_cap) {
    u32 cap = f->eh_pop_cap ? f->eh_pop_cap * 2 : 8;
    u64* gs = (u64*)pm_alloc(f->arena, (u64)cap * sizeof(u64), 8);
    u64* es = (u64*)pm_alloc(f->arena, (u64)cap * sizeof(u64), 8);
    u32* rs = (u32*)pm_alloc0(f->arena, (u64)cap * sizeof(u32), 4);
    u32* ls = (u32*)pm_alloc0(f->arena, (u64)cap * sizeof(u32), 4);
    if (!gs || !es || !rs || !ls) return;
    for (u32 i = 0; i < f->neh_pop_guards; i++) {
      gs[i] = f->eh_pop_guard[i];
      es[i] = f->eh_pop_end[i];
      rs[i] = f->eh_pop_rec ? f->eh_pop_rec[i] : 0xFFFFFFFFu;
      ls[i] = f->eh_pop_label ? f->eh_pop_label[i] : 0;
    }
    f->eh_pop_guard = gs;
    f->eh_pop_end = es;
    f->eh_pop_rec = rs;
    f->eh_pop_label = ls;
    f->eh_pop_cap = cap;
  }
  u32 qi = f->neh_pop_guards;
  f->eh_pop_guard[qi] = b->n;
  f->eh_pop_label[qi] = PM_REC_SYN_EH_POP + qi;
  u64 at = b->n;
  x_eh_emit_jump(b);
  if (pm_rec_on && pm_rec_active->obj) {
    PmRTxt t; pm_rt_init(&t);
    pm_rt_puts(&t, "jmp .LPM"); pm_rt_u64(&t, f->rec_id);
    pm_rt_ch(&t, '_'); pm_rt_u64(&t, f->eh_pop_label[qi]);
    f->eh_pop_rec[qi] = pm_rec_add(pm_rec_active->obj, at, b->n - at,
                                   PM_REC_INSN, t.s, t.n);
  }
  f->neh_pop_guards++;
}

static void x_eh_pop_end(PmFnState* f, PmBuf* b) {
  if (f->neh_pop_guards && f->eh_pop_end) {
    u32 qi = f->neh_pop_guards - 1;
    f->eh_pop_end[qi] = b->n;
    if (pm_rec_on && pm_rec_active->obj)
      pm_rec_abs_label(pm_rec_active->obj, b->n, ".LPM", f->rec_id,
                       f->eh_pop_label[qi]);
  }
}

static void x_eh_nop(PmBuf* b, u64 at) {
  static const u8 nop[5] = { 0x0F, 0x1F, 0x44, 0x00, 0x00 };
  for (u32 i = 0; i < 5; i++) b->p[at + i] = nop[i];
}

static void x_eh_patch_jump(PmBuf* b, u64 at, u64 target) {
  b->p[at] = 0xE9;
  pm_patch_u32(b, at + 1, (u32)(i32)((i64)target - (i64)(at + 5)));
}

static void x_finish_eh_guards(PmBuf* b, PmFnState* f, int keep) {
  if (!f->eh_entry_guard) return;
  if (keep) {
    x_eh_nop(b, f->eh_entry_guard);
    for (u32 i = 0; i < f->neh_pop_guards; i++)
      x_eh_nop(b, f->eh_pop_guard[i]);
    if (pm_rec_on && pm_rec_active->obj) {
      pm_rec_set_text(pm_rec_active->obj, f->rec_eh_entry,
                      "nopl 0(%rax,%rax,1)", 19);
      for (u32 i = 0; i < f->neh_pop_guards; i++)
        pm_rec_set_text(pm_rec_active->obj, f->eh_pop_rec[i],
                        "nopl 0(%rax,%rax,1)", 19);
    }
  } else {
    x_eh_patch_jump(b, f->eh_entry_guard, f->eh_entry_end);
    for (u32 i = 0; i < f->neh_pop_guards; i++)
      x_eh_patch_jump(b, f->eh_pop_guard[i], f->eh_pop_end[i]);
  }
}

static void x_jump_add(PmFnState* f, PmArena* a, u64 at, u32 label) {
  if (f->njumps >= f->jcap) {
    u32 cap = f->jcap ? f->jcap * 2 : 64;
    PmJmp* j = (PmJmp*)pm_alloc(a, cap * sizeof(PmJmp), 8);
    if (!j) return;
    for (u32 i = 0; i < f->njumps; i++) j[i] = f->jumps[i];
    f->jumps = j;
    f->jcap = cap;
  }
  f->jumps[f->njumps].at = at;
  f->jumps[f->njumps].label = label;
  f->njumps++;
}

static void x_jmp_label(PmObj* o, PmFnState* f, u32 label) {
  PmBuf* b = &o->sec[PM_SEC_TEXT];
  u64 at = b->n;
  pm_emit_byte(b, 0xE9);
  x_jump_add(f, o->arena, b->n, label);
  pm_emit_u32(b, 0);
  if (pm_rec_on && f->rec_id) {
    PmRTxt t; pm_rt_init(&t);
    pm_rt_puts(&t, "jmp "); pm_rec_label_name(&t, ".LPM", f->rec_id, label);
    x_rec_finish(b, at, &t);
  }
}

static void x_jcc_label(PmObj* o, PmFnState* f, u32 cc, u32 label) {
  PmBuf* b = &o->sec[PM_SEC_TEXT];
  u64 at = b->n;
  pm_emit_byte(b, 0x0F);
  pm_emit_byte(b, (u8)(0x80 + (cc & 15)));
  x_jump_add(f, o->arena, b->n, label);
  pm_emit_u32(b, 0);
  if (pm_rec_on && f->rec_id) {
    PmRTxt t; pm_rt_init(&t);
    pm_rt_puts(&t, "j"); pm_rt_puts(&t, pm_rt_cc_name(cc));
    pm_rt_ch(&t, ' '); pm_rec_label_name(&t, ".LPM", f->rec_id, label);
    x_rec_finish(b, at, &t);
  }
}

// The binary-operation parking file (pm_parse.h, item 2): the left operand of
// the operation being combined lives in R10 (and one level in, R11), which a
// call would destroy.  Every direct and indirect call passes through the two
// functions below, so the parking survives a call by spilling each live park to
// its own frame slot and reading it back - a call site never has to remember.
// Nothing is parked at statement level, so the spill emits nothing there.
static void x_movsd_rm(PmBuf* b, int dst, int base, i32 disp);
static void x_movsd_mr(PmBuf* b, int base, i32 disp, int src);
typedef struct PmParkState {
  int n;
  u32 slot[2];
  u8  xmm[2];
} PmParkState;

// --- optional mnemonic recording -------------------------------------------
//
// The encoder calls these only when `pm_rec_active` is non-null.  Operands are
// formatted from the same values handed to the byte emitter, so -S never has to
// decode the result afterward.

static void x_rec_finish_on(PmBuf* b, u64 at, PmRTxt* t) {
  if (pm_rec_on && pm_rec_active->obj)
    pm_rec_ins(pm_rec_active->obj, at, b->n, t);
}

static void x_rec_text_on(PmBuf* b, u64 at, cstr text) {
  if (pm_rec_on && pm_rec_active->obj)
    pm_rec_ins_text(pm_rec_active->obj, at, b->n, text);
}

static void x_rec_rr_on(PmBuf* b, u64 at, cstr base, int width,
                        int src, int dst) {
  if (!pm_rec_on) return;
  PmRTxt t; pm_rt_init(&t);
  pm_rt_mnem(&t, base, pm_rt_suffix((u32)width));
  pm_rt_ch(&t, ' '); pm_rt_reg(&t, src, width);
  pm_rt_puts(&t, ", "); pm_rt_reg(&t, dst, width);
  x_rec_finish(b, at, &t);
}

static void x_rec_rr_op_on(PmBuf* b, u64 at, cstr mnem, int width,
                           int src, int dst) {
  if (!pm_rec_on) return;
  PmRTxt t; pm_rt_init(&t);
  pm_rt_puts(&t, mnem);
  pm_rt_ch(&t, ' '); pm_rt_reg(&t, src, width);
  pm_rt_puts(&t, ", "); pm_rt_reg(&t, dst, width);
  x_rec_finish(b, at, &t);
}

static void x_rec_r_on(PmBuf* b, u64 at, cstr mnem, int width, int reg) {
  if (!pm_rec_on) return;
  PmRTxt t; pm_rt_init(&t);
  pm_rt_puts(&t, mnem);
  pm_rt_ch(&t, ' '); pm_rt_reg(&t, reg, width);
  x_rec_finish(b, at, &t);
}

static void x_rec_ri_on(PmBuf* b, u64 at, cstr base, int width,
                        i64 imm, int dst) {
  if (!pm_rec_on) return;
  PmRTxt t; pm_rt_init(&t);
  pm_rt_mnem(&t, base, pm_rt_suffix((u32)width));
  pm_rt_ch(&t, ' '); pm_rt_imm(&t, imm);
  pm_rt_puts(&t, ", "); pm_rt_reg(&t, dst, width);
  x_rec_finish(b, at, &t);
}

static void x_rec_rm_on(PmBuf* b, u64 at, cstr base, int width,
                        int dst, int mem_base, i32 disp) {
  if (!pm_rec_on) return;
  PmRTxt t; pm_rt_init(&t);
  pm_rt_mnem(&t, base, pm_rt_suffix((u32)width));
  pm_rt_ch(&t, ' '); pm_rt_mem(&t, mem_base, disp);
  pm_rt_puts(&t, ", "); pm_rt_reg(&t, dst, width);
  x_rec_finish(b, at, &t);
}

static void x_rec_mr_on(PmBuf* b, u64 at, cstr base, int width,
                        int mem_base, i32 disp, int src) {
  if (!pm_rec_on) return;
  PmRTxt t; pm_rt_init(&t);
  pm_rt_mnem(&t, base, pm_rt_suffix((u32)width));
  pm_rt_ch(&t, ' '); pm_rt_reg(&t, src, width);
  pm_rt_puts(&t, ", "); pm_rt_mem(&t, mem_base, disp);
  x_rec_finish(b, at, &t);
}

static void x_rec_mi_on(PmBuf* b, u64 at, cstr base, int width,
                        int mem_base, i32 disp, i64 imm) {
  if (!pm_rec_on) return;
  PmRTxt t; pm_rt_init(&t);
  pm_rt_mnem(&t, base, pm_rt_suffix((u32)width));
  pm_rt_ch(&t, ' '); pm_rt_imm(&t, imm);
  pm_rt_puts(&t, ", "); pm_rt_mem(&t, mem_base, disp);
  x_rec_finish(b, at, &t);
}

static void x_rec_xr_on(PmBuf* b, u64 at, cstr mnem,
                        int gpr_width, int gpr, int xmm) {
  if (!pm_rec_on) return;
  PmRTxt t; pm_rt_init(&t);
  pm_rt_puts(&t, mnem);
  pm_rt_ch(&t, ' '); pm_rt_reg(&t, gpr, gpr_width);
  pm_rt_puts(&t, ", "); pm_rt_xmm(&t, xmm);
  x_rec_finish(b, at, &t);
}

static void x_rec_rx_on(PmBuf* b, u64 at, cstr mnem,
                        int gpr_width, int gpr, int xmm) {
  if (!pm_rec_on) return;
  PmRTxt t; pm_rt_init(&t);
  pm_rt_puts(&t, mnem);
  pm_rt_ch(&t, ' '); pm_rt_xmm(&t, xmm);
  pm_rt_puts(&t, ", "); pm_rt_reg(&t, gpr, gpr_width);
  x_rec_finish(b, at, &t);
}
static PmParkState x_park;

static void x_park_spill(PmBuf* b) {
  for (int i = 0; i < x_park.n && i < 2; i++) {
    i32 disp = (i32)(-8 * ((i32)x_park.slot[i] + 1));
    if (x_park.xmm[i]) x_movsd_mr(b, X_BP, disp, i ? 5 : 4);
    else x_mov_mr(b, X_BP, disp, i ? X_11 : X_10);
  }
}

static void x_park_reload(PmBuf* b) {
  for (int i = 0; i < x_park.n && i < 2; i++) {
    i32 disp = (i32)(-8 * ((i32)x_park.slot[i] + 1));
    if (x_park.xmm[i]) x_movsd_rm(b, i ? 5 : 4, X_BP, disp);
    else x_mov_rm(b, i ? X_11 : X_10, X_BP, disp);
  }
}

static void x_call_reg(PmBuf* b, int r) {
  x_park_spill(b);
  u64 ra = x_rec_begin(b);
  x_rex(b, 0, 0, 0, r);
  pm_emit_byte(b, 0xFF);
  x_modrm(b, 3, 2, r);
  if (pm_rec_on) {
    PmRTxt t; pm_rt_init(&t);
    pm_rt_puts(&t, "call *"); pm_rt_reg(&t, r, 8);
    x_rec_finish(b, ra, &t);
  }
  x_park_reload(b);
}

static void x_jmp_reg(PmBuf* b, int r) {
  u64 ra = x_rec_begin(b);
  x_rex(b, 0, 0, 0, r);
  pm_emit_byte(b, 0xFF);
  x_modrm(b, 3, 4, r);
  if (pm_rec_on) {
    PmRTxt t; pm_rt_init(&t);
    pm_rt_puts(&t, "jmp *"); pm_rt_reg(&t, r, 8);
    x_rec_finish(b, ra, &t);
  }
}

static void x_ret(PmBuf* b) {
  u64 ra = x_rec_begin(b);
  pm_emit_byte(b, 0xC3);
  x_rec_text(b, ra, "ret");
}

static int pm_opt_try_inline(PmObj* o, u32 sym);

// A call to a symbol: the displacement is a relocation, so a function defined
// later - or imported from a library - needs no lookahead at all.
static void x_call_sym(PmObj* o, u32 sym) {
  PmBuf* b = &o->sec[PM_SEC_TEXT];
  x_park_spill(b);
  if (pm_opt_try_inline(o, sym)) {
    x_park_reload(b);
    return;
  }
  u64 ra = x_rec_begin(b);
  pm_emit_byte(b, 0xE8);
  pm_obj_reloc_add(o, b->n, PM_REL_REL32, PM_SEC_TEXT, sym, -4);
  pm_emit_u32(b, 0);
  if (pm_rec_on) {
    PmRTxt t; pm_rt_init(&t);
    pm_rt_puts(&t, "call ");
    pm_rt_symbol(&t, sym < o->nsyms && o->syms[sym]
                    ? o->syms[sym]->name : "");
    x_rec_finish(b, ra, &t);
  }
  x_park_reload(b);
}

static void x_lea_sym(PmObj* o, int reg, u32 sym, i64 addend) {
  PmBuf* b = &o->sec[PM_SEC_TEXT];
  u64 ra = x_rec_begin(b);
  x_rex(b, 1, reg, 0, 0);
  pm_emit_byte(b, 0x8D);
  x_mem_rip(b, reg, 0);
  // The displacement is the four bytes just written, and a RIP-relative
  // reference is measured from the end of the instruction.
  pm_obj_reloc_add(o, b->n - 4, PM_REL_REL32, PM_SEC_TEXT, sym, addend - 4);
  if (pm_rec_on) {
    PmRTxt t; pm_rt_init(&t);
    pm_rt_puts(&t, "leaq ");
    pm_rt_symdisp(&t, sym < o->nsyms && o->syms[sym] ? o->syms[sym]->name : "",
                  addend);
    pm_rt_puts(&t, "(%rip), "); pm_rt_reg(&t, reg, 8);
    x_rec_finish(b, ra, &t);
  }
}

// `mov dst, [rip + sym]`: a load of a global through the same RIP-relative
// relocation the rest of the backend uses.
static void x_mov_rm_sym(PmObj* o, int dst, u32 sym, i64 addend) {
  PmBuf* b = &o->sec[PM_SEC_TEXT];
  u64 ra = x_rec_begin(b);
  x_rex(b, 1, dst, 0, 0);
  pm_emit_byte(b, 0x8B);
  x_mem_rip(b, dst, 0);
  pm_obj_reloc_add(o, b->n - 4, PM_REL_REL32, PM_SEC_TEXT, sym, addend - 4);
  if (pm_rec_on) {
    PmRTxt t; pm_rt_init(&t);
    pm_rt_puts(&t, "movq ");
    pm_rt_symdisp(&t, sym < o->nsyms && o->syms[sym] ? o->syms[sym]->name : "",
                  addend);
    pm_rt_puts(&t, "(%rip), "); pm_rt_reg(&t, dst, 8);
    x_rec_finish(b, ra, &t);
  }
}

// `mov dst32, [rip + sym]`: a zero-extending 32-bit global load.  Win64 leaves
// the upper half of a 32-bit return register unspecified, so a TLS index from
// TlsAlloc must be read as DWORD rather than used as an accidental qword.
static void x_mov_rm_sym32(PmObj* o, int dst, u32 sym, i64 addend) {
  PmBuf* b = &o->sec[PM_SEC_TEXT];
  u64 ra = x_rec_begin(b);
  x_rex(b, 0, dst, 0, 0);
  pm_emit_byte(b, 0x8B);
  x_mem_rip(b, dst, 0);
  pm_obj_reloc_add(o, b->n - 4, PM_REL_REL32, PM_SEC_TEXT, sym, addend - 4);
  if (pm_rec_on) {
    PmRTxt t; pm_rt_init(&t);
    pm_rt_puts(&t, "movl ");
    pm_rt_symdisp(&t, sym < o->nsyms && o->syms[sym] ? o->syms[sym]->name : "",
                  addend);
    pm_rt_puts(&t, "(%rip), "); pm_rt_reg(&t, dst, 4);
    x_rec_finish(b, ra, &t);
  }
}

// `mov [rip + sym], src`.
static void x_mov_mr_sym(PmObj* o, u32 sym, i64 addend, int src) {
  PmBuf* b = &o->sec[PM_SEC_TEXT];
  u64 ra = x_rec_begin(b);
  x_rex(b, 1, src, 0, 0);
  pm_emit_byte(b, 0x89);
  x_mem_rip(b, src, 0);
  pm_obj_reloc_add(o, b->n - 4, PM_REL_REL32, PM_SEC_TEXT, sym, addend - 4);
  if (pm_rec_on) {
    PmRTxt t; pm_rt_init(&t);
    pm_rt_puts(&t, "movq "); pm_rt_reg(&t, src, 8); pm_rt_puts(&t, ", ");
    pm_rt_symdisp(&t, sym < o->nsyms && o->syms[sym] ? o->syms[sym]->name : "",
                  addend);
    pm_rt_puts(&t, "(%rip)");
    x_rec_finish(b, ra, &t);
  }
}

// --- floating point --------------------------------------------------------
//
// Scalar SSE only: the non-goal in readme.md says cprime optimizes compile time,
// not output, so one lane is all this backend ever needs.

static int x_rec_hold;

static cstr x_sse_rr_name(u8 p1, u8 p2, u8 op) {
  if (p2 != 0x0F) return 0;
  if (p1 == 0xF2) {
    if (op == 0x10) return "movsd";
    if (op == 0x58) return "addsd";
    if (op == 0x5C) return "subsd";
    if (op == 0x59) return "mulsd";
    if (op == 0x5E) return "divsd";
    if (op == 0x5A) return "cvtsd2ss";
    if (op == 0x2F) return "comisd";
    if (op == 0x2E) return "ucomisd";
  } else if (p1 == 0xF3) {
    if (op == 0x10) return "movss";
    if (op == 0x58) return "addss";
    if (op == 0x5C) return "subss";
    if (op == 0x59) return "mulss";
    if (op == 0x5E) return "divss";
    if (op == 0x5A) return "cvtss2sd";
    if (op == 0x2E) return "ucomiss";
  } else if (p1 == 0x66) {
    if (op == 0x58) return "addpd";
    if (op == 0x5C) return "subpd";
    if (op == 0x59) return "mulpd";
    if (op == 0x5E) return "divpd";
    if (op == 0x2F) return "comisd";
    if (op == 0x2E) return "ucomisd";
    if (op == 0xEF) return "pxor";
    if (op == 0xFE) return "paddd";
    if (op == 0xFA) return "psubd";
    if (op == 0xFD) return "paddw";
    if (op == 0xF9) return "psubw";
    if (op == 0xF5) return "pmaddwd";
    if (op == 0xE5) return "pmulhw";
    if (op == 0x6B) return "packssdw";
    if (op == 0x67) return "packuswb";
    if (op == 0x60) return "punpcklbw";
    if (op == 0x68) return "punpckhbw";
    if (op == 0x61) return "punpcklwd";
    if (op == 0x69) return "punpckhwd";
    if (op == 0x6C) return "punpcklqdq";
  } else if (p1 == 0) {
    if (op == 0x58) return "addps";
    if (op == 0x5C) return "subps";
    if (op == 0x59) return "mulps";
    if (op == 0x5E) return "divps";
    if (op == 0x2F) return "comiss";
    if (op == 0x2E) return "ucomiss";
  }
  return 0;
}

static void x_sse_rr(PmBuf* b, u8 p1, u8 p2, u8 op, int dst, int src) {
  u64 ra = x_rec_begin(b);
  if (p1) pm_emit_byte(b, p1);
  if (p2) pm_emit_byte(b, p2);
  pm_emit_byte(b, op);
  x_modrm(b, 3, dst, src);
  if (pm_rec_on && !x_rec_hold) {
    cstr nm = x_sse_rr_name(p1, p2, op);
    if (nm) {
      PmRTxt t; pm_rt_init(&t);
      pm_rt_puts(&t, nm); pm_rt_ch(&t, ' ');
      pm_rt_xmm(&t, src); pm_rt_puts(&t, ", "); pm_rt_xmm(&t, dst);
      x_rec_finish(b, ra, &t);
    }
  }
}

static void x_movsd_rr(PmBuf* b, int dst, int src) { x_sse_rr(b, 0xF2, 0x0F, 0x10, dst, src); }
static void x_movsd_rm(PmBuf* b, int dst, int base, i32 disp) {
  u64 ra = x_rec_begin(b);
  pm_emit_byte(b, 0xF2);
  x_rex(b, 0, dst, 0, base);
  pm_emit_byte(b, 0x0F);
  pm_emit_byte(b, 0x10);
  x_mem(b, dst, base, disp);
  if (pm_rec_on) {
    PmRTxt t; pm_rt_init(&t);
    pm_rt_puts(&t, "movsd "); pm_rt_mem(&t, base, disp);
    pm_rt_puts(&t, ", "); pm_rt_xmm(&t, dst);
    x_rec_finish(b, ra, &t);
  }
}
static void x_movsd_mr(PmBuf* b, int base, i32 disp, int src) {
  u64 ra = x_rec_begin(b);
  pm_emit_byte(b, 0xF2);
  x_rex(b, 0, src, 0, base);
  pm_emit_byte(b, 0x0F);
  pm_emit_byte(b, 0x11);
  x_mem(b, src, base, disp);
  if (pm_rec_on) {
    PmRTxt t; pm_rt_init(&t);
    pm_rt_puts(&t, "movsd "); pm_rt_xmm(&t, src);
    pm_rt_puts(&t, ", "); pm_rt_mem(&t, base, disp);
    x_rec_finish(b, ra, &t);
  }
}
static void x_movss_rm(PmBuf* b, int dst, int base, i32 disp) {
  u64 ra = x_rec_begin(b);
  pm_emit_byte(b, 0xF3);
  x_rex(b, 0, dst, 0, base);
  pm_emit_byte(b, 0x0F);
  pm_emit_byte(b, 0x10);
  x_mem(b, dst, base, disp);
  if (pm_rec_on) {
    PmRTxt t; pm_rt_init(&t);
    pm_rt_puts(&t, "movss "); pm_rt_mem(&t, base, disp);
    pm_rt_puts(&t, ", "); pm_rt_xmm(&t, dst);
    x_rec_finish(b, ra, &t);
  }
}
static void x_movss_mr(PmBuf* b, int base, i32 disp, int src) {
  u64 ra = x_rec_begin(b);
  pm_emit_byte(b, 0xF3);
  x_rex(b, 0, src, 0, base);
  pm_emit_byte(b, 0x0F);
  pm_emit_byte(b, 0x11);
  x_mem(b, src, base, disp);
  if (pm_rec_on) {
    PmRTxt t; pm_rt_init(&t);
    pm_rt_puts(&t, "movss "); pm_rt_xmm(&t, src);
    pm_rt_puts(&t, ", "); pm_rt_mem(&t, base, disp);
    x_rec_finish(b, ra, &t);
  }
}
static void x_addsd(PmBuf* b, int d, int s) { x_sse_rr(b, 0xF2, 0x0F, 0x58, d, s); }
static void x_subsd(PmBuf* b, int d, int s) { x_sse_rr(b, 0xF2, 0x0F, 0x5C, d, s); }
static void x_mulsd(PmBuf* b, int d, int s) { x_sse_rr(b, 0xF2, 0x0F, 0x59, d, s); }
static void x_divsd(PmBuf* b, int d, int s) { x_sse_rr(b, 0xF2, 0x0F, 0x5E, d, s); }
static void x_addss(PmBuf* b, int d, int s) { x_sse_rr(b, 0xF3, 0x0F, 0x58, d, s); }
static void x_subss(PmBuf* b, int d, int s) { x_sse_rr(b, 0xF3, 0x0F, 0x5C, d, s); }
static void x_mulss(PmBuf* b, int d, int s) { x_sse_rr(b, 0xF3, 0x0F, 0x59, d, s); }
static void x_divss(PmBuf* b, int d, int s) { x_sse_rr(b, 0xF3, 0x0F, 0x5E, d, s); }
static void x_comisd(PmBuf* b, int d, int s) { x_sse_rr(b, 0x66, 0x0F, 0x2F, d, s); }
static void x_comiss(PmBuf* b, int d, int s) { x_sse_rr(b, 0, 0x0F, 0x2F, d, s); }
static void x_ucomisd(PmBuf* b, int d, int s) { x_sse_rr(b, 0x66, 0x0F, 0x2E, d, s); }
static void x_ucomiss(PmBuf* b, int d, int s) { x_sse_rr(b, 0, 0x0F, 0x2E, d, s); }
static void x_pxor(PmBuf* b, int d, int s) { x_sse_rr(b, 0x66, 0x0F, 0xEF, d, s); }

// Packed SSE2 forms used by the shipped intrinsic header.  The scalar backend
// deliberately had no vector operations before; these are the ones CL's image
// decoder actually executes, emitted directly instead of through scalar loops.
static void x_sse_mem(PmBuf* b, u8 p1, u8 p2, u8 op,
                      int xmm, int base, i32 disp) {
  u64 ra = x_rec_begin(b);
  if (p1) pm_emit_byte(b, p1);
  x_rex(b, 0, xmm, 0, base);
  if (p2) pm_emit_byte(b, p2);
  pm_emit_byte(b, op);
  x_mem(b, xmm, base, disp);
  if (pm_rec_on && p2 == 0x0F) {
    PmRTxt t; pm_rt_init(&t);
    if (op == 0x6F && p1 == 0xF3) {
      pm_rt_puts(&t, "movdqu "); pm_rt_mem(&t, base, disp);
      pm_rt_puts(&t, ", "); pm_rt_xmm(&t, xmm);
    } else if (op == 0x7F && p1 == 0xF3) {
      pm_rt_puts(&t, "movdqu "); pm_rt_xmm(&t, xmm);
      pm_rt_puts(&t, ", "); pm_rt_mem(&t, base, disp);
    } else if (op == 0x7E && p1 == 0xF3) {
      pm_rt_puts(&t, "movq "); pm_rt_mem(&t, base, disp);
      pm_rt_puts(&t, ", "); pm_rt_xmm(&t, xmm);
    } else if (op == 0xD6) {
      pm_rt_puts(&t, "movq "); pm_rt_xmm(&t, xmm);
      pm_rt_puts(&t, ", "); pm_rt_mem(&t, base, disp);
    } else {
      t.n = 0; t.s[0] = 0;
    }
    if (t.n) x_rec_finish(b, ra, &t);
  }
}
static void x_movdqu_rm(PmBuf* b, int x, int base, i32 d) {
  x_sse_mem(b, 0xF3, 0x0F, 0x6F, x, base, d);
}
static void x_movdqu_mr(PmBuf* b, int base, i32 d, int x) {
  x_sse_mem(b, 0xF3, 0x0F, 0x7F, x, base, d);
}
static void x_movq_rm_xmm(PmBuf* b, int x, int base, i32 d) {
  x_sse_mem(b, 0xF3, 0x0F, 0x7E, x, base, d);
}
static void x_movq_mr_xmm(PmBuf* b, int base, i32 d, int x) {
  x_sse_mem(b, 0x66, 0x0F, 0xD6, x, base, d);
}
static void x_paddd(PmBuf* b, int d, int s) { x_sse_rr(b, 0x66, 0x0F, 0xFE, d, s); }
static void x_psubd(PmBuf* b, int d, int s) { x_sse_rr(b, 0x66, 0x0F, 0xFA, d, s); }
static void x_paddw(PmBuf* b, int d, int s) { x_sse_rr(b, 0x66, 0x0F, 0xFD, d, s); }
static void x_psubw(PmBuf* b, int d, int s) { x_sse_rr(b, 0x66, 0x0F, 0xF9, d, s); }
static void x_pmaddwd(PmBuf* b, int d, int s) { x_sse_rr(b, 0x66, 0x0F, 0xF5, d, s); }
static void x_pmulhw(PmBuf* b, int d, int s) { x_sse_rr(b, 0x66, 0x0F, 0xE5, d, s); }
static void x_packssdw(PmBuf* b, int d, int s) { x_sse_rr(b, 0x66, 0x0F, 0x6B, d, s); }
static void x_packuswb(PmBuf* b, int d, int s) { x_sse_rr(b, 0x66, 0x0F, 0x67, d, s); }
static void x_punpcklbw(PmBuf* b, int d, int s) { x_sse_rr(b, 0x66, 0x0F, 0x60, d, s); }
static void x_punpckhbw(PmBuf* b, int d, int s) { x_sse_rr(b, 0x66, 0x0F, 0x68, d, s); }
static void x_punpcklwd(PmBuf* b, int d, int s) { x_sse_rr(b, 0x66, 0x0F, 0x61, d, s); }
static void x_punpckhwd(PmBuf* b, int d, int s) { x_sse_rr(b, 0x66, 0x0F, 0x69, d, s); }
static void x_punpcklqdq(PmBuf* b, int d, int s) { x_sse_rr(b, 0x66, 0x0F, 0x6C, d, s); }
static void x_pshufd(PmBuf* b, int d, int s, u8 imm) {
  u64 ra = x_rec_begin(b);
  int save = x_rec_hold; x_rec_hold = 1;
  x_sse_rr(b, 0x66, 0x0F, 0x70, d, s);
  pm_emit_byte(b, imm);
  x_rec_hold = save;
  if (pm_rec_on) {
    PmRTxt t; pm_rt_init(&t); pm_rt_puts(&t, "pshufd "); pm_rt_imm(&t, imm);
    pm_rt_puts(&t, ", "); pm_rt_xmm(&t, s); pm_rt_puts(&t, ", ");
    pm_rt_xmm(&t, d); x_rec_finish(b, ra, &t);
  }
}
static void x_pshuflw(PmBuf* b, int d, int s, u8 imm) {
  u64 ra = x_rec_begin(b);
  int save = x_rec_hold; x_rec_hold = 1;
  x_sse_rr(b, 0xF2, 0x0F, 0x70, d, s);
  pm_emit_byte(b, imm);
  x_rec_hold = save;
  if (pm_rec_on) {
    PmRTxt t; pm_rt_init(&t); pm_rt_puts(&t, "pshuflw "); pm_rt_imm(&t, imm);
    pm_rt_puts(&t, ", "); pm_rt_xmm(&t, s); pm_rt_puts(&t, ", ");
    pm_rt_xmm(&t, d); x_rec_finish(b, ra, &t);
  }
}
static void x_pinsrw(PmBuf* b, int d, int s, u8 imm) {
  u64 ra = x_rec_begin(b);
  int save = x_rec_hold; x_rec_hold = 1;
  x_sse_rr(b, 0x66, 0x0F, 0xC4, d, s);
  pm_emit_byte(b, imm);
  x_rec_hold = save;
  if (pm_rec_on) {
    PmRTxt t; pm_rt_init(&t); pm_rt_puts(&t, "pinsrw "); pm_rt_imm(&t, imm);
    pm_rt_puts(&t, ", "); pm_rt_reg(&t, s, 2); pm_rt_puts(&t, ", ");
    pm_rt_xmm(&t, d); x_rec_finish(b, ra, &t);
  }
}
static void x_pshift_imm(PmBuf* b, u8 op, int ext, int d, u8 imm) {
  u64 ra = x_rec_begin(b);
  int save = x_rec_hold; x_rec_hold = 1;
  x_sse_rr(b, 0x66, 0x0F, op, ext, d);
  pm_emit_byte(b, imm);
  x_rec_hold = save;
  if (pm_rec_on) {
    cstr nm = 0;
    if (op == 0x71) nm = ext == 2 ? "psrlw" : ext == 4 ? "psraw"
                     : ext == 6 ? "psllw" : 0;
    else if (op == 0x72) nm = ext == 2 ? "psrld" : ext == 4 ? "psrad"
                         : ext == 6 ? "pslld" : 0;
    else if (op == 0x73) nm = ext == 2 ? "psrlq" : ext == 3 ? "psrldq"
                         : ext == 6 ? "psllq" : ext == 7 ? "pslldq" : 0;
    if (nm) {
      PmRTxt t; pm_rt_init(&t); pm_rt_puts(&t, nm); pm_rt_ch(&t, ' ');
      pm_rt_imm(&t, imm); pm_rt_puts(&t, ", "); pm_rt_xmm(&t, d);
      x_rec_finish(b, ra, &t);
    }
  }
}

static void x_cvtsi2sd(PmBuf* b, int x, int r) {
  u64 ra = x_rec_begin(b);
  pm_emit_byte(b, 0xF2);
  x_rex(b, 1, x, 0, r);            // REX comes before the opcode, always
  pm_emit_byte(b, 0x0F);
  pm_emit_byte(b, 0x2A);
  x_modrm(b, 3, x, r);
  x_rec_xr(b, ra, "cvtsi2sdq", 8, r, x);
}
static void x_cvtsi2ss(PmBuf* b, int x, int r) {
  u64 ra = x_rec_begin(b);
  pm_emit_byte(b, 0xF3);
  x_rex(b, 1, x, 0, r);
  pm_emit_byte(b, 0x0F);
  pm_emit_byte(b, 0x2A);
  x_modrm(b, 3, x, r);
  x_rec_xr(b, ra, "cvtsi2ssq", 8, r, x);
}
// cvttsd2si r64, xmm: truncation, which is what a C++ cast asks for.
static void x_cvttsd2si(PmBuf* b, int r, int x, int w) {
  u64 ra = x_rec_begin(b);
  pm_emit_byte(b, 0xF2);
  x_rex(b, w, r, 0, x);
  pm_emit_byte(b, 0x0F);
  pm_emit_byte(b, 0x2C);
  x_modrm(b, 3, r, x);
  x_rec_rx(b, ra, w ? "cvttsd2siq" : "cvttsd2sil", w ? 8 : 4, r, x);
}
static void x_cvttss2si(PmBuf* b, int r, int x, int w) {
  u64 ra = x_rec_begin(b);
  pm_emit_byte(b, 0xF3);
  x_rex(b, w, r, 0, x);
  pm_emit_byte(b, 0x0F);
  pm_emit_byte(b, 0x2C);
  x_modrm(b, 3, r, x);
  x_rec_rx(b, ra, w ? "cvttss2siq" : "cvttss2sil", w ? 8 : 4, r, x);
}
static void x_cvtsd2ss(PmBuf* b, int d, int s) { x_sse_rr(b, 0xF2, 0x0F, 0x5A, d, s); }
static void x_cvtss2sd(PmBuf* b, int d, int s) { x_sse_rr(b, 0xF3, 0x0F, 0x5A, d, s); }

// Moving a scalar between an xmm register and a general one, which is how a
// float crosses the ABI boundary and how a bit pattern is reinterpreted.
static void x_movq_xr(PmBuf* b, int x, int r) {   // xmm <- gpr
  u64 ra = x_rec_begin(b);
  pm_emit_byte(b, 0x66);
  x_rex(b, 1, x, 0, r);
  pm_emit_byte(b, 0x0F);
  pm_emit_byte(b, 0x6E);
  x_modrm(b, 3, x, r);
  x_rec_xr(b, ra, "movq", 8, r, x);
}
static void x_movq_rx(PmBuf* b, int r, int x) {   // gpr <- xmm
  u64 ra = x_rec_begin(b);
  pm_emit_byte(b, 0x66);
  x_rex(b, 1, x, 0, r);
  pm_emit_byte(b, 0x0F);
  pm_emit_byte(b, 0x7E);
  x_modrm(b, 3, x, r);
  x_rec_rx(b, ra, "movq", 8, r, x);
}
static void x_movd_xr(PmBuf* b, int x, int r) {   // xmm <- 32-bit gpr
  u64 ra = x_rec_begin(b);
  pm_emit_byte(b, 0x66);
  x_rex(b, 0, x, 0, r);
  pm_emit_byte(b, 0x0F);
  pm_emit_byte(b, 0x6E);
  x_modrm(b, 3, x, r);
  x_rec_xr(b, ra, "movd", 4, r, x);
}
static void x_movd_rx(PmBuf* b, int r, int x) {
  u64 ra = x_rec_begin(b);
  pm_emit_byte(b, 0x66);
  x_rex(b, 0, x, 0, r);
  pm_emit_byte(b, 0x0F);
  pm_emit_byte(b, 0x7E);
  x_modrm(b, 3, x, r);
  x_rec_rx(b, ra, "movd", 4, r, x);
}

// --- the prologue and the fixups -------------------------------------------

static void x_prologue(PmObj* o, PmFnState* f) {
  PmBuf* b = &o->sec[PM_SEC_TEXT];
  u64 ra = b->n;
  if (f->saved_rbx) {
    pm_emit_byte(b, 0x53);                   // push rbx
    x_rec_r(b, ra, "pushq", 8, X_BX);
  }
  // R15 holds the locals' base and is callee-saved.  RBX (when used for `this`)
  // and R15 are saved before RBP so the RBP-relative caller area stays a fixed
  // frame shape; x_finish_fn picks the reserve that restores call alignment.
  ra = b->n;
  pm_emit_byte(b, 0x41); pm_emit_byte(b, 0x57);   // push r15
  x_rec_r(b, ra, "pushq", 8, X_15);
  ra = b->n;
  pm_emit_byte(b, 0x55);                     // push rbp
  x_rec_r(b, ra, "pushq", 8, X_BP);
  ra = b->n;
  pm_emit_byte(b, 0x48); pm_emit_byte(b, 0x89);
  pm_emit_byte(b, 0xE5);                     // mov rbp, rsp
  x_rec_rr(b, ra, "mov", 8, X_SP, X_BP);
  ra = b->n;
  pm_emit_byte(b, 0x48); pm_emit_byte(b, 0x81);
  pm_emit_byte(b, 0xEC);                     // sub rsp, imm32
  f->frame_at = b->n;
  pm_emit_u32(b, 0);
  if (pm_rec_on && pm_rec_active->obj) {
    PmRTxt t; pm_rt_init(&t);
    pm_rt_puts(&t, "subq $0, %rsp");
    f->rec_frame = pm_rec_add(pm_rec_active->obj, ra, b->n - ra,
                              PM_REC_INSN, t.s, t.n);
  }
  // The frame probe slot: five bytes the end of the function patches, to a
  // five-byte NOP or to a jump into the page walker below.  `sub rsp` touches no
  // memory, so without the walk a frame larger than a page skips the guard page
  // and the first access to a local faults (probes build/sd43.cpp .. sd48.cpp).
  // Five bytes either way, and after the frame immediate, so nothing else in the
  // function moves.
  f->probe_at = b->n;
  ra = b->n;
  pm_emit_byte(b, 0xE9);                     // jmp rel32, patched below
  pm_emit_u32(b, 0);
  if (pm_rec_on && pm_rec_active->obj) {
    PmRTxt t; pm_rt_init(&t);
    pm_rt_puts(&t, "jmp .LPM"); pm_rt_u64(&t, f->rec_id);
    pm_rt_ch(&t, '_'); pm_rt_u64(&t, PM_REC_SYN_PROBE);
    f->rec_probe = pm_rec_add(pm_rec_active->obj, ra, b->n - ra,
                              PM_REC_INSN, t.s, t.n);
  }
  // The locals' base: `lea r15, [rbp + disp]`, the displacement patched to
  // `-8*temp_max` when the body is complete.  Emitted after the probe slot, so
  // the walker's jump back lands on it.
  ra = b->n;
  x_rex(b, 1, X_LOC, 0, X_BP);
  pm_emit_byte(b, 0x8D);
  x_modrm(b, 2, X_LOC, X_BP);
  f->r15_at = b->n;
  pm_emit_u32(b, 0);
  if (pm_rec_on && pm_rec_active->obj) {
    PmRTxt t; pm_rt_init(&t);
    pm_rt_puts(&t, "leaq 0(%rbp), %r15");
    f->rec_r15 = pm_rec_add(pm_rec_active->obj, ra, b->n - ra,
                            PM_REC_INSN, t.s, t.n);
  }
}

static void x_epilogue(PmBuf* b, int pop_rbx) {
  u64 ra = x_rec_begin(b);
  pm_emit_byte(b, 0x48); pm_emit_byte(b, 0x89);
  pm_emit_byte(b, 0xEC);                     // mov rsp, rbp
  x_rec_rr(b, ra, "mov", 8, X_BP, X_SP);
  ra = b->n;
  pm_emit_byte(b, 0x5D);                     // pop rbp
  x_rec_r(b, ra, "popq", 8, X_BP);
  ra = b->n;
  pm_emit_byte(b, 0x41); pm_emit_byte(b, 0x5F);   // pop r15
  x_rec_r(b, ra, "popq", 8, X_15);
  if (pop_rbx) {
    ra = b->n;
    pm_emit_byte(b, 0x5B);                   // pop rbx
    x_rec_r(b, ra, "popq", 8, X_BX);
  }
  ra = b->n;
  pm_emit_byte(b, 0xC3);                     // ret
  x_rec_text(b, ra, "ret");
}

// The two fixups a function needs: its branches, and its frame size.  This is
// pm_finish_body() from architecture.md, section 6: one forward walk, no
// rewriting, done after the body is complete.
// The branch fixups alone.  A hand-written stub such as the exception unwinder
// has jumps to patch but no prologue, so it must not patch a frame immediate.
static void x_finish_jumps(PmObj* o, PmFnState* f) {
  PmBuf* b = &o->sec[PM_SEC_TEXT];
  for (u32 i = 0; i < f->njumps; i++) {
    if (f->jumps[i].label == 0xFFFFFFFFu) continue;   // removed with dead code
    u32 lb = f->jumps[i].label;
   if (lb >= f->label_cap || !f->label_def[lb]) continue;
    i64 disp = (i64)f->label_at[lb] - (i64)(f->jumps[i].at + 4);
    pm_patch_u32(b, f->jumps[i].at, (u32)(i32)disp);
  }
}

// One page.  The probe walks the frame in units of this.
enum { PM_PROBE_PAGE = 4096 };

// The page walker the probe slot jumps to for a frame whose *locals* are larger
// than a page.  It reads one byte of every page from the top of the frame (RBP)
// down to the stack pointer, so each touch is within a page of the last and the
// operating system commits the stack as it goes.  Only RAX and the flags are
// disturbed, because at this point RCX/RDX/R8/R9 and XMM0-3 still hold the
// arguments to spill.  `back` is where the walk returns to.
static void x_probe_walk(PmBuf* b, u64 back, u64 rec_id) {
  u64 ra = b->n;
  pm_emit_byte(b, 0x48); pm_emit_byte(b, 0x89); pm_emit_byte(b, 0xE8);
  x_rec_rr(b, ra, "mov", 8, X_BP, X_AX);
  u64 walk = b->n;                                  // mov rax, rbp
  ra = b->n;
  pm_emit_byte(b, 0x48); pm_emit_byte(b, 0x2D);
  pm_emit_u32(b, PM_PROBE_PAGE);                    // sub rax, 4096
  if (pm_rec_on) {
    PmRTxt t; pm_rt_init(&t);
    pm_rt_puts(&t, "subq "); pm_rt_imm(&t, PM_PROBE_PAGE);
    pm_rt_puts(&t, ", "); pm_rt_reg(&t, X_AX, 8);
    x_rec_finish(b, ra, &t);
  }
  ra = b->n;
  pm_emit_byte(b, 0x48); pm_emit_byte(b, 0x39);
  pm_emit_byte(b, 0xE0);                            // cmp rax, rsp
  x_rec_rr(b, ra, "cmp", 8, X_SP, X_AX);
  u64 jb_at = b->n;
  ra = b->n;
  pm_emit_byte(b, 0x72); pm_emit_byte(b, 0);        // jb done
  if (pm_rec_on && pm_rec_active->obj) {
    PmRTxt t; pm_rt_init(&t);
    pm_rt_puts(&t, "jb .LPM"); pm_rt_u64(&t, rec_id);
    pm_rt_ch(&t, '_'); pm_rt_u64(&t, PM_REC_SYN_PROBE_DONE);
    x_rec_finish(b, ra, &t);
  }
  ra = b->n;
  pm_emit_byte(b, 0x80); pm_emit_byte(b, 0x38);
  pm_emit_byte(b, 0x00);                            // cmp byte [rax], 0
  x_rec_mi(b, ra, "cmp", 1, X_AX, 0, 0);
  u64 jmp_at = b->n;
  ra = b->n;
  pm_emit_byte(b, 0xEB); pm_emit_byte(b, 0);        // jmp walk
  if (pm_rec_on && pm_rec_active->obj) {
    PmRTxt t; pm_rt_init(&t);
    pm_rt_puts(&t, "jmp .LPM"); pm_rt_u64(&t, rec_id);
    pm_rt_ch(&t, '_'); pm_rt_u64(&t, PM_REC_SYN_PROBE_WALK);
    x_rec_finish(b, ra, &t);
    pm_rec_abs_label(pm_rec_active->obj, walk, ".LPM", rec_id,
                     PM_REC_SYN_PROBE_WALK);
  }
  u64 done = b->n;
  ra = b->n;
  pm_emit_byte(b, 0xE9);                            // jmp back
  pm_emit_u32(b, 0);
  if (pm_rec_on && pm_rec_active->obj) {
    PmRTxt t; pm_rt_init(&t);
    pm_rt_puts(&t, "jmp .LPM"); pm_rt_u64(&t, rec_id);
    pm_rt_ch(&t, '_'); pm_rt_u64(&t, PM_REC_SYN_PROBE_BACK);
    x_rec_finish(b, ra, &t);
    pm_rec_abs_label(pm_rec_active->obj, done, ".LPM", rec_id,
                     PM_REC_SYN_PROBE_DONE);
  }
  // Every displacement is worked out here, never as the argument of one of the
  // emit macros: their sequence point is inside the subscript, so an argument
  // that reads the cursor sees it already moved.
  b->p[jb_at + 1] = (u8)(done - (jb_at + 2));
  b->p[jmp_at + 1] = (u8)(walk - (jmp_at + 2));
  u64 back_at = done + 1;
  pm_patch_u32(b, back_at, (u32)(i32)((i64)back - (i64)(back_at + 4)));
}

// The probe slot of the function just emitted, decided on the frame the
// function finally has: a five-byte NOP when it fits in one page - the case the
// frame cannot stride far enough to miss the guard page, and the case
// `build/sd45.cpp` (all-small frames) keeps byte for byte - and a jump into the
// page walker otherwise.
static void x_patch_probe(PmObj* o, PmFnState* f, u32 frame) {
  PmBuf* b = &o->sec[PM_SEC_TEXT];
  u64 at = f->probe_at;
  if (!at || at + 5 > b->n) return;
  if (frame <= PM_PROBE_PAGE) {
    b->p[at + 0] = 0x0F;
    b->p[at + 1] = 0x1F;
    b->p[at + 2] = 0x44;
    b->p[at + 3] = 0x00;
    b->p[at + 4] = 0x00;                    // nop dword [rax + rax*1 + 0]
    if (pm_rec_on) pm_rec_set_text(o, f->rec_probe,
                                    "nopl 0(%rax,%rax,1)", 19);
    return;
  }
  u64 stub = b->n;
  if (pm_rec_on) {
    pm_rec_abs_label(o, stub, ".LPM", f->rec_id, PM_REC_SYN_PROBE);
    pm_rec_abs_label(o, at + 5, ".LPM", f->rec_id, PM_REC_SYN_PROBE_BACK);
    PmRTxt t; pm_rt_init(&t);
    pm_rt_puts(&t, "jmp .LPM"); pm_rt_u64(&t, f->rec_id);
    pm_rt_ch(&t, '_'); pm_rt_u64(&t, PM_REC_SYN_PROBE);
    pm_rec_set_text(o, f->rec_probe, t.s, t.n);
  }
  x_probe_walk(b, at + 5, f->rec_id);
  pm_patch_u32(b, at + 1, (u32)(i32)((i64)stub - (i64)(at + 5)));
}

static void x_finish_fn(PmObj* o, PmFnState* f) {
  PmBuf* b = &o->sec[PM_SEC_TEXT];
  x_finish_jumps(o, f);
  if (f->opt_frameless) return;
  // The bank is this function's own temp high-water, not the maximum: a
  // function that pushes three temporaries reserves 24 bytes, not 8192.
  u32 bank = f->temp_max * 8;
  u32 frame = f->local_size + bank + f->out_args * 8 + 40
              + f->opt_frame_bytes;
  frame = (frame + 15) & ~15u;
  if (frame < 32) frame = 32;
  // With an even number of saved-register pushes before RBP the reservation
  // needs eight extra bytes; with RBX saved the three pushes already leave the
  // body aligned when the aligned frame is subtracted.
  u32 reserve = frame + (f->saved_rbx ? 0 : 8);
  pm_patch_u32(b, f->frame_at, reserve);
  if (f->r15_at) pm_patch_u32(b, f->r15_at, (u32)(i32)(-(i64)bank));
  if (pm_rec_on && pm_rec_active->obj) {
    PmRTxt t; pm_rt_init(&t);
    pm_rt_puts(&t, "subq "); pm_rt_imm(&t, reserve);
    pm_rt_puts(&t, ", %rsp");
    pm_rec_set_text(o, f->rec_frame, t.s, t.n);
    if (f->rec_r15 != 0xFFFFFFFFu && f->r15_at) {
      pm_rt_init(&t);
      pm_rt_puts(&t, "leaq "); pm_rt_i64(&t, -(i64)bank);
      pm_rt_puts(&t, "(%rbp), %r15");
      pm_rec_set_text(o, f->rec_r15, t.s, t.n);
    }
  }
  x_patch_probe(o, f, reserve);
}
