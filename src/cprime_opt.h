// cprime - bounded function compaction for the direct x64 emitter.
//
// The emitter writes straight to bytes.  This pass only removes ranges whose
// reachability is already proven at the emission site, then remaps the
// function's labels, branches, relocations, and named landing pad.  It is not
// an IR and allocates nothing.

struct CprimeOptCut {
  u64 a;
  u64 b;
};

static int cprime_opt_cut_contains(const CprimeOptCut* cuts, u32 n, u64 off) {
  for (u32 i = 0; i < n; i++) {
    if (off < cuts[i].a) return 0;
    if (off < cuts[i].b) return 1;
  }
  return 0;
}

static int cprime_opt_cut_inside(const CprimeOptCut* cuts, u32 n, u64 off) {
  for (u32 i = 0; i < n; i++) {
    if (off <= cuts[i].a) return 0;
    if (off < cuts[i].b) return 1;
  }
  return 0;
}

static u64 cprime_opt_map_off(const CprimeOptCut* cuts, u32 n, u64 off) {
  u64 removed = 0;
  for (u32 i = 0; i < n; i++) {
    if (off <= cuts[i].a) break;
    if (off < cuts[i].b) return cuts[i].a - removed;
    removed += cuts[i].b - cuts[i].a;
  }
  return off - removed;
}

static void cprime_opt_copy_bytes(u8* dst, const u8* src, u64 n) {
  for (u64 i = 0; i < n; i++) dst[i] = src[i];
}

static int cprime_opt_compact(CprimeObj* o, CprimeFnState* f, u32 rel_start,
                          u32 sym_start, u64 old_end, CprimeOptCut* cuts,
                          u32 ncuts) {
  if (!ncuts || !cuts) return 0;

  // Sort and coalesce.  A function has a small number of return paths, so the
  // insertion sort costs less than maintaining a general allocator here.
  for (u32 i = 1; i < ncuts; i++) {
    CprimeOptCut v = cuts[i];
    u32 j = i;
    while (j && cuts[j - 1].a > v.a) {
      cuts[j] = cuts[j - 1];
      j--;
    }
    cuts[j] = v;
  }
  u32 m = 0;
  u64 start = f->start;
  for (u32 i = 0; i < ncuts; i++) {
    u64 a = cuts[i].a, b = cuts[i].b;
    if (a < start) a = start;
    if (b > old_end) b = old_end;
    if (a >= b) continue;
    if (m && a <= cuts[m - 1].b) {
      if (b > cuts[m - 1].b) cuts[m - 1].b = b;
    } else {
      cuts[m].a = a;
      cuts[m].b = b;
      m++;
    }
  }
  if (!m) return 0;

  // A retained branch may not target a label that is leaving with dead code.
  // If one does, the function was classified too aggressively; leave it whole
  // for the guarded runtime path instead of redirecting the branch to a cut.
  for (u32 i = 0; i < f->njumps; i++) {
    if (cprime_opt_cut_contains(cuts, m, f->jumps[i].at)) continue;
    u32 lb = f->jumps[i].label;
    if (lb < f->label_cap && f->label_def[lb]
        && cprime_opt_cut_inside(cuts, m, f->label_at[lb])) {
      return 0;
    }
  }

  CprimeBuf* b = &o->sec[CPRIME_SEC_TEXT];
  u64 src = start, dst = start;
  for (u32 i = 0; i < m; i++) {
    if (cuts[i].a > src) {
      cprime_opt_copy_bytes(b->p + dst, b->p + src, cuts[i].a - src);
      dst += cuts[i].a - src;
    }
    src = cuts[i].b;
  }
  if (src < old_end) {
    cprime_opt_copy_bytes(b->p + dst, b->p + src, old_end - src);
    dst += old_end - src;
  }
  b->n = dst;

  for (u32 i = 0; i < f->nlabels; i++) {
    f->label_at[i] = cprime_opt_map_off(cuts, m, f->label_at[i]);
  }
  for (u32 i = 0; i < f->njumps; i++) {
    if (cprime_opt_cut_contains(cuts, m, f->jumps[i].at)) {
      // The branch belongs to dead EH setup and is leaving with it.  Mark it
      // dead so the final fixup pass cannot write its displacement over the
      // first retained instruction at the cut boundary.
      f->jumps[i].at = 0;
      f->jumps[i].label = 0xFFFFFFFFu;
    } else {
      f->jumps[i].at = cprime_opt_map_off(cuts, m, f->jumps[i].at);
    }
  }
  if (f->frame_at) f->frame_at = cprime_opt_map_off(cuts, m, f->frame_at);
  if (f->probe_at) f->probe_at = cprime_opt_map_off(cuts, m, f->probe_at);
  if (f->r15_at) f->r15_at = cprime_opt_map_off(cuts, m, f->r15_at);
  // Every landing pad created while this function emitted - the function's own
  // and one per catch handler - is named by a text symbol.  All of them move
  // with the compacted stream; leaving a handler's old offset behind sends the
  // unwinder into the middle of an instruction.
  for (u32 i = sym_start; i < o->nsyms; i++) {
    CprimeOutSym* s = o->syms[i];
    if (s && s->section == CPRIME_SEC_TEXT && s->offset >= start
        && s->offset < old_end) {
      s->offset = cprime_opt_map_off(cuts, m, s->offset);
    }
  }

  // Relocations in the compacted function either move with their instruction
  // or belong to removed dead code.  Relocations emitted for other sections in
  // the same expression remain untouched.
  u32 w = rel_start;
  for (u32 i = rel_start; i < o->nrel; i++) {
    CprimeReloc r = o->rel[i];
    if (r.section == CPRIME_SEC_TEXT && r.at >= start && r.at < old_end) {
      if (cprime_opt_cut_contains(cuts, m, r.at)) continue;
      r.at = cprime_opt_map_off(cuts, m, r.at);
    }
    o->rel[w++] = r;
  }
  o->nrel = w;
  return 1;
}

// --- bounded register promotion for the direct x64 emitter ----------------
//
// The emitter writes a deliberately simple frame: local scalars live at
// `[r15-disp]`, expression temporaries at `[rbp-disp]`, and every operation
// reloads and stores its operands.  This pass decodes the completed body,
// promotes the most frequently used private integer slots into registers that
// the body does not otherwise name, saves nonvolatile registers across calls,
// and rewrites the instruction stream.  It is a single bounded x64-to-x64 pass:
// no IR is built and an unsupported instruction leaves the function unchanged.

struct CprimeFnLocal {
  i32 disp;   // negative displacement from X_LOC (r15)
  u16 size;   // allocated bytes in the frame
  u8  width;  // scalar access width: 1, 2, 4 or 8; 0 for a non-scalar
  u8  pad;
};

static void cprime_opt_local_add(CprimeFnState* f, i64 offset, u32 size, u32 width) {
  if (!f || !f->arena || width > 8) return;
  if (f->nopt_locals >= f->opt_local_cap) {
    u32 cap = f->opt_local_cap ? f->opt_local_cap * 2 : 32;
    CprimeFnLocal* p = (CprimeFnLocal*)cprime_alloc(f->arena,
                                         (u64)cap * sizeof(CprimeFnLocal), 8);
    if (!p) return;
    for (u32 i = 0; i < f->nopt_locals; i++) p[i] = f->opt_locals[i];
    f->opt_locals = p;
    f->opt_local_cap = cap;
  }
  CprimeFnLocal* l = &f->opt_locals[f->nopt_locals++];
  l->disp = (i32)(-offset);
  l->size = (u16)(size > 65535 ? 65535 : size);
  l->width = (u8)width;
  l->pad = 0;
}

enum {
  CPRIME_OPT_MAX_BYTES = 1048576,
  CPRIME_OPT_MAX_INSNS = 131072,
  CPRIME_OPT_MAX_SLOTS = 1024
};

enum {
  CPRIME_MEMK_NONE = 0,
  CPRIME_MEMK_LOAD,
  CPRIME_MEMK_STORE,
  CPRIME_MEMK_STORE_IMM,
  CPRIME_MEMK_LOAD_SX8,
  CPRIME_MEMK_LOAD_SX16,
  CPRIME_MEMK_LOAD_ZX8,
  CPRIME_MEMK_LOAD_ZX16,
  CPRIME_MEMK_LOAD_SXD,
  CPRIME_MEMK_INCDEC,
  CPRIME_MEMK_XCHG,
  CPRIME_MEMK_LEA,
  CPRIME_MEMK_UNSUP,
  CPRIME_MEMK_SSE,
  CPRIME_MEMK_SSE_LOAD,
  CPRIME_MEMK_SSE_STORE
};

typedef struct CprimeOptIns {
  u32 off;
  u32 len;
  u32 new_off;
  u32 label_off;
  i32 disp;
  u8  op;
  u8  op2;
  u8  rex;
  u8  pfx;
  u8  new_dest;
  u8  new_base;
  u8  mem_absorb;
  u8  width;
  u8  mod;
  u8  kind;
  u8  hasmem;
  u8  hasindex;
  u8  branch;
  u8  rel;
  u8  imm;
  u8  fs_jump;
  u8  covered;
  u8  drop;
  u8  extra_entry;
  u8  extra_before;
  u8  extra_after;
  u8  new_len;
  u8  flip_cc;
  u8  align_pad;
  u8  loop_head;
  signed char base;
  signed char reg;
  signed char rm;
  signed char index;
  short slot;
  u32 target_off;
  i32 target_idx;
} CprimeOptIns;

typedef struct CprimeOptSlot {
  i32 disp;
  u16 count;
  u8  base_kind;       // 0: r15 locals, 1: rbp temporaries
  u8  width;           // scalar type width
  u8  alloc;
  u8  used;
  u8  bad;
  u8  has_read;
  u8  has_write;
  u8  xmm;
  u8  local;
  u8  reg;
} CprimeOptSlot;

static CprimeOptIns cprime_opt_ins[CPRIME_OPT_MAX_INSNS];
static CprimeOptSlot cprime_opt_slots[CPRIME_OPT_MAX_SLOTS];
static u8 cprime_opt_code[CPRIME_OPT_MAX_BYTES + 4096];
static u8 cprime_opt_tmp[32];
static u8 cprime_opt_target[CPRIME_OPT_MAX_INSNS];
static u16 cprime_opt_live[CPRIME_OPT_MAX_INSNS + 1];

static u32 cprime_opt_rd32(const u8* p) {
  return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16)
         | ((u32)p[3] << 24);
}

static i64 cprime_opt_rd_disp(const u8* p, u32 len) {
  if (len == 1) return (i64)(signed char)p[0];
  return (i64)(i32)cprime_opt_rd32(p);
}

// The emitter's x64 subset.  Unsupported encodings return failure so the
// caller keeps the complete function bytes untouched.
static int cprime_opt_decode(const u8* p, u32 n, CprimeOptIns* d, u32* used) {
  u32 i = 0;
  u8 p66 = 0, pf2 = 0, pf3 = 0, lock = 0;
  u8 op = 0, op2 = 0, rex = 0;
  int hasmod = 0, imm = 0, rel = 0, branch = 0;
  int width = 4, kind = CPRIME_MEMK_NONE;
  int reg_is_gpr = 0, rm_is_gpr = 0, reg_xmm = 0, rm_xmm = 0;

  for (u32 q = 0; q < 64; q++) {
    if (i >= n) return 0;
    u8 b = p[i];
    if (b == 0x66) { p66 = 1; i++; continue; }
    if (b == 0xF2) { pf2 = 1; i++; continue; }
    if (b == 0xF3) { pf3 = 1; i++; continue; }
    if (b == 0xF0) { lock = 1; i++; continue; }
    if (b == 0x65 || b == 0x64 || b == 0x67) { i++; continue; }
    if ((b & 0xF0) == 0x40) { rex = b; i++; }
    break;
  }
  if (i >= n) return 0;
  op = p[i++];
  d->op = op;
  d->op2 = 0;
  d->rex = rex;
  d->pfx = 0;
  d->new_dest = 0xFF;
  d->new_base = 0xFF;
  d->mem_absorb = 0;
  d->mod = 3;
  d->base = -1;
  d->reg = -1;
  d->rm = -1;
  d->index = -1;
  d->disp = 0;
  d->hasmem = 0;
  d->hasindex = 0;
  d->slot = -1;
  d->kind = CPRIME_MEMK_NONE;
  d->width = (u8)((rex & 8) ? 8 : (p66 ? 2 : 4));
  d->fs_jump = 0;
  d->covered = 0;
  d->drop = 0;
  d->extra_entry = 0;
  d->extra_before = 0;
  d->extra_after = 0;
  d->new_len = 0;
  d->flip_cc = 0;
  d->align_pad = 0;
  d->loop_head = 0;
  d->target_off = 0xFFFFFFFFu;
  d->target_idx = -1;
  width = d->width;

  if (op == 0x0F) {
    if (i >= n) return 0;
    op2 = p[i++];
    d->op2 = op2;
    if (op2 >= 0x80 && op2 <= 0x8F) {
      rel = 4; branch = 4; kind = CPRIME_MEMK_NONE;
    } else if (op2 >= 0x90 && op2 <= 0x9F) {
      hasmod = 1; d->width = 1; reg_is_gpr = 1;
    } else if (op2 >= 0xC8 && op2 <= 0xCF) {
      d->reg = (op2 & 7) + ((rex & 1) << 3);
      reg_is_gpr = 1;
    } else {
      hasmod = 1;
      switch (op2) {
        case 0x10: case 0x11:
          width = pf3 ? 4 : pf2 ? 8 : 16;
          kind = (pf2 || pf3)
                 ? (op2 == 0x10 ? CPRIME_MEMK_SSE_LOAD : CPRIME_MEMK_SSE_STORE)
                 : CPRIME_MEMK_SSE;
          reg_xmm = 1; rm_xmm = 1;
          break;
        case 0x28: case 0x29: case 0x2E: case 0x2F:
        case 0x57: case 0x58: case 0x59: case 0x5A:
        case 0x5C: case 0x5E: case 0x60: case 0x61:
        case 0x67: case 0x68: case 0x69: case 0x6B:
        case 0x6C: case 0x6F: case 0x70: case 0x71:
        case 0x72: case 0x73: case 0x7F:
        case 0xC6: case 0xE5: case 0xEF:
        case 0xF5: case 0xF9: case 0xFA: case 0xFD:
        case 0xFE:
          width = 16;
          kind = CPRIME_MEMK_SSE;
          reg_xmm = 1; rm_xmm = 1;
          if (op2 == 0x70 || op2 == 0x71 || op2 == 0x72
              || op2 == 0x73 || op2 == 0xC6) imm = 1;
          break;
        case 0xC4:
          // PINSRW xmm, r32/m16, imm8: the ModRM r/m operand is a GPR or
          // memory source, not an XMM register.
          width = 4;
          kind = CPRIME_MEMK_SSE;
          reg_xmm = 1;
          rm_is_gpr = 1;
          imm = 1;
          break;
        case 0x2A: case 0x2C:
          width = (rex & 8) ? 8 : 4;
          kind = CPRIME_MEMK_SSE;
          if (op2 == 0x2C) { reg_is_gpr = 1; rm_xmm = 1; }
          else { reg_xmm = 1; rm_is_gpr = 1; }
          break;
        case 0x6E:
          width = (rex & 8) ? 8 : 4;
          kind = CPRIME_MEMK_SSE;
          reg_xmm = 1;
          rm_is_gpr = 1;
          break;
        case 0x7E:
          width = (rex & 8) ? 8 : 4;
          kind = pf3 && !p66 ? CPRIME_MEMK_SSE_LOAD : CPRIME_MEMK_SSE;
          reg_xmm = 1;
          if (p66) rm_is_gpr = 1;
          else rm_xmm = 1;
          break;
        case 0xD6:
          width = 8;
          kind = CPRIME_MEMK_SSE_STORE;
          reg_xmm = 1; rm_xmm = 1;
          break;
        case 0xAF:
          kind = CPRIME_MEMK_UNSUP; reg_is_gpr = 1; rm_is_gpr = 1; break;
        case 0xB6: case 0xBE:
          width = 1;
          kind = op2 == 0xB6 ? CPRIME_MEMK_LOAD_ZX8 : CPRIME_MEMK_LOAD_SX8;
          reg_is_gpr = 1; break;
        case 0xB7: case 0xBF:
          width = 2;
          kind = op2 == 0xB7 ? CPRIME_MEMK_LOAD_ZX16 : CPRIME_MEMK_LOAD_SX16;
          reg_is_gpr = 1; break;
        case 0xB0: case 0xB1:
          kind = CPRIME_MEMK_UNSUP; reg_is_gpr = 1; rm_is_gpr = 1; break;
        case 0xBC: case 0xBD: case 0xC1:
          kind = CPRIME_MEMK_UNSUP; reg_is_gpr = 1; rm_is_gpr = 1; break;
        case 0xAE: case 0x1F:
          kind = CPRIME_MEMK_NONE; break;
        default:
          return 0;
      }
    }
  } else if ((op <= 0x3B && (op & 7) <= 3)
             || op == 0x84 || op == 0x85) {
    hasmod = 1;
    if ((op & 1) == 0 || op == 0x84) d->width = 1;
    width = d->width;
    kind = (op == 0x84 || op == 0x85) ? CPRIME_MEMK_UNSUP : CPRIME_MEMK_UNSUP;
    reg_is_gpr = 1; rm_is_gpr = 1;
  } else if ((op & 7) == 4 && op <= 0x3C) {
    imm = 1;
  } else if ((op & 7) == 5 && op <= 0x3D) {
    imm = p66 ? 2 : 4;
    *used |= 1u; // rax is the accumulator form
  } else if (op >= 0x50 && op <= 0x5F) {
    d->reg = (op & 7) + ((rex & 1) << 3);
    reg_is_gpr = 1;
  } else if (op == 0x63) {
    hasmod = 1; width = 4; d->width = 4; kind = CPRIME_MEMK_LOAD_SXD;
    reg_is_gpr = 1; rm_is_gpr = 1;
  } else if (op == 0x69 || op == 0x6B) {
    hasmod = 1; imm = op == 0x6B ? 1 : (p66 ? 2 : 4);
    kind = CPRIME_MEMK_UNSUP; reg_is_gpr = 1; rm_is_gpr = 1;
  } else if (op >= 0x70 && op <= 0x7F) {
    rel = 1; branch = 1;
  } else if (op == 0x80 || op == 0x81 || op == 0x83) {
    hasmod = 1;
    if (op == 0x80) d->width = 1;
    width = d->width;
    imm = op == 0x81 ? (p66 ? 2 : 4) : 1;
    kind = CPRIME_MEMK_UNSUP; rm_is_gpr = 1;
  } else if (op == 0x86 || op == 0x87) {
    hasmod = 1;
    if (op == 0x86) d->width = 1;
    width = d->width;
    kind = CPRIME_MEMK_XCHG; reg_is_gpr = 1; rm_is_gpr = 1;
  } else if (op == 0x88 || op == 0x89 || op == 0x8A || op == 0x8B) {
    hasmod = 1;
    if (op == 0x88 || op == 0x8A) d->width = 1;
    width = d->width;
    kind = (op == 0x88 || op == 0x89) ? CPRIME_MEMK_STORE : CPRIME_MEMK_LOAD;
    reg_is_gpr = 1; rm_is_gpr = 1;
  } else if (op == 0x8D) {
    hasmod = 1; d->width = 8; kind = CPRIME_MEMK_LEA;
    reg_is_gpr = 1;
  } else if (op == 0x90) {
    /* nop */
  } else if (op == 0x99) {
    *used |= (1u << 0) | (1u << 2);
  } else if (op >= 0xB0 && op <= 0xBF) {
    d->reg = (op & 7) + ((rex & 1) << 3);
    reg_is_gpr = 1;
    if (op < 0xB8) {
      d->width = 1; imm = 1;
    } else {
      d->width = (u8)((rex & 8) ? 8 : (p66 ? 2 : 4));
      imm = d->width;
    }
  } else if (op == 0xC0 || op == 0xC1) {
    hasmod = 1;
    if (op == 0xC0) d->width = 1;
    width = d->width;
    imm = 1; kind = CPRIME_MEMK_UNSUP; rm_is_gpr = 1;
  } else if (op == 0xC2) {
    imm = 2; kind = CPRIME_MEMK_UNSUP; /* ret imm16: not optimized */
  } else if (op == 0xC3) {
    kind = CPRIME_MEMK_NONE;
  } else if (op == 0xC6 || op == 0xC7) {
    hasmod = 1;
    if (op == 0xC6) d->width = 1;
    width = d->width;
    imm = op == 0xC6 ? 1 : (p66 ? 2 : 4);
    kind = CPRIME_MEMK_STORE_IMM; rm_is_gpr = 1;
  } else if (op == 0xC9) {
    /* leave */
  } else if (op == 0xD1 || op == 0xD3) {
    hasmod = 1;
    width = d->width;
    if (op == 0xD3) *used |= (1u << 1);
    kind = CPRIME_MEMK_UNSUP; rm_is_gpr = 1;
  } else if (op == 0xE8) {
    rel = 4; kind = CPRIME_MEMK_NONE;
  } else if (op == 0xE9) {
    rel = 4; branch = 4;
  } else if (op == 0xEB) {
    rel = 1; branch = 1;
  } else if (op == 0xF6 || op == 0xF7) {
    hasmod = 1;
    if (op == 0xF6) d->width = 1;
    width = d->width;
    kind = CPRIME_MEMK_UNSUP; rm_is_gpr = 1;
    /* The immediate length depends on the group extension after ModRM. */
  } else if (op == 0xFE || op == 0xFF) {
    hasmod = 1;
    if (op == 0xFE) d->width = 1;
    width = d->width;
    kind = CPRIME_MEMK_UNSUP; rm_is_gpr = 1;
  } else {
    return 0;
  }

  if (hasmod) {
    if (i >= n) return 0;
    u8 m = p[i++];
    d->mod = (u8)(m >> 6);
    d->reg = (signed char)(((m >> 3) & 7) + ((rex & 4) << 1));
    int rm7 = m & 7;
    if (d->mod == 3) {
      d->rm = (signed char)(rm7 + ((rex & 1) << 3));
    } else {
      d->hasmem = 1;
      int base;
      if (rm7 == 4) {
        if (i >= n) return 0;
        u8 sib = p[i++];
        int idx = ((sib >> 3) & 7) + ((rex & 2) << 2);
        int sc = sib >> 6;
        (void)sc;
        if (idx != 4 || (rex & 2)) {
          d->hasindex = 1;
          d->index = (signed char)idx;
        }
        base = (sib & 7) + ((rex & 1) << 3);
        if (d->mod == 0 && (base & 7) == 5) base = -1;
      } else if (d->mod == 0 && rm7 == 5) {
        base = -2; // rip-relative
      } else {
        base = rm7 + ((rex & 1) << 3);
      }
      d->base = (signed char)base;
      if (d->mod == 1) {
        if (i >= n) return 0;
        d->disp = (i32)(signed char)p[i++];
      } else if (d->mod == 2 || (d->mod == 0 && (rm7 == 5 || base == -1))) {
        if (i + 4 > n) return 0;
        d->disp = (i32)cprime_opt_rd32(p + i);
        i += 4;
      }
    }
    if (op == 0xF6 || op == 0xF7) {
      u32 ext = (u32)(d->reg & 7);
      if (ext == 0 || ext == 1) imm = op == 0xF6 ? 1 : (p66 ? 2 : 4);
      if (ext == 6 || ext == 7) *used |= (1u << 0) | (1u << 2);
    } else if (op == 0xFE || op == 0xFF) {
      u32 ext = (u32)(d->reg & 7);
      if (op == 0xFF && ext == 2) kind = CPRIME_MEMK_UNSUP; // indirect call
      else if (op == 0xFF && ext == 4) kind = CPRIME_MEMK_UNSUP; // indirect jmp
      else if (ext == 0 || ext == 1) kind = CPRIME_MEMK_INCDEC;
      else kind = CPRIME_MEMK_UNSUP;
      reg_is_gpr = 0;
    }
  }

  if (i + (u32)rel + (u32)imm > n) return 0;
  d->width = (u8)width;
  d->kind = (u8)kind;
  d->rel = (u8)rel;
  d->branch = (u8)branch;
  d->imm = (u8)imm;
  d->pfx = (u8)((p66 ? 1 : 0) | (pf2 ? 2 : 0) | (pf3 ? 4 : 0)
                | (lock ? 8 : 0));
  i += (u32)rel + (u32)imm;
  d->len = i;
  if (lock && d->hasmem) d->kind = CPRIME_MEMK_UNSUP;

  if (d->hasmem && !d->hasindex) {
    if (kind == CPRIME_MEMK_LOAD || kind == CPRIME_MEMK_STORE
        || kind == CPRIME_MEMK_STORE_IMM || kind == CPRIME_MEMK_LOAD_SX8
        || kind == CPRIME_MEMK_LOAD_SX16 || kind == CPRIME_MEMK_LOAD_ZX8
        || kind == CPRIME_MEMK_LOAD_ZX16 || kind == CPRIME_MEMK_LOAD_SXD
        || kind == CPRIME_MEMK_INCDEC || kind == CPRIME_MEMK_XCHG
        || kind == CPRIME_MEMK_LEA || kind == CPRIME_MEMK_SSE
        || kind == CPRIME_MEMK_SSE_LOAD || kind == CPRIME_MEMK_SSE_STORE) {
      d->kind = (u8)kind;
    } else if (kind != CPRIME_MEMK_UNSUP) {
      d->kind = CPRIME_MEMK_UNSUP;
    }
  } else if (!d->hasmem) {
    if (kind != CPRIME_MEMK_LEA && kind != CPRIME_MEMK_SSE
        && kind != CPRIME_MEMK_LOAD_SX8 && kind != CPRIME_MEMK_LOAD_SX16
        && kind != CPRIME_MEMK_LOAD_ZX8 && kind != CPRIME_MEMK_LOAD_ZX16
        && kind != CPRIME_MEMK_LOAD_SXD)
      d->kind = CPRIME_MEMK_NONE;
    else
      d->kind = CPRIME_MEMK_NONE;
  }

  if (reg_is_gpr && d->reg >= 0) *used |= 1u << d->reg;
  if (rm_is_gpr && d->mod == 3 && d->rm >= 0) *used |= 1u << d->rm;
  if (d->base >= 0) *used |= 1u << d->base;
  if (d->index >= 0) *used |= 1u << d->index;
  if (reg_xmm && d->reg >= 0) *used |= 1u << (16 + d->reg);
  if (rm_xmm && d->mod == 3 && d->rm >= 0) *used |= 1u << (16 + d->rm);
  return 1;
}

static int cprime_opt_rex_needed(int w, int r, int x, int b, int byteop) {
  return w || r >= 8 || x >= 8 || b >= 8
         || (byteop && (((r & 7) >= 4) || ((b & 7) >= 4)));
}

static u32 cprime_opt_put_rex(u8* o, u32 k, int w, int r, int x, int b,
                          int byteop) {
  if (!cprime_opt_rex_needed(w, r, x, b, byteop)) return k;
  o[k++] = (u8)(0x40 | (w ? 8 : 0) | (r >= 8 ? 4 : 0)
                      | (x >= 8 ? 2 : 0) | (b >= 8 ? 1 : 0));
  return k;
}

static u32 cprime_opt_put_rr(u8* o, u32 k, u8 op, int regf, int rm) {
  o[k++] = op;
  o[k++] = (u8)(0xC0 | ((regf & 7) << 3) | (rm & 7));
  return k;
}

// Rewrite one promoted slot access to its register form.  The caller has
// already proved that the new instruction does not grow past the memory form.
static u32 cprime_opt_encode_slot(u8* o, const u8* src, const CprimeOptIns* d,
                              int sr) {
  u32 k = 0;
  int w = d->width;
  int byteop = w == 1;
  int rexw = w == 8;

  switch (d->kind) {
    case CPRIME_MEMK_LOAD:
      if (w == 2) o[k++] = 0x66;
      k = cprime_opt_put_rex(o, k, rexw, d->reg, 0, sr, byteop);
      k = cprime_opt_put_rr(o, k, (u8)(byteop ? 0x8A : 0x8B), d->reg, sr);
      return k;
    case CPRIME_MEMK_STORE:
      if (w == 2) o[k++] = 0x66;
      k = cprime_opt_put_rex(o, k, rexw, d->reg, 0, sr, byteop);
      k = cprime_opt_put_rr(o, k, (u8)(byteop ? 0x88 : 0x89), d->reg, sr);
      return k;
    case CPRIME_MEMK_LOAD_SXD:
      k = cprime_opt_put_rex(o, k, 1, d->reg, 0, sr, 0);
      return cprime_opt_put_rr(o, k, 0x63, d->reg, sr);
    case CPRIME_MEMK_LOAD_SX8:
    case CPRIME_MEMK_LOAD_ZX8:
    case CPRIME_MEMK_LOAD_SX16:
    case CPRIME_MEMK_LOAD_ZX16: {
      u8 op2 = (u8)((d->kind == CPRIME_MEMK_LOAD_SX8) ? 0xBE
                  : (d->kind == CPRIME_MEMK_LOAD_ZX8) ? 0xB6
                  : (d->kind == CPRIME_MEMK_LOAD_SX16) ? 0xBF : 0xB7);
      k = cprime_opt_put_rex(o, k, (d->rex & 8) ? 1 : 0, d->reg, 0, sr,
                         d->kind == CPRIME_MEMK_LOAD_SX8
                         || d->kind == CPRIME_MEMK_LOAD_ZX8);
      o[k++] = 0x0F;
      return cprime_opt_put_rr(o, k, op2, d->reg, sr);
    }
    case CPRIME_MEMK_STORE_IMM:
      if (d->op == 0xC6) {
        k = cprime_opt_put_rex(o, k, 0, 0, 0, sr, 1);
        o[k++] = (u8)(0xB0 + (sr & 7));
        o[k++] = src[d->len - 1];
        return k;
      }
      if (w == 8) {
        k = cprime_opt_put_rex(o, k, 1, 0, 0, sr, 0);
        k = cprime_opt_put_rr(o, k, 0xC7, 0, sr);
        for (u32 i = d->len - 4; i < d->len; i++) o[k++] = src[i];
        return k;
      }
      if (w == 2) o[k++] = 0x66;
      k = cprime_opt_put_rex(o, k, 0, 0, 0, sr, 0);
      o[k++] = (u8)(0xB8 + (sr & 7));
      for (u32 i = d->len - w; i < d->len; i++) o[k++] = src[i];
      return k;
    case CPRIME_MEMK_INCDEC: {
      int ext = d->reg & 7;
      if (w == 2) o[k++] = 0x66;
      k = cprime_opt_put_rex(o, k, rexw, 0, 0, sr, byteop);
      o[k++] = (u8)(byteop ? 0xFE : 0xFF);
      o[k++] = (u8)(0xC0 | ((ext & 7) << 3) | (sr & 7));
      return k;
    }
    case CPRIME_MEMK_XCHG:
      if (w == 2) o[k++] = 0x66;
      k = cprime_opt_put_rex(o, k, rexw, d->reg, 0, sr, byteop);
      return cprime_opt_put_rr(o, k, (u8)(byteop ? 0x86 : 0x87), d->reg, sr);
    case CPRIME_MEMK_SSE_LOAD:
    case CPRIME_MEMK_SSE_STORE:
      if (w != 4 && w != 8) return 0;
      o[k++] = (u8)(w == 4 ? 0xF3 : 0xF2);
      k = cprime_opt_put_rex(o, k, 0, d->reg, 0, sr, 0);
      o[k++] = 0x0F;
      o[k++] = (u8)(d->kind == CPRIME_MEMK_SSE_LOAD ? 0x10 : 0x11);
      o[k++] = (u8)(0xC0 | ((d->reg & 7) << 3) | (sr & 7));
      return k;
    default:
      return 0;
  }
}

static u32 cprime_opt_encode_retarget(u8* o, const CprimeOptIns* d) {
  u32 k = 0;
  int nd = d->new_dest;
  if (nd < 0 || nd >= 16) return 0;
  if (d->mod == 3 && d->width >= 4
      && (d->op == 0x01 || d->op == 0x09 || d->op == 0x11
          || d->op == 0x19 || d->op == 0x21 || d->op == 0x29
          || d->op == 0x31)) {
    int src = d->reg;
    k = cprime_opt_put_rex(o, k, d->width == 8, src, 0, nd, 0);
    return cprime_opt_put_rr(o, k, d->op, src, nd);
  }
  if ((d->op == 0x89 || d->op == 0x8B) && d->mod == 3 && d->width == 8) {
    int src = d->op == 0x89 ? d->reg : d->rm;
    k = cprime_opt_put_rex(o, k, 1, d->op == 0x89 ? src : nd, 0,
                       d->op == 0x89 ? nd : src, 0);
    k = cprime_opt_put_rr(o, k, d->op, d->op == 0x89 ? src : nd,
                      d->op == 0x89 ? nd : src);
    return k;
  }
  if (d->op == 0x8D && d->hasmem && !d->hasindex && d->base >= 0
      && d->width == 8) {
    int base = d->base, disp = d->disp;
    o[k++] = (u8)(0x48 | (nd >= 8 ? 4 : 0) | (base >= 8 ? 1 : 0));
    o[k++] = 0x8D;
    int need_sib = (base & 7) == 4;
    int mod = (disp == 0 && (base & 7) != 5) ? 0
              : (disp >= -128 && disp <= 127) ? 1 : 2;
    o[k++] = (u8)((mod << 6) | ((nd & 7) << 3)
                  | (need_sib ? 4 : (base & 7)));
    if (need_sib) o[k++] = (u8)((4 << 3) | (base & 7));
    if (mod == 1) o[k++] = (u8)disp;
    else if (mod == 2) {
      u32 v = (u32)disp;
      o[k++] = (u8)v;
      o[k++] = (u8)(v >> 8);
      o[k++] = (u8)(v >> 16);
      o[k++] = (u8)(v >> 24);
    }
    return k;
  }
  return 0;
}

static u32 cprime_opt_put_base_disp(u8* o, u32 k, int regf, int base,
                                int disp) {
  int need_sib = (base & 7) == 4;
  int mod = (disp == 0 && (base & 7) != 5) ? 0
            : (disp >= -128 && disp <= 127) ? 1 : 2;
  o[k++] = (u8)((mod << 6) | ((regf & 7) << 3)
                | (need_sib ? 4 : (base & 7)));
  if (need_sib) o[k++] = (u8)((4 << 3) | (base & 7));
  if (mod == 1) o[k++] = (u8)disp;
  else if (mod == 2) {
    u32 v = (u32)disp;
    o[k++] = (u8)v;
    o[k++] = (u8)(v >> 8);
    o[k++] = (u8)(v >> 16);
    o[k++] = (u8)(v >> 24);
  }
  return k;
}

// Re-emit a memory operand with a different base register after a pure
// address copy has been forwarded into it.  Only the common scalar memory
// forms are accepted; anything else keeps the original sequence.
static u32 cprime_opt_encode_rebase(u8* o, const CprimeOptIns* d) {
  u32 k = 0;
  int base = d->new_base, reg = d->reg, w = d->width;
  if (base < 0 || base >= 16 || reg < 0 || reg >= 16) return 0;
  if (d->op == 0x0F) {
    if ((d->pfx & 2) && (d->op2 == 0x10 || d->op2 == 0x11)) {
      o[k++] = 0xF2;
      k = cprime_opt_put_rex(o, k, 0, reg, 0, base, 0);
      o[k++] = 0x0F;
      o[k++] = d->op2;
      return cprime_opt_put_base_disp(o, k, reg, base, d->disp);
    }
    if ((d->pfx & 4) && (d->op2 == 0x10 || d->op2 == 0x11)) {
      o[k++] = 0xF3;
      k = cprime_opt_put_rex(o, k, 0, reg, 0, base, 0);
      o[k++] = 0x0F;
      o[k++] = d->op2;
      return cprime_opt_put_base_disp(o, k, reg, base, d->disp);
    }
    if ((d->pfx & 4) && (d->op2 == 0x6F || d->op2 == 0x7F)) {
      o[k++] = 0xF3;
      k = cprime_opt_put_rex(o, k, 0, reg, 0, base, 0);
      o[k++] = 0x0F;
      o[k++] = d->op2;
      return cprime_opt_put_base_disp(o, k, reg, base, d->disp);
    }
    if (d->op2 == 0xB6 || d->op2 == 0xB7
        || d->op2 == 0xBE || d->op2 == 0xBF) {
      k = cprime_opt_put_rex(o, k, (d->rex & 8) ? 1 : 0, reg, 0, base,
                         d->op2 == 0xB6 || d->op2 == 0xBE);
      o[k++] = 0x0F;
      o[k++] = d->op2;
      return cprime_opt_put_base_disp(o, k, reg, base, d->disp);
    }
    return 0;
  }
  if (d->op == 0x89 || d->op == 0x8B || d->op == 0x88 || d->op == 0x8A) {
    int byteop = d->op == 0x88 || d->op == 0x8A;
    if (w == 2) o[k++] = 0x66;
    k = cprime_opt_put_rex(o, k, w == 8, reg, 0, base, byteop);
    o[k++] = d->op;
    return cprime_opt_put_base_disp(o, k, reg, base, d->disp);
  }
  if (d->op == 0x63) {
    k = cprime_opt_put_rex(o, k, 1, reg, 0, base, 0);
    o[k++] = 0x63;
    return cprime_opt_put_base_disp(o, k, reg, base, d->disp);
  }
  if (d->op == 0x8D) {
    k = cprime_opt_put_rex(o, k, 1, reg, 0, base, 0);
    o[k++] = 0x8D;
    return cprime_opt_put_base_disp(o, k, reg, base, d->disp);
  }
  return 0;
}

static u32 cprime_opt_encode_sse_arith_mem(u8* o, const CprimeOptIns* d) {
  u32 k = 0;
  if (d->op != 0x0F || d->base < 0 || d->base >= 16
      || d->reg < 0 || d->reg >= 16) return 0;
  if (d->pfx & 4) o[k++] = 0xF3;
  else if (d->pfx & 2) o[k++] = 0xF2;
  else return 0;
  k = cprime_opt_put_rex(o, k, 0, d->reg, 0, d->base, 0);
  o[k++] = 0x0F;
  o[k++] = d->op2;
  return cprime_opt_put_base_disp(o, k, d->reg, d->base, d->disp);
}

// Save/restore a nonvolatile register in the bottom of the frame at
// `[rsp + disp]`; outgoing stack arguments occupy the lower 32 bytes plus
// `out_args * 8`, so this area lies below every call's argument slots.
static u32 cprime_opt_encode_rsp_mov(u8* o, int store, int reg, i32 disp) {
  u32 k = 0;
  u8 rex = (u8)(0x48 | (reg >= 8 ? 4 : 0));
  o[k++] = rex;
  o[k++] = (u8)(store ? 0x89 : 0x8B);
  if (disp >= -128 && disp <= 127) {
    o[k++] = (u8)(0x44 | ((reg & 7) << 3));
    o[k++] = 0x24;
    o[k++] = (u8)disp;
  } else {
    o[k++] = (u8)(0x84 | ((reg & 7) << 3));
    o[k++] = 0x24;
    u32 v = (u32)disp;
    o[k++] = (u8)v;
    o[k++] = (u8)(v >> 8);
    o[k++] = (u8)(v >> 16);
    o[k++] = (u8)(v >> 24);
  }
  return k;
}

static u32 cprime_opt_encode_pushpop(u8* o, int push, int reg) {
  u32 k = 0;
  if (reg >= 8) o[k++] = 0x41;
  o[k++] = (u8)((push ? 0x50 : 0x58) + (reg & 7));
  return k;
}

static int cprime_opt_find_span(const CprimeOptIns* ins, u32 n, u32 rel) {
  u32 lo = 0, hi = n;
  while (lo < hi) {
    u32 mid = lo + (hi - lo) / 2;
    if (ins[mid].off + ins[mid].len <= rel) lo = mid + 1;
    else hi = mid;
  }
  if (lo < n && rel >= ins[lo].off && rel < ins[lo].off + ins[lo].len)
    return (int)lo;
  return -1;
}

static int cprime_opt_map_old(const CprimeOptIns* ins, u32 n, u64 start,
                          u64 old_end, u64 new_end, u64 old, u64* out) {
  if (old < start || old > old_end) return 0;
  if (old == old_end) { *out = new_end; return 1; }
  u64 rel = old - start;
  if (rel > 0xFFFFFFFFu) return 0;
  int i = cprime_opt_find_span(ins, n, (u32)rel);
  if (i < 0) return 0;
  const CprimeOptIns* d = &ins[i];
  if (rel == d->off) *out = start + d->label_off;
  else *out = start + d->new_off + (rel - d->off);
  return 1;
}

static int cprime_opt_slot_base(const CprimeOptIns* d) {
  if (!d->hasmem || d->hasindex || d->base < 0) return -1;
  if (d->base == X_LOC) return 0;
  if (d->base == X_BP) return 1;
  return -1;
}

static int cprime_opt_is_pop(const CprimeOptIns* d, int reg) {
  return d->op >= 0x58 && d->op <= 0x5F && d->reg == reg;
}

static int cprime_opt_slot_access(CprimeOptIns* d, CprimeOptSlot* s) {
  u8 k = d->kind;
  u8 w = d->width;
  if (s->bad) return 0;
  if (!w) { s->bad = 1; return 0; }
  if (k == CPRIME_MEMK_SSE_LOAD || k == CPRIME_MEMK_SSE_STORE) {
    if ((w != 4 && w != 8) || (s->width && (!s->xmm || s->width != w))) {
      s->bad = 1;
      return 0;
    }
    if (!s->width) { s->width = w; s->xmm = 1; }
    s->count++;
    if (k == CPRIME_MEMK_SSE_LOAD) s->has_read = 1;
    else s->has_write = 1;
    return 1;
  }
  if (s->xmm) { s->bad = 1; return 0; }

  int rd = 0, wr = 0;
  switch (k) {
    case CPRIME_MEMK_LOAD: case CPRIME_MEMK_LOAD_SXD:
    case CPRIME_MEMK_LOAD_SX8: case CPRIME_MEMK_LOAD_SX16:
    case CPRIME_MEMK_LOAD_ZX8: case CPRIME_MEMK_LOAD_ZX16:
      rd = 1; break;
    case CPRIME_MEMK_STORE: case CPRIME_MEMK_STORE_IMM:
      wr = 1; break;
    case CPRIME_MEMK_INCDEC: case CPRIME_MEMK_XCHG:
      rd = 1; wr = 1; break;
    default:
      s->bad = 1; return 0;
  }

  if (!s->width) s->width = w;
  int match = w == s->width;
  // The prologue spills every incoming parameter as a full qword even when
  // the source type is narrower, and x_mov_mi32 writes a sign-extended qword
  // constant.  Both are exact full-register stores after promotion.
  if ((k == CPRIME_MEMK_STORE || k == CPRIME_MEMK_STORE_IMM) && w == 8) match = 1;
  if (!match) { s->bad = 1; return 0; }
  if (k == CPRIME_MEMK_LOAD_SXD && s->width != 4) { s->bad = 1; return 0; }
  if ((k == CPRIME_MEMK_LOAD_SX8 || k == CPRIME_MEMK_LOAD_ZX8) && s->width != 1) {
    s->bad = 1; return 0;
  }
  if ((k == CPRIME_MEMK_LOAD_SX16 || k == CPRIME_MEMK_LOAD_ZX16) && s->width != 2) {
    s->bad = 1; return 0;
  }

  s->count++;
  if (rd) s->has_read = 1;
  if (wr) s->has_write = 1;
  return 1;
}

static int cprime_opt_find_exact(const CprimeOptIns* ins, u32 n, u32 off);

static void cprime_opt_rw_read(u32* reads, int reg) {
  if (reg >= 0 && reg < 16) *reads |= 1u << reg;
}

static void cprime_opt_rw_write(u32* full, u32* any, int reg, int width) {
  if (reg < 0 || reg >= 16) return;
  *any |= 1u << reg;
  if (width >= 4) *full |= 1u << reg;
}

// Read/full-write masks for the emitter's integer and SSE subset.  Unknown
// forms are barriers (all registers conservatively read), so the dead-write
// pass can never cross a construct it does not understand.
static void cprime_opt_rw(const CprimeOptIns* d, u32* reads, u32* wfull, u32* wany) {
  u32 rd = 0, wf = 0, wa = 0;
  if (d->base >= 0) cprime_opt_rw_read(&rd, d->base);
  if (d->index >= 0) cprime_opt_rw_read(&rd, d->index);
  u8 op = d->op, op2 = d->op2;
  int width = d->width;

  if (d->pfx & 8) { *reads = 0xFFFFu; *wfull = *wany = 0; return; }
  if (op == 0x0F) {
    if (op2 >= 0x80 && op2 <= 0x8F) { rd = 0xFFFFu; }
    else if (op2 >= 0x90 && op2 <= 0x9F) {
      if (d->mod == 3) cprime_opt_rw_write(&wf, &wa, d->rm, 1);
    } else if (op2 >= 0xC8 && op2 <= 0xCF) {
      cprime_opt_rw_read(&rd, d->reg);
      cprime_opt_rw_write(&wf, &wa, d->reg, width);
    } else if (op2 == 0xAF) {
      if (d->mod == 3) cprime_opt_rw_read(&rd, d->rm);
      cprime_opt_rw_read(&rd, d->reg);
      cprime_opt_rw_write(&wf, &wa, d->reg, width);
    } else if (op2 == 0xB6 || op2 == 0xB7 || op2 == 0xBE || op2 == 0xBF
               || op2 == 0xBC || op2 == 0xBD) {
      if (d->mod == 3) cprime_opt_rw_read(&rd, d->rm);
      cprime_opt_rw_write(&wf, &wa, d->reg, (d->rex & 8) ? 8 : 4);
    } else if (op2 == 0x2A) {
      if (d->mod == 3) cprime_opt_rw_read(&rd, d->rm);
    } else if (op2 == 0x2C) {
      cprime_opt_rw_write(&wf, &wa, d->reg, (d->rex & 8) ? 8 : 4);
    } else if (op2 == 0x6E) {
      if (d->mod == 3) cprime_opt_rw_read(&rd, d->rm);
    } else if (op2 == 0x7E) {
      if ((d->pfx & 1) && d->mod == 3)
        cprime_opt_rw_write(&wf, &wa, d->rm, (d->rex & 8) ? 8 : 4);
    } else if (op2 == 0xC4) {
      if (d->mod == 3) cprime_opt_rw_read(&rd, d->rm);
    } else if (op2 == 0xAE || op2 == 0x1F) {
      /* no GPR result */
    } else if (op2 == 0x10 || op2 == 0x11 || op2 == 0x28
               || op2 == 0x29 || op2 == 0x2E || op2 == 0x2F
               || op2 == 0x57 || op2 == 0x58 || op2 == 0x59
               || op2 == 0x5A || op2 == 0x5C || op2 == 0x5E
               || op2 == 0x60 || op2 == 0x61 || op2 == 0x67
               || op2 == 0x68 || op2 == 0x69 || op2 == 0x6B
               || op2 == 0x6C || op2 == 0x6F || op2 == 0x70
               || op2 == 0x71 || op2 == 0x72 || op2 == 0x73
               || op2 == 0x7F || op2 == 0xC6
               || op2 == 0xD6 || op2 == 0xE5 || op2 == 0xEF
               || op2 == 0xF5 || op2 == 0xF9 || op2 == 0xFA
               || op2 == 0xFD || op2 == 0xFE) {
      /* SSE destination is XMM, not a GPR. */
    } else {
      rd = 0xFFFFu;
    }
    *reads = rd; *wfull = wf; *wany = wa;
    return;
  }

  if (op == 0xE8 || op == 0xE9 || op == 0xEB
      || (op >= 0x70 && op <= 0x7F) || op == 0xC3 || op == 0xC2
      || (op >= 0x50 && op <= 0x5F) || op == 0xC9) {
    *reads = 0xFFFFu; *wfull = *wany = 0; return;
  }
  if (op == 0x89 || op == 0x8B || op == 0x88 || op == 0x8A) {
    int movw = (op == 0x88 || op == 0x8A) ? 1 : width;
    if (op == 0x89 || op == 0x88) {
      cprime_opt_rw_read(&rd, d->reg);
      if (d->mod == 3) cprime_opt_rw_write(&wf, &wa, d->rm, movw);
    } else {
      if (d->mod == 3) cprime_opt_rw_read(&rd, d->rm);
      cprime_opt_rw_write(&wf, &wa, d->reg, movw);
    }
  } else if (op == 0x8D) {
    cprime_opt_rw_write(&wf, &wa, d->reg, width);
  } else if (op == 0x63) {
    if (d->mod == 3) cprime_opt_rw_read(&rd, d->rm);
    cprime_opt_rw_write(&wf, &wa, d->reg, 8);
  } else if (op >= 0xB0 && op <= 0xBF) {
    cprime_opt_rw_write(&wf, &wa, d->reg, op < 0xB8 ? 1 : width);
  } else if (op == 0xC7) {
    if (d->mod == 3) cprime_opt_rw_write(&wf, &wa, d->rm, width);
  } else if (op == 0xC6) {
    if (d->mod == 3) cprime_opt_rw_write(&wf, &wa, d->rm, 1);
  } else if ((op <= 0x3B && (op & 7) <= 3) || op == 0x84 || op == 0x85) {
    if (op == 0x84 || op == 0x85) {
      cprime_opt_rw_read(&rd, d->reg);
      if (d->mod == 3) cprime_opt_rw_read(&rd, d->rm);
    } else {
      int dst_is_rm = (op & 1) ? (op & 7) == 1 || (op & 7) == 0
                               : (op & 7) == 0;
      int is_byte = (op & 1) == 0;
      int cmp = (op & 0xFC) == 0x38;
      if (dst_is_rm) {
        cprime_opt_rw_read(&rd, d->reg);
        if (d->mod == 3) {
          cprime_opt_rw_read(&rd, d->rm);
          if (!cmp) cprime_opt_rw_write(&wf, &wa, d->rm, is_byte ? 1 : width);
        }
      } else {
        cprime_opt_rw_read(&rd, d->reg);
        if (d->mod == 3) cprime_opt_rw_read(&rd, d->rm);
        if (!cmp) {
          /* The reg-destination forms write the reg field. */
          cprime_opt_rw_write(&wf, &wa, d->reg, is_byte ? 1 : width);
        }
      }
    }
  } else if (op == 0x86 || op == 0x87) {
    if (d->mod == 3) {
      cprime_opt_rw_read(&rd, d->reg);
      cprime_opt_rw_read(&rd, d->rm);
      cprime_opt_rw_write(&wf, &wa, d->reg, op == 0x86 ? 1 : width);
      cprime_opt_rw_write(&wf, &wa, d->rm, op == 0x86 ? 1 : width);
    } else {
      cprime_opt_rw_read(&rd, d->reg);
    }
  } else if (op == 0x69 || op == 0x6B) {
    if (d->mod == 3) cprime_opt_rw_read(&rd, d->rm);
    cprime_opt_rw_write(&wf, &wa, d->reg, width);
  } else if (op == 0x80 || op == 0x81 || op == 0x83) {
    int ext = d->reg & 7;
    if (d->mod == 3) {
      cprime_opt_rw_read(&rd, d->rm);
      if (ext != 7)
        cprime_opt_rw_write(&wf, &wa, d->rm, op == 0x80 ? 1 : width);
    }
  } else if (op == 0xC0 || op == 0xC1 || op == 0xD1 || op == 0xD3) {
    if (d->mod == 3) {
      cprime_opt_rw_read(&rd, d->rm);
      cprime_opt_rw_write(&wf, &wa, d->rm, op == 0xC0 ? 1 : width);
    }
    if (op == 0xD3) cprime_opt_rw_read(&rd, X_CX);
  } else if (op == 0xF6 || op == 0xF7) {
    int ext = d->reg & 7;
    if (d->mod == 3) cprime_opt_rw_read(&rd, d->rm);
    if (ext == 0 || ext == 1) {
      if (op == 0xF7) cprime_opt_rw_read(&rd, X_AX);
    } else if (ext == 6 || ext == 7 || ext == 4 || ext == 5) {
      cprime_opt_rw_read(&rd, X_AX);
      if (ext == 6 || ext == 7) cprime_opt_rw_read(&rd, X_DX);
      cprime_opt_rw_write(&wf, &wa, X_AX, 8);
      cprime_opt_rw_write(&wf, &wa, X_DX, 8);
    } else if (d->mod == 3) {
      cprime_opt_rw_write(&wf, &wa, d->rm, op == 0xF6 ? 1 : width);
    }
  } else if (op == 0xFE || op == 0xFF) {
    int ext = d->reg & 7;
    if (ext == 2 || ext == 3 || ext == 4 || ext == 5 || ext == 6) {
      rd = 0xFFFFu;
    } else if (d->mod == 3) {
      cprime_opt_rw_read(&rd, d->rm);
      cprime_opt_rw_write(&wf, &wa, d->rm, op == 0xFE ? 1 : width);
    }
  } else if (op == 0x99) {
    cprime_opt_rw_read(&rd, X_AX);
    cprime_opt_rw_write(&wf, &wa, X_DX, 8);
  } else if (op == 0x90) {
    /* nop */
  } else {
    rd = 0xFFFFu;
  }
  *reads = rd; *wfull = wf; *wany = wa;
}

static int cprime_opt_pure_dest(const CprimeOptIns* d, int* dest) {
  if (d->pfx & 8) return 0;
  if (d->new_dest != 0xFF) {
    *dest = d->new_dest;
    return 1;
  }
  if ((d->op == 0x89 || d->op == 0x8B) && d->mod == 3) {
    *dest = d->op == 0x89 ? d->rm : d->reg;
    return *dest != X_SP && *dest != X_BP && *dest != X_LOC;
  }
  if (d->op == 0x8D && d->hasmem && !d->hasindex && d->base >= 0) {
    *dest = d->reg;
    return *dest != X_SP && *dest != X_BP && *dest != X_LOC;
  }
  if (d->op >= 0xB8 && d->op <= 0xBF) {
    *dest = d->reg;
    return *dest != X_SP && *dest != X_BP && *dest != X_LOC;
  }
  if (d->op == 0xC7 && d->mod == 3) {
    *dest = d->rm;
    return *dest != X_SP && *dest != X_BP && *dest != X_LOC;
  }
  if (d->op == 0x63 && d->mod == 3) {
    *dest = d->reg;
    return *dest != X_SP && *dest != X_BP && *dest != X_LOC;
  }
  if (d->op == 0x0F && d->mod == 3
      && (d->op2 == 0xB6 || d->op2 == 0xB7
          || d->op2 == 0xBE || d->op2 == 0xBF)) {
    *dest = d->reg;
    return *dest != X_SP && *dest != X_BP && *dest != X_LOC;
  }
  return 0;
}

static int cprime_opt_slot_pure(const CprimeOptIns* d, const CprimeOptSlot* s,
                            int* dest) {
  if (!s || s->reg == 0xFF || s->reg == 0xFE || s->xmm) return 0;
  u8 k = d->kind;
  int out = -1;
  if (k == CPRIME_MEMK_LOAD || k == CPRIME_MEMK_LOAD_SXD
      || k == CPRIME_MEMK_LOAD_SX8 || k == CPRIME_MEMK_LOAD_SX16
      || k == CPRIME_MEMK_LOAD_ZX8 || k == CPRIME_MEMK_LOAD_ZX16) {
    out = d->reg;
  } else if (k == CPRIME_MEMK_STORE || k == CPRIME_MEMK_STORE_IMM) {
    out = s->reg;
  } else {
    return 0;
  }
  if (out < 0 || out >= 16 || out == X_SP || out == X_BP || out == X_LOC)
    return 0;
  *dest = out;
  return 1;
}

static void cprime_opt_rw_rewritten(const CprimeOptIns* d, const CprimeOptSlot* s,
                                u32* reads, u32* wfull, u32* wany) {
  cprime_opt_rw(d, reads, wfull, wany);
  if (d->new_base != 0xFF) cprime_opt_rw_read(reads, d->new_base);
  if (d->new_dest != 0xFF) {
    int old = -1;
    int alu_rm = 0;
    if (d->op == 0x89 && d->mod == 3) old = d->rm;
    else if ((d->op == 0x8B && d->mod == 3) || d->op == 0x8D) old = d->reg;
    else if (d->mod == 3
             && (d->op == 0x01 || d->op == 0x09 || d->op == 0x11
                 || d->op == 0x19 || d->op == 0x21 || d->op == 0x29
                 || d->op == 0x31)) {
      old = d->rm;
      alu_rm = 1;
    }
    if (old >= 0 && old < 16) {
      *wfull &= ~(1u << old);
      *wany &= ~(1u << old);
      if (alu_rm) *reads &= ~(1u << old);
    }
    if (alu_rm) cprime_opt_rw_read(reads, d->new_dest);
    cprime_opt_rw_write(wfull, wany, d->new_dest, 8);
  }
  if (!s || s->reg == 0xFF || s->reg == 0xFE || s->xmm) return;
  int sr = s->reg;
  u8 k = d->kind;
  int width = d->width;
  if (k == CPRIME_MEMK_LOAD || k == CPRIME_MEMK_LOAD_SXD
      || k == CPRIME_MEMK_LOAD_SX8 || k == CPRIME_MEMK_LOAD_SX16
      || k == CPRIME_MEMK_LOAD_ZX8 || k == CPRIME_MEMK_LOAD_ZX16) {
    cprime_opt_rw_read(reads, sr);
  } else if (k == CPRIME_MEMK_STORE || k == CPRIME_MEMK_STORE_IMM) {
    cprime_opt_rw_write(wfull, wany, sr, width);
  } else if (k == CPRIME_MEMK_INCDEC || k == CPRIME_MEMK_XCHG) {
    cprime_opt_rw_read(reads, sr);
    cprime_opt_rw_write(wfull, wany, sr, width);
  }
}

// Bounded backward liveness over the emitter's direct CFG.  Branches are
// transfers, not register reads; calls and unknown instructions retain
// cprime_opt_rw's conservative read-all barrier.
static int cprime_opt_compute_live(const CprimeOptIns* ins, u32 n) {
  for (u32 i = 0; i <= n; i++) cprime_opt_live[i] = 0;
  for (u32 pass = 0; pass < 32; pass++) {
    int changed = 0;
    for (u32 q = n; q; q--) {
      u32 i = q - 1;
      const CprimeOptIns* d = &ins[i];
      u16 out = 0;
      if (d->branch) {
        if (d->target_idx < 0 || (u32)d->target_idx > n) return 0;
        out |= cprime_opt_live[d->target_idx];
        if (d->op != 0xE9 && d->op != 0xEB) out |= cprime_opt_live[i + 1];
      } else if (d->op != 0xC3 && d->op != 0xC2) {
        out = cprime_opt_live[i + 1];
      }
      u16 in = out;
      if (!d->drop) {
        u16 rd = 0, wf = 0;
        if (d->branch) {
          // Flags are not part of the integer register set.
        } else if (d->op == 0xC3 || d->op == 0xC2) {
          rd = (u16)(1u << X_AX);
        } else {
          const CprimeOptSlot* s = d->slot >= 0 ? &cprime_opt_slots[d->slot] : 0;
          u32 r = 0, full = 0, any = 0;
          cprime_opt_rw_rewritten(d, s, &r, &full, &any);
          rd = (u16)r;
          wf = (u16)full;
        }
        in = (u16)(rd | (out & (u16)~wf));
      }
      if (cprime_opt_live[i] != in) {
        cprime_opt_live[i] = in;
        changed = 1;
      }
    }
    if (!changed) return 1;
  }
  return 0;
}

static int cprime_opt_copy_parts(const CprimeOptIns* d, const CprimeOptSlot* s,
                             int* dst, int* src) {
  if (s && s->reg != 0xFF && s->reg != 0xFE && !s->xmm) {
    if (d->kind == CPRIME_MEMK_STORE && d->width == 8) {
      *dst = s->reg;
      *src = d->reg;
      return 1;
    }
    if (d->kind == CPRIME_MEMK_LOAD && d->width == 8) {
      *dst = d->reg;
      *src = s->reg;
      return 1;
    }
    return 0;
  }
  if (!(d->pfx & 8) && d->mod == 3 && d->width == 8
      && (d->op == 0x89 || d->op == 0x8B)) {
    if (d->op == 0x89) {
      *dst = d->rm;
      *src = d->reg;
    } else {
      *dst = d->reg;
      *src = d->rm;
    }
    return 1;
  }
  return 0;
}

static int cprime_opt_frame_mem(const CprimeOptIns* d, int* base, int* disp) {
  if (d->slot >= 0 || !d->hasmem || d->hasindex || d->base < 0
      || d->disp >= 0) return 0;
  if (d->base != X_BP && d->base != X_LOC) return 0;
  *base = d->base;
  *disp = d->disp;
  return 1;
}

static int cprime_opt_pair_store(const CprimeOptIns* d, int* base, int* disp,
                             int* reg, int* xmm) {
  if (!cprime_opt_frame_mem(d, base, disp)) return 0;
  if (d->kind == CPRIME_MEMK_SSE_STORE && d->width == 8) {
    *reg = d->reg;
    *xmm = 1;
    return 1;
  }
  if (d->kind == CPRIME_MEMK_STORE && d->width == 8
      && (d->op == 0x89 || d->op == 0x8B)) {
    *reg = d->reg;
    *xmm = 0;
    return 1;
  }
  return 0;
}

static int cprime_opt_pair_load(const CprimeOptIns* d, int* base, int* disp,
                            int* reg, int* xmm) {
  if (!cprime_opt_frame_mem(d, base, disp)) return 0;
  if (d->kind == CPRIME_MEMK_SSE_LOAD && d->width == 8) {
    *reg = d->reg;
    *xmm = 1;
    return 1;
  }
  if (d->kind == CPRIME_MEMK_LOAD && d->width == 8) {
    *reg = d->reg;
    *xmm = 0;
    return 1;
  }
  return 0;
}

static int cprime_opt_control_barrier(const CprimeOptIns* d) {
  if (d->op == 0xE8 || d->op == 0xE9 || d->op == 0xEB
      || (d->op >= 0x70 && d->op <= 0x7F)
      || (d->op == 0x0F && d->op2 >= 0x80 && d->op2 <= 0x8F)
      || d->op == 0xC2 || d->op == 0xC3
      || (d->op >= 0x50 && d->op <= 0x5F)) return 1;
  if (d->op == 0xFF) {
    int ext = d->reg & 7;
    if (ext >= 2 && ext <= 5) return 1;
  }
  return 0;
}

static int cprime_opt_touches_xmm(const CprimeOptIns* d) {
  if (d->op != 0x0F) return 0;
  u8 op2 = d->op2;
  if (op2 == 0xAF || op2 == 0xB0 || op2 == 0xB1
      || op2 == 0xB6 || op2 == 0xB7 || op2 == 0xBC || op2 == 0xBD
      || op2 == 0xBE || op2 == 0xBF || op2 == 0xC1
      || (op2 >= 0x90 && op2 <= 0x9F)
      || (op2 >= 0xC8 && op2 <= 0xCF)
      || op2 == 0x1F || op2 == 0xAE) return 0;
  return 1;
}

static int cprime_opt_x64_rewrite(CprimeObj* o, CprimeFnState* f, u32 rel_start,
                              u32 sym_start, u64 old_end) {
  if (!o || !f || !f->arena || old_end <= f->start) return 0;
  u64 start = f->start;
  u64 bytes64 = old_end - start;
  if (bytes64 > CPRIME_OPT_MAX_BYTES) return 0;
  u32 bytes = (u32)bytes64;
  CprimeBuf* b = &o->sec[CPRIME_SEC_TEXT];
  if (!b->p || old_end > b->n) return 0;

  // A nested function emitted inside this range has its own labels and
  // relocations; leave the enclosing body alone rather than treating it as
  // ordinary instruction bytes.
  for (u32 i = sym_start; i < o->nsyms; i++) {
    CprimeOutSym* sy = o->syms[i];
    if (sy && sy->defined && sy->is_func && sy->section == CPRIME_SEC_TEXT
        && sy->offset > start && sy->offset < old_end) return 0;
  }

  u32 n = 0, used = 0, pos = 0;
  int calls = 0;
  while (pos < bytes) {
    if (n >= CPRIME_OPT_MAX_INSNS) return 0;
    CprimeOptIns* d = &cprime_opt_ins[n];
    d->off = pos;
    d->len = 0;
    if (!cprime_opt_decode(b->p + start + pos, bytes - pos, d, &used)) return 0;
    if (!d->len || pos + d->len > bytes) return 0;
    if (d->op == 0xE8
        || (d->op == 0xFF && (d->reg & 7) == 2)) calls = 1;
    if (d->op == 0xFF && (d->reg & 7) == 4) return 0;
    pos += d->len;
    n++;
  }
  if (!n || pos != bytes) return 0;

  // Mark branches whose placeholders belong to the emitter's named-label
  // fixup list.  Those displacements are patched after this pass by
  // x_finish_jumps; every other relative branch is patched below.
  for (u32 i = 0; i < f->njumps; i++) {
    if (f->jumps[i].label == 0xFFFFFFFFu || !f->jumps[i].at) continue;
    if (f->jumps[i].at < start || f->jumps[i].at >= old_end) return 0;
    int ix = cprime_opt_find_span(cprime_opt_ins, n,
                              (u32)(f->jumps[i].at - start));
    if (ix < 0 || !cprime_opt_ins[ix].branch) return 0;
    cprime_opt_ins[ix].fs_jump = 1;
    u32 lb = f->jumps[i].label;
    if (lb < f->label_cap && f->label_def[lb]
        && f->label_at[lb] >= start && f->label_at[lb] <= old_end) {
      u32 to = (u32)(f->label_at[lb] - start);
      cprime_opt_ins[ix].target_off = to;
      int ti = cprime_opt_find_exact(cprime_opt_ins, n, to);
      cprime_opt_ins[ix].target_idx = ti >= 0 ? ti : ((u64)to == bytes ? (i32)n : -1);
    }
  }
  for (u32 i = 0; i < n; i++) cprime_opt_target[i] = 0;
  for (u32 i = 0; i < f->nlabels; i++) {
    if (!f->label_def[i] || f->label_at[i] < start
        || f->label_at[i] > old_end) continue;
    int ix = cprime_opt_find_exact(cprime_opt_ins, n,
                               (u32)(f->label_at[i] - start));
    if (ix >= 0) cprime_opt_target[ix] = 1;
  }
  for (u32 i = 0; i < n; i++) {
    CprimeOptIns* d = &cprime_opt_ins[i];
    if (!d->branch || d->fs_jump) continue;
    u32 at = d->off + d->len - d->branch;
    i64 delta = cprime_opt_rd_disp(b->p + start + at, d->branch);
    i64 target = (i64)d->off + d->len + delta;
    if (target < 0 || (u64)target > bytes) continue;
    d->target_off = (u32)target;
    int ix = cprime_opt_find_exact(cprime_opt_ins, n, (u32)target);
    d->target_idx = ix >= 0 ? ix : ((u64)target == bytes ? (i32)n : -1);
    if (ix >= 0) cprime_opt_target[ix] = 1;
  }

  u32 ns = 0;
  for (u32 i = 0; i < f->nopt_locals; i++) {
    CprimeFnLocal* l = &f->opt_locals[i];
    if (!l->width || l->disp >= 0) continue;
    if (ns >= CPRIME_OPT_MAX_SLOTS) return 0;
    CprimeOptSlot* s = &cprime_opt_slots[ns++];
    s->disp = l->disp;
    s->count = 0;
    s->base_kind = 0;
    s->width = l->width;
    s->alloc = (u8)(l->size ? l->size : 1);
    s->used = 0;
    s->bad = 0;
    s->has_read = 0;
    s->has_write = 0;
    s->xmm = 0;
    s->local = 1;
    s->reg = 0xFF;
  }

  int rbp_escape = 0;
  for (u32 i = 0; i < n; i++) {
    CprimeOptIns* d = &cprime_opt_ins[i];
    int bk = cprime_opt_slot_base(d);
    if (bk < 0) continue;
    if (d->disp >= 0) continue;

    if (d->kind == CPRIME_MEMK_LEA) continue;
    int si = -1;
    for (u32 j = 0; j < ns; j++) {
      CprimeOptSlot* s = &cprime_opt_slots[j];
      if (s->base_kind == (u8)bk && s->disp == d->disp) {
        si = (int)j;
        break;
      }
    }
    if (si < 0) {
      if (ns >= CPRIME_OPT_MAX_SLOTS) return 0;
      si = (int)ns++;
      CprimeOptSlot* s = &cprime_opt_slots[si];
      s->disp = d->disp;
      s->count = 0;
      s->base_kind = (u8)bk;
      s->width = 0;
      s->alloc = 1;
      s->used = 0;
      s->bad = 0;
      s->has_read = 0;
      s->has_write = 0;
      s->xmm = 0;
      s->local = 0;
      s->reg = 0xFF;
    }
    if (cprime_opt_slot_access(d, &cprime_opt_slots[si]))
      d->slot = (short)si;
    else
      d->slot = -1;
  }

  // Resolve escaping addresses after every slot has been discovered.  R15
  // locals carry exact frame extents, so an address inside a record disables
  // only slots in that record.  The compiler's RBP temporary bank is addressed
  // through a single bank in several compound and aggregate paths; keep the
  // conservative sign-region escape there, as CPrime's pass does.
  int r15_fallback = 0;
  for (u32 i = 0; i < n; i++) {
    CprimeOptIns* d = &cprime_opt_ins[i];
    int bk = cprime_opt_slot_base(d);
    if (bk < 0 || d->kind != CPRIME_MEMK_LEA || d->disp >= 0) continue;
    if (bk == 0) {
      int found = 0;
      for (u32 q = 0; q < f->nopt_locals; q++) {
        CprimeFnLocal* l = &f->opt_locals[q];
        if (!l->size || d->disp < l->disp
            || d->disp >= l->disp + (i32)l->size) continue;
        found = 1;
        for (u32 j = 0; j < ns; j++) {
          CprimeOptSlot* s = &cprime_opt_slots[j];
          if (s->base_kind == 0 && s->disp >= l->disp
              && s->disp < l->disp + (i32)l->size) s->bad = 1;
        }
        break;
      }
      if (!found) r15_fallback = 1;
    } else {
      u64 a = start + d->off;
      if (!(f->r15_at && f->r15_at >= a && f->r15_at < a + d->len)
          && d->disp < 0) rbp_escape = 1;
    }
  }
  if (rbp_escape) {
    for (u32 i = 0; i < ns; i++)
      if (cprime_opt_slots[i].base_kind == 1) cprime_opt_slots[i].bad = 1;
  }
  if (r15_fallback) {
    for (u32 i = 0; i < ns; i++)
      if (cprime_opt_slots[i].base_kind == 0) cprime_opt_slots[i].bad = 1;
  }

  // A non-escaped slot that is only written is dead.  The common member
  // prologue spill of `this` is exactly this shape once the body keeps `this`
  // in RBX, and unused scalar parameters have the same shape.
  for (u32 i = 0; i < ns; i++) {
    CprimeOptSlot* s = &cprime_opt_slots[i];
    if (!s->bad && s->has_write && !s->has_read && s->count) s->reg = 0xFE;
  }
  for (u32 i = 0; i < n; i++) {
    CprimeOptIns* d = &cprime_opt_ins[i];
    if (d->slot >= 0 && cprime_opt_slots[d->slot].reg == 0xFE) d->drop = 1;
  }

  static const u8 volatile_order[6] = {
    X_8, X_9, X_10, X_11, X_CX, X_DX
  };
  // The direct emitter already uses RDI (array init), R13 (RTTI adjustment)
  // and R14 (compound-assignment address) as transient scratch without
  // preserving them.  A call-crossing promotion may therefore use only the
  // nonvolatile registers cprime itself never clobbers: RSI, R12 and RBX.
  // Call-free bodies may also use the remaining three because this pass saves
  // and restores every nonvolatile register it names.
  static const u8 nonvolatile_order[6] = {
    X_SI, X_12, X_BX, X_DI, X_13, X_14
  };
  u32 nv_n = calls ? 3u : 6u;
  u8 save_regs[6];
  u32 nsave = 0;
  int promoted = 0, dropped = 0;
  for (u32 i = 0; i < n; i++)
    if (cprime_opt_ins[i].drop) { dropped = 1; break; }

  if (!calls) {
    for (u32 r = 0; r < 6; r++) {
      int reg = volatile_order[r];
      if (used & (1u << reg)) continue;
      int best = -1;
      for (u32 j = 0; j < ns; j++) {
        CprimeOptSlot* s = &cprime_opt_slots[j];
        if (s->bad || s->xmm || s->used || s->reg != 0xFF || !s->has_read
            || s->count < 2) continue;
        if (best < 0 || s->count > cprime_opt_slots[best].count) best = (int)j;
      }
      if (best < 0) break;
      cprime_opt_slots[best].reg = (u8)reg;
      cprime_opt_slots[best].used = 1;
      promoted = 1;
    }
  }

  // A call-free body can save a nonvolatile register with one push/pop pair
  // once its frame is gone, so even a two-access slot can pay for itself.
  // A frame-using body keeps the higher threshold and those marginal choices
  // are rolled back below.
  u32 nv_min = calls ? 4u : 2u;
  for (u32 r = 0; r < nv_n; r++) {
    int reg = nonvolatile_order[r];
    if (used & (1u << reg)) continue;
    int best = -1;
    for (u32 j = 0; j < ns; j++) {
      CprimeOptSlot* s = &cprime_opt_slots[j];
      if (s->bad || s->xmm || s->used || s->reg != 0xFF || !s->has_read
          || s->count < nv_min) continue;
      if (best < 0 || s->count > cprime_opt_slots[best].count) best = (int)j;
    }
    if (best < 0) break;
    cprime_opt_slots[best].reg = (u8)reg;
    cprime_opt_slots[best].used = 1;
    promoted = 1;
  }

  if (!calls) {
    static const u8 xmm_order[2] = { 4, 5 };
    for (u32 r = 0; r < 2; r++) {
      int reg = xmm_order[r];
      if (used & (1u << (16 + reg))) continue;
      int best = -1;
      for (u32 j = 0; j < ns; j++) {
        CprimeOptSlot* s = &cprime_opt_slots[j];
        if (s->bad || !s->xmm || s->used || s->reg != 0xFF
            || !s->has_read || s->count < 2) continue;
        if (best < 0 || s->count > cprime_opt_slots[best].count) best = (int)j;
      }
      if (best < 0) break;
      cprime_opt_slots[best].reg = (u8)reg;
      cprime_opt_slots[best].used = 1;
      promoted = 1;
    }
  }

  int r15_ix = -1;
  for (u32 i = 0; i < n; i++) {
    CprimeOptIns* d = &cprime_opt_ins[i];
    u64 a = start + d->off;
    if (f->r15_at && f->r15_at >= a && f->r15_at < a + d->len) r15_ix = (int)i;
  }
  // Decide frame elimination and roll back marginal nonvolatile choices before
  // any forwarding pass drops or rebases an instruction that names a slot
  // register.  Otherwise a later rollback leaves half of a slot's accesses in
  // different homes.
  int frameless = !calls && r15_ix >= 0;
  if (frameless) {
    for (u32 i = (u32)r15_ix + 1; i < n; i++) {
      CprimeOptIns* d = &cprime_opt_ins[i];
      if (d->drop) continue;
      if (d->slot >= 0 && cprime_opt_slots[d->slot].reg != 0xFF) continue;
      if (d->hasmem && (d->base == X_BP || d->base == X_LOC
                        || d->base == X_SP)) {
        frameless = 0;
        break;
      }
    }
  }
  if (!frameless && !calls) {
    for (u32 i = 0; i < ns; i++) {
      CprimeOptSlot* s = &cprime_opt_slots[i];
      if (s->reg == 0xFF || s->reg == 0xFE || s->count >= 4) continue;
      int nv = 0;
      for (u32 q = 0; q < nv_n; q++)
        if (nonvolatile_order[q] == s->reg) { nv = 1; break; }
      if (nv) { s->reg = 0xFF; s->used = 0; }
    }
  }

  // A frameless member whose only RBX use is `this` need not save RBX at all.
  // Use RCX directly while it remains untouched, or another unused volatile
  // register, and re-encode every RBX-based memory operand.
  if (frameless && f->saved_rbx) {
    int setup = -1;
    for (u32 i = 0; i < n; i++) {
      CprimeOptIns* d = &cprime_opt_ins[i];
      if (!d->drop && d->op == 0x89 && d->mod == 3 && d->width == 8
          && d->rm == X_BX && d->reg == X_CX) {
        setup = (int)i;
        break;
      }
    }
    if (setup >= 0) {
      int ok = 1, can_rcx = 1;
      for (u32 i = 0; i < n; i++) {
        CprimeOptIns* d = &cprime_opt_ins[i];
        if (d->drop || (int)i == setup) continue;
        if (d->op == 0x53 || d->op == 0x5B) continue;
        if (d->op >= 0x50 && d->op <= 0x5F) { ok = 0; break; }
        CprimeOptSlot* ds = d->slot >= 0 ? &cprime_opt_slots[d->slot] : 0;
        u32 rd = 0, wf = 0, wa = 0;
        cprime_opt_rw_rewritten(d, ds, &rd, &wf, &wa);
        if (wa & (1u << X_CX)) can_rcx = 0;
        if (d->hasmem && d->base == X_BX && !d->hasindex) {
          if (d->slot >= 0 || d->new_base != 0xFF || d->mem_absorb) {
            ok = 0;
            break;
          }
          CprimeOptIns td = *d;
          td.base = -1;
          u32 drd = 0, dwf = 0, dwa = 0;
          cprime_opt_rw(&td, &drd, &dwf, &dwa);
          if ((drd | dwa) & (1u << X_BX)) { ok = 0; break; }
          continue;
        }
        if ((rd | wa) & (1u << X_BX)) { ok = 0; break; }
      }
      if (ok) {
        int tr = -1;
        if (can_rcx) tr = X_CX;
        else {
          static const u8 vpool[5] = { X_DX, X_8, X_9, X_10, X_11 };
          for (u32 q = 0; q < 5; q++) {
            int r = vpool[q];
            if (used & (1u << r)) continue;
            int taken = 0;
            for (u32 j = 0; j < ns; j++)
              if (cprime_opt_slots[j].reg == (u8)r) { taken = 1; break; }
            if (!taken) { tr = r; break; }
          }
        }
        if (tr >= 0) {
          int enc_ok = 1;
          if (tr != X_CX) {
            CprimeOptIns ts = cprime_opt_ins[setup];
            ts.new_dest = (u8)tr;
            u32 nl = cprime_opt_encode_retarget(cprime_opt_tmp, &ts);
            if (!nl || nl > cprime_opt_ins[setup].len) enc_ok = 0;
          }
          if (enc_ok) {
            for (u32 i = 0; i < n; i++) {
              CprimeOptIns* d = &cprime_opt_ins[i];
              if (d->drop || (int)i == setup || !d->hasmem
                  || d->base != X_BX || d->hasindex) continue;
              CprimeOptIns td = *d;
              td.new_base = (u8)tr;
              u32 nl = cprime_opt_encode_rebase(cprime_opt_tmp, &td);
              if (!nl || nl > 15) { enc_ok = 0; break; }
            }
          }
          if (enc_ok) {
            for (u32 i = 0; i < n; i++) {
              CprimeOptIns* d = &cprime_opt_ins[i];
              if (d->drop) continue;
              if (d->op == 0x53 || d->op == 0x5B) {
                d->drop = 1;
                continue;
              }
              if ((int)i == setup) {
                if (tr == X_CX) d->drop = 1;
                else d->new_dest = (u8)tr;
                continue;
              }
              if (d->hasmem && d->base == X_BX && !d->hasindex)
                d->new_base = (u8)tr;
            }
            dropped = 1;
          }
        }
      }
    }
  }

  // Fold an immediately preceding scalar XMM load into the SSE arithmetic
  // operation that consumes XMM0.  The loaded address is independent of the
  // arithmetic result, and the arithmetic instruction supports the same
  // memory operand directly.
  for (u32 i = 0; i + 1 < n; i++) {
    CprimeOptIns* d0 = &cprime_opt_ins[i];
    CprimeOptIns* d1 = &cprime_opt_ins[i + 1];
    if (d0->drop || d1->drop || d0->slot >= 0 || d1->slot >= 0
        || cprime_opt_target[i] || cprime_opt_target[i + 1]) continue;
    if (d0->kind != CPRIME_MEMK_SSE_LOAD || d0->reg != 0
        || !d0->hasmem || d0->hasindex || d0->base < 0
        || d0->new_base != 0xFF
        || !(d0->pfx & 6)) continue;
    if (d1->op != 0x0F || d1->mod != 3 || d1->rm != 0 || d1->reg == 0
        || (d1->op2 != 0x58 && d1->op2 != 0x59
            && d1->op2 != 0x5C && d1->op2 != 0x5E)) continue;
    if ((d0->pfx & 6) != (d1->pfx & 6)) continue;
    d1->mem_absorb = 1;
    d1->base = d0->base;
    d1->disp = d0->disp;
    d1->hasmem = 1;
    d0->drop = 1;
    dropped = 1;
  }

  // Forward a full-width stack store into a same-register reload, then remove
  // the reload.  This is the common matrix/record copy shape:
  //   movsd [rbp-18], xmm0; ...; movsd xmm0, [rbp-18]; movsd [dst], xmm0
  // The temporary store itself is deleted when the next access to that slot
  // is another full store before any read or escape.
  for (u32 i = 0; i < n; i++) {
    CprimeOptIns* st = &cprime_opt_ins[i];
    if (st->drop) continue;
    int sb = 0, sd = 0, sr = 0, sx = 0;
    if (!cprime_opt_pair_store(st, &sb, &sd, &sr, &sx)) continue;
    int found = -1;
    for (u32 j = i + 1; j < n && j <= i + 24; j++) {
      CprimeOptIns* d = &cprime_opt_ins[j];
      if (d->drop) continue;
      if (cprime_opt_target[j]) break;
      if (cprime_opt_control_barrier(d)) break;
      int lb = 0, ld = 0, lr = 0, lx = 0;
      if (cprime_opt_pair_load(d, &lb, &ld, &lr, &lx)) {
        if (lb == sb && ld == sd) {
          if (lx == sx && lr == sr && !cprime_opt_target[j]) found = (int)j;
          break;
        }
      }
      if (sx) {
        if (cprime_opt_touches_xmm(d)) break;
      } else {
        CprimeOptSlot* sj = d->slot >= 0 ? &cprime_opt_slots[d->slot] : 0;
        u32 rd = 0, wf = 0, wa = 0;
        cprime_opt_rw_rewritten(d, sj, &rd, &wf, &wa);
        if (wa & (1u << sr)) break;
      }
      int fb = 0, fd = 0;
      if (cprime_opt_frame_mem(d, &fb, &fd)) {
        if (fb == sb && fd == sd) break;
        continue;
      }
      if (d->hasmem) break;
    }
    if (found < 0) continue;
    cprime_opt_ins[found].drop = 1;
    dropped = 1;

    if (cprime_opt_target[i]) continue;
    int dead = 0;
    for (u32 j = (u32)found + 1; j < n && j <= (u32)found + 24; j++) {
      CprimeOptIns* d = &cprime_opt_ins[j];
      if (d->drop) continue;
      if (cprime_opt_target[j]) break;
      if (cprime_opt_control_barrier(d)) break;
      int fb = 0, fd = 0;
      if (cprime_opt_frame_mem(d, &fb, &fd)) {
        if (fb == sb && fd == sd) {
          int qr = 0, qx = 0;
          if (cprime_opt_pair_store(d, &fb, &fd, &qr, &qx)) dead = 1;
          break;
        }
        continue;
      }
      if (d->hasmem) break;
    }
    if (dead) {
      st->drop = 1;
      dropped = 1;
    }
  }

  // Forward a pure address copy into the memory instruction that consumes it:
  //   mov rcx, r10; movss [rcx], xmm0  ->  movss [r10], xmm0
  // and drop the copy when rcx is overwritten before its next full read.
  for (u32 i = 0; i + 1 < n; i++) {
    CprimeOptIns* d = &cprime_opt_ins[i];
    CprimeOptIns* nx = &cprime_opt_ins[i + 1];
    if (d->drop || nx->drop || nx->slot >= 0 || nx->new_base != 0xFF
        || nx->mem_absorb || cprime_opt_target[i] || cprime_opt_target[i + 1])
      continue;
    int ndst = -1, nsrc = -1;
    CprimeOptSlot* ds = d->slot >= 0 ? &cprime_opt_slots[d->slot] : 0;
    if (!cprime_opt_copy_parts(d, ds, &ndst, &nsrc)) continue;
    if (ndst < 0 || ndst >= 16 || ndst == X_SP || ndst == X_BP
        || ndst == X_LOC || nsrc < 0 || nsrc >= 16 || nsrc == ndst) continue;
    if (!nx->hasmem || nx->hasindex || nx->base != ndst) continue;
    if (nx->new_dest != 0xFF) continue;
    if ((nx->op == 0x89 || nx->op == 0x88) && nx->reg == ndst) continue;
    nx->new_base = (u8)nsrc;
    u32 nl = cprime_opt_encode_rebase(cprime_opt_tmp, nx);
    if (!nl || nl > 15) {
      nx->new_base = 0xFF;
      continue;
    }
    int dead = 0;
    u32 bit = 1u << ndst;
    for (u32 j = i + 2; j < n && j <= i + 34; j++) {
      if (cprime_opt_ins[j].drop) continue;
      CprimeOptSlot* sj = cprime_opt_ins[j].slot >= 0
                      ? &cprime_opt_slots[cprime_opt_ins[j].slot] : 0;
      u32 rd = 0, wf = 0, wa = 0;
      cprime_opt_rw_rewritten(&cprime_opt_ins[j], sj, &rd, &wf, &wa);
      if (rd & bit) break;
      if (wf & bit) { dead = 1; break; }
    }
    if (!dead) {
      nx->new_base = 0xFF;
      continue;
    }
    d->drop = 1;
    dropped = 1;
  }

  // Fold the emitter's address-then-copy idiom:
  //   lea rax, [base+disp]; mov r10, rax; mov rax, ...
  // into a direct LEA into r10 when RAX is overwritten before its next read.
  // The same rule handles the original move into a promoted slot register.
  for (u32 i = 0; i + 1 < n; i++) {
    CprimeOptIns* d = &cprime_opt_ins[i];
    CprimeOptIns* nx = &cprime_opt_ins[i + 1];
    if (d->drop || d->slot >= 0 || nx->drop
        || cprime_opt_target[i + 1]) continue;
    int dreg = -1;
    if (!cprime_opt_pure_dest(d, &dreg)) continue;
    if (!((d->op == 0x89 || d->op == 0x8B) && d->mod == 3
          && d->width == 8)
        && !(d->op == 0x8D && d->hasmem && !d->hasindex
             && d->base >= 0 && d->width == 8)) continue;
    CprimeOptSlot* ns = nx->slot >= 0 ? &cprime_opt_slots[nx->slot] : 0;
    int ndst = -1, nsrc = -1;
    if (!cprime_opt_copy_parts(nx, ns, &ndst, &nsrc)) continue;
    if (nsrc != dreg || ndst == dreg || ndst == X_SP || ndst == X_BP
        || ndst == X_LOC) continue;
    int dead = 0;
    u32 bit = 1u << dreg;
    for (u32 j = i + 2; j < n && j <= i + 34; j++) {
      if (cprime_opt_ins[j].drop) continue;
      CprimeOptSlot* sj = cprime_opt_ins[j].slot >= 0
                      ? &cprime_opt_slots[cprime_opt_ins[j].slot] : 0;
      u32 rd = 0, wf = 0, wa = 0;
      cprime_opt_rw_rewritten(&cprime_opt_ins[j], sj, &rd, &wf, &wa);
      if (rd & bit) break;
      if (wf & bit) { dead = 1; break; }
    }
    if (!dead) continue;
    u8 old_dest = d->new_dest;
    d->new_dest = (u8)ndst;
    u32 nl = cprime_opt_encode_retarget(cprime_opt_tmp, d);
    if (!nl || nl > d->len) {
      d->new_dest = old_dest;
      continue;
    }
    nx->drop = 1;
    dropped = 1;
  }

  // Bounded dead-write elimination over register-only moves.  The emitter
  // leaves an expression's address/result in RAX even when the next
  // instruction overwrites it; deleting those moves is safe because the
  // candidate is pure and a later full write kills its value before any read.
  for (u32 i = 0; i < n; i++) {
    CprimeOptIns* d = &cprime_opt_ins[i];
    if (d->drop || cprime_opt_target[i]) continue;
    int dest = -1;
    CprimeOptSlot* ds = d->slot >= 0 ? &cprime_opt_slots[d->slot] : 0;
    if (!cprime_opt_slot_pure(d, ds, &dest)
        && !cprime_opt_pure_dest(d, &dest)) continue;
    u32 bit = 1u << dest;
    for (u32 j = i + 1; j < n && j <= i + 32; j++) {
      CprimeOptIns* dj = &cprime_opt_ins[j];
      if (dj->drop) continue;
      CprimeOptSlot* sj = dj->slot >= 0 ? &cprime_opt_slots[dj->slot] : 0;
      u32 rd = 0, wf = 0, wa = 0;
      cprime_opt_rw_rewritten(dj, sj, &rd, &wf, &wa);
      if (rd & bit) break;
      if (wf & bit) {
        d->drop = 1;
        dropped = 1;
        break;
      }
    }
  }

  // Turn `jcc T1; jmp T2` into `j!cc T2; jmp T1`.  Both exits are unchanged;
  // the common fall-through path now reaches T2 through one conditional branch
  // instead of a conditional plus an unconditional jump.
  for (u32 i = 0; i + 1 < n; i++) {
    CprimeOptIns* cc = &cprime_opt_ins[i];
    CprimeOptIns* jmp = &cprime_opt_ins[i + 1];
    if (cc->drop || jmp->drop || cc->fs_jump || jmp->fs_jump
        || cprime_opt_target[i + 1]) continue;
    if (cc->op != 0x0F || cc->op2 < 0x80 || cc->op2 > 0x8F
        || cc->branch != 4 || jmp->op != 0xE9 || jmp->branch != 4)
      continue;
    if (cc->target_off == 0xFFFFFFFFu || jmp->target_off == 0xFFFFFFFFu)
      continue;
    if (cc->target_off == cc->off || cc->target_off == jmp->off
        || cc->target_off == jmp->off + jmp->len
        || jmp->target_off == cc->off || jmp->target_off == jmp->off)
      continue;
    u32 old_cc = cc->target_off;
    cc->target_off = jmp->target_off;
    jmp->target_off = old_cc;
    i32 old_cc_idx = cc->target_idx;
    cc->target_idx = jmp->target_idx;
    jmp->target_idx = old_cc_idx;
    cc->flip_cc = 1;
    promoted = 1;
  }

  // After slot promotion the emitter's common accumulator shape is
  //   mov a, b; op a, c; mov b, a
  // where `a` is only a scratch copy.  Compute `b = b op c` in the promoted
  // slot register when liveness proves `a` is dead afterward.
  if (cprime_opt_compute_live(cprime_opt_ins, n)) {
    for (u32 i = 0; i + 2 < n; i++) {
      CprimeOptIns* d0 = &cprime_opt_ins[i];
      CprimeOptIns* d1 = &cprime_opt_ins[i + 1];
      CprimeOptIns* d2 = &cprime_opt_ins[i + 2];
      if (d0->drop || d1->drop || d2->drop
          || cprime_opt_target[i + 1] || cprime_opt_target[i + 2]
          || d1->new_dest != 0xFF || d1->new_base != 0xFF) continue;
      if (d0->slot < 0 || d2->slot != d0->slot
          || d0->kind != CPRIME_MEMK_LOAD || d2->kind != CPRIME_MEMK_STORE
          || d0->width < 4 || d0->width != d1->width
          || d0->width != d2->width) continue;
      CprimeOptSlot* s = &cprime_opt_slots[d0->slot];
      if (s->bad || s->xmm || s->reg == 0xFF || s->reg == 0xFE
          || s->width != d0->width) continue;
      int a = d0->reg, b = s->reg, c = d1->reg;
      if (a < 0 || a >= 16 || b < 0 || b >= 16 || c < 0 || c >= 16
          || a == b || a == X_SP || a == X_BP || a == X_LOC
          || b == X_SP || b == X_BP || b == X_LOC
          || d2->reg != a || d1->mod != 3 || d1->rm != a
          || (d1->op != 0x01 && d1->op != 0x09 && d1->op != 0x11
              && d1->op != 0x19 && d1->op != 0x21 && d1->op != 0x29
              && d1->op != 0x31)) continue;
      if (cprime_opt_live[i + 3] & (1u << a)) continue;
      d1->new_dest = (u8)b;
      d0->drop = 1;
      d2->drop = 1;
      promoted = 1;
      i += 2;
    }
  }

  // A pure register write whose destination is dead at the successor is dead
  // even when it sits at an alternate entry or inside a loop.  The forward
  // walk above can only see one straight-line predecessor; CFG liveness closes
  // that gap without a whole-function dataflow rebuild of the emitter.
  if (cprime_opt_compute_live(cprime_opt_ins, n)) {
    for (u32 i = 0; i < n; i++) {
      CprimeOptIns* d = &cprime_opt_ins[i];
      if (d->drop) continue;
      int dest = -1;
      CprimeOptSlot* ds = d->slot >= 0 ? &cprime_opt_slots[d->slot] : 0;
      if (!cprime_opt_slot_pure(d, ds, &dest)
          && !cprime_opt_pure_dest(d, &dest)) continue;
      if (dest < 0 || dest >= 16) continue;
      if (!(cprime_opt_live[i + 1] & (1u << dest))) {
        d->drop = 1;
        dropped = 1;
      }
    }
  }

  for (u32 i = 0; i < n; i++) {
    CprimeOptIns* d = &cprime_opt_ins[i];
    if (!d->branch || d->target_idx < 0 || (u32)d->target_idx >= i
        || (u32)d->target_idx >= n) continue;
    CprimeOptIns* head = &cprime_opt_ins[d->target_idx];
    if (head->drop || head->extra_before) continue;
    head->loop_head = 1;
    promoted = 1;
  }

  if (!promoted && !dropped && !frameless) return 0;

  for (u32 r = 0; r < nv_n; r++) {
    int reg = nonvolatile_order[r];
    for (u32 i = 0; i < ns; i++) {
      CprimeOptSlot* s = &cprime_opt_slots[i];
      if (s->reg != (u8)reg) continue;
      if (reg == X_BX && f->saved_rbx) break;
      if (nsave >= 6) return 0;
      save_regs[nsave++] = (u8)reg;
      break;
    }
  }
  if (!frameless && nsave && r15_ix < 0) return 0;

  i32 save_disp[6];
  u32 save_bytes = 0, restore_bytes = 0;
  for (u32 i = 0; i < nsave; i++) {
    if (frameless) {
      save_bytes += cprime_opt_encode_pushpop(cprime_opt_tmp, 1, save_regs[i]);
      restore_bytes += cprime_opt_encode_pushpop(cprime_opt_tmp, 0, save_regs[i]);
    } else {
      save_disp[i] = (i32)(32 + 8 * f->out_args + 8 * i);
      save_bytes += cprime_opt_encode_rsp_mov(cprime_opt_tmp, 1, save_regs[i],
                                         save_disp[i]);
      restore_bytes += cprime_opt_encode_rsp_mov(cprime_opt_tmp, 0, save_regs[i],
                                            save_disp[i]);
    }
  }
  if (save_bytes > 255 || restore_bytes > 255) return 0;

  if (nsave || frameless) {
    if (frameless) {
      u32 first_drop = 0;
      if (f->saved_rbx
          && cprime_opt_ins[0].op == 0x53
          && cprime_opt_ins[0].reg == X_BX) first_drop = 1;
      for (u32 i = first_drop; i <= (u32)r15_ix; i++)
        cprime_opt_ins[i].drop = 1;
      if (nsave) {
        if (first_drop) cprime_opt_ins[0].extra_after = (u8)save_bytes;
        else cprime_opt_ins[0].extra_entry = (u8)save_bytes;
      }
    } else if (nsave) {
      cprime_opt_ins[r15_ix].extra_after = (u8)save_bytes;
    }

    for (u32 i = 0; i + 3 < n; i++) {
      CprimeOptIns* d = &cprime_opt_ins[i];
      if (d->op != 0x89 || d->mod != 3 || d->width != 8
          || d->reg != X_BP || d->rm != X_SP) continue;
      u32 k = i + 1;
      if (!cprime_opt_is_pop(&cprime_opt_ins[k], X_BP)) continue;
      k++;
      if (!cprime_opt_is_pop(&cprime_opt_ins[k], X_LOC)) continue;
      k++;
      if (f->saved_rbx) {
        if (!cprime_opt_is_pop(&cprime_opt_ins[k], X_BX)) continue;
        k++;
      }
      if (k >= n || cprime_opt_ins[k].op != 0xC3) continue;
      d->extra_before = (u8)restore_bytes;
      if (frameless) {
        u32 stop = k - (f->saved_rbx ? 1u : 0u);
        for (u32 q = i; q < stop; q++) cprime_opt_ins[q].drop = 1;
      }
      cprime_opt_ins[k].covered = 1;
    }
    for (u32 i = 0; i < n; i++) {
      if (cprime_opt_ins[i].op == 0xC3 && !cprime_opt_ins[i].covered) return 0;
      if (cprime_opt_ins[i].op == 0xC2) return 0;
    }
  }

  u32 out = 0;
  for (u32 i = 0; i < n; i++) {
    CprimeOptIns* d = &cprime_opt_ins[i];
    u32 entry = out;
    if (i == 0) out += d->extra_entry;
    out += d->extra_before;
    if (d->loop_head && i > 0 && !d->extra_before) {
      d->align_pad = (u8)((3u - (out & 15u)) & 15u);
      out += d->align_pad;
      d->label_off = out;
    } else {
      d->label_off = entry;
    }
    d->new_off = out;
    u32 nl = d->drop ? 0 : d->len;
    if (!d->drop && d->slot >= 0 && cprime_opt_slots[d->slot].reg != 0xFF) {
      nl = cprime_opt_encode_slot(cprime_opt_tmp, b->p + start + d->off, d,
                              cprime_opt_slots[d->slot].reg);
      if (!nl || nl > d->len) return 0;
    } else if (!d->drop && d->new_dest != 0xFF) {
      nl = cprime_opt_encode_retarget(cprime_opt_tmp, d);
      if (!nl || nl > d->len) return 0;
    } else if (!d->drop && d->new_base != 0xFF) {
      nl = cprime_opt_encode_rebase(cprime_opt_tmp, d);
      if (!nl) return 0;
    } else if (!d->drop && d->mem_absorb) {
      nl = cprime_opt_encode_sse_arith_mem(cprime_opt_tmp, d);
      if (!nl) return 0;
    }
    d->new_len = (u8)nl;
    out += nl;
    out += d->extra_after;
    if (out > CPRIME_OPT_MAX_BYTES) return 0;
  }
  u64 new_end = start + out;

  u32 w = 0;
  for (u32 i = 0; i < n; i++) {
    CprimeOptIns* d = &cprime_opt_ins[i];
    if (i == 0 && d->extra_entry) {
      if (w + 256 > (u32)sizeof(cprime_opt_code)) return 0;
      for (u32 j = 0; j < nsave; j++)
        w += cprime_opt_encode_pushpop(cprime_opt_code + w, 1, save_regs[j]);
    }
    if (d->extra_before) {
      if (w + 256 > (u32)sizeof(cprime_opt_code)) return 0;
      if (frameless) {
        for (u32 j = nsave; j; j--)
          w += cprime_opt_encode_pushpop(cprime_opt_code + w, 0, save_regs[j - 1]);
      } else {
        for (u32 j = 0; j < nsave; j++)
          w += cprime_opt_encode_rsp_mov(cprime_opt_code + w, 0, save_regs[j],
                                     save_disp[j]);
      }
    }
    if (d->align_pad) {
      if (w + d->align_pad > (u32)sizeof(cprime_opt_code)) return 0;
      for (u32 j = 0; j < d->align_pad; j++) cprime_opt_code[w++] = 0x90;
    }
    if (d->drop) {
      /* removed with the unused frame */
    } else if (d->slot >= 0 && cprime_opt_slots[d->slot].reg != 0xFF) {
      if (w + 16 > (u32)sizeof(cprime_opt_code)) return 0;
      u32 nl = cprime_opt_encode_slot(cprime_opt_code + w, b->p + start + d->off, d,
                                  cprime_opt_slots[d->slot].reg);
      if (nl != d->new_len) return 0;
      w += nl;
    } else if (d->new_dest != 0xFF) {
      if (w + 16 > (u32)sizeof(cprime_opt_code)) return 0;
      u32 nl = cprime_opt_encode_retarget(cprime_opt_code + w, d);
      if (nl != d->new_len) return 0;
      w += nl;
    } else if (d->new_base != 0xFF) {
      if (w + 16 > (u32)sizeof(cprime_opt_code)) return 0;
      u32 nl = cprime_opt_encode_rebase(cprime_opt_code + w, d);
      if (nl != d->new_len) return 0;
      w += nl;
    } else if (d->mem_absorb) {
      if (w + 16 > (u32)sizeof(cprime_opt_code)) return 0;
      u32 nl = cprime_opt_encode_sse_arith_mem(cprime_opt_code + w, d);
      if (nl != d->new_len) return 0;
      w += nl;
    } else {
      if (w + d->len > (u32)sizeof(cprime_opt_code)) return 0;
      const u8* src = b->p + start + d->off;
      for (u32 j = 0; j < d->len; j++) cprime_opt_code[w + j] = src[j];
      if (d->flip_cc) {
        u32 op_at = d->len - d->branch - 1;
        if (op_at >= d->len) return 0;
        cprime_opt_code[w + op_at] ^= 1;
      }
      w += d->len;
    }
    if (d->extra_after) {
      if (w + 256 > (u32)sizeof(cprime_opt_code)) return 0;
      if (frameless) {
        for (u32 j = 0; j < nsave; j++)
          w += cprime_opt_encode_pushpop(cprime_opt_code + w, 1, save_regs[j]);
      } else {
        for (u32 j = 0; j < nsave; j++)
          w += cprime_opt_encode_rsp_mov(cprime_opt_code + w, 1, save_regs[j],
                                     save_disp[j]);
      }
    }
  }
  if (w != out) return 0;

  // Patch ordinary relative branches.  Named-label branches retain their
  // emitter placeholders and are patched by x_finish_jumps after the frame
  // size and every label offset have been remapped.
  for (u32 i = 0; i < n; i++) {
    CprimeOptIns* d = &cprime_opt_ins[i];
    if (d->drop || !d->branch || d->fs_jump) continue;
    i64 target;
    if (d->target_off != 0xFFFFFFFFu) {
      target = (i64)start + d->target_off;
    } else {
      u32 at = d->off + d->len - d->branch;
      i64 delta = cprime_opt_rd_disp(b->p + start + at, d->branch);
      target = (i64)start + d->off + d->len + delta;
    }
    u64 mapped = 0;
    if (target < 0 || !cprime_opt_map_old(cprime_opt_ins, n, start, old_end,
                                      new_end, (u64)target, &mapped))
      return 0;
    i64 nd = (i64)mapped - (i64)(start + d->new_off + d->new_len);
    u32 at_new = d->new_off + d->new_len - d->branch;
    if (d->branch == 1) {
      if (nd < -128 || nd > 127) return 0;
      cprime_opt_code[at_new] = (u8)(signed char)nd;
    } else {
      u32 v = (u32)(i32)nd;
      cprime_opt_code[at_new] = (u8)v;
      cprime_opt_code[at_new + 1] = (u8)(v >> 8);
      cprime_opt_code[at_new + 2] = (u8)(v >> 16);
      cprime_opt_code[at_new + 3] = (u8)(v >> 24);
    }
  }

  // Validate every named label and relocation before changing the section.
  for (u32 i = 0; i < f->nlabels; i++) {
    if (!f->label_def[i]) continue;
    u64 mapped = 0;
    if (!cprime_opt_map_old(cprime_opt_ins, n, start, old_end, new_end,
                        f->label_at[i], &mapped)) return 0;
  }
  for (u32 i = 0; i < f->njumps; i++) {
    if (f->jumps[i].label == 0xFFFFFFFFu || !f->jumps[i].at) continue;
    u64 mapped = 0;
    if (!cprime_opt_map_old(cprime_opt_ins, n, start, old_end, new_end,
                        f->jumps[i].at, &mapped)) return 0;
  }
  for (u32 i = rel_start; i < o->nrel; i++) {
    CprimeReloc* r = &o->rel[i];
    if (r->section != CPRIME_SEC_TEXT || r->at < start || r->at >= old_end) continue;
    u64 mapped = 0;
    if (!cprime_opt_map_old(cprime_opt_ins, n, start, old_end, new_end,
                        r->at, &mapped)) return 0;
  }

  while (start + out > b->cap) {
    cprime_buf_grow(b);
    if (b->overflow || start + out > b->cap) return 0;
  }
  cprime_opt_copy_bytes(b->p + start, cprime_opt_code, out);
  b->n = start + out;

  for (u32 i = 0; i < f->nlabels; i++) {
    if (!f->label_def[i]) continue;
    u64 mapped = 0;
    cprime_opt_map_old(cprime_opt_ins, n, start, old_end, new_end,
                   f->label_at[i], &mapped);
    f->label_at[i] = mapped;
  }
  for (u32 i = 0; i < f->njumps; i++) {
    if (f->jumps[i].label == 0xFFFFFFFFu || !f->jumps[i].at) continue;
    u64 mapped = 0;
    cprime_opt_map_old(cprime_opt_ins, n, start, old_end, new_end,
                   f->jumps[i].at, &mapped);
    f->jumps[i].at = mapped;
  }
  if (!frameless && f->frame_at) {
    u64 mapped = 0;
    cprime_opt_map_old(cprime_opt_ins, n, start, old_end, new_end,
                   f->frame_at, &mapped);
    f->frame_at = mapped;
  }
  if (!frameless && f->probe_at) {
    u64 mapped = 0;
    cprime_opt_map_old(cprime_opt_ins, n, start, old_end, new_end,
                   f->probe_at, &mapped);
    f->probe_at = mapped;
  }
  if (!frameless && f->r15_at) {
    u64 mapped = 0;
    cprime_opt_map_old(cprime_opt_ins, n, start, old_end, new_end,
                   f->r15_at, &mapped);
    f->r15_at = mapped;
  }
  for (u32 i = sym_start; i < o->nsyms; i++) {
    CprimeOutSym* sy = o->syms[i];
    if (!sy || sy->section != CPRIME_SEC_TEXT || sy->offset < start
        || sy->offset >= old_end) continue;
    u64 mapped = 0;
    cprime_opt_map_old(cprime_opt_ins, n, start, old_end, new_end,
                   sy->offset, &mapped);
    sy->offset = mapped;
  }
  for (u32 i = rel_start; i < o->nrel; i++) {
    CprimeReloc* r = &o->rel[i];
    if (r->section != CPRIME_SEC_TEXT || r->at < start || r->at >= old_end) continue;
    u64 mapped = 0;
    cprime_opt_map_old(cprime_opt_ins, n, start, old_end, new_end,
                   r->at, &mapped);
    r->at = mapped;
  }
  f->opt_frame_bytes = frameless ? 0 : nsave * 8;
  f->opt_frameless = (u8)frameless;
  return 1;
}

// --- frameless inline cache ------------------------------------------------
//
// This is machine-code reuse, not a second compiler: a function the pass just
// made frameless is decoded once into its small control-flow graph, and a
// call-free body with one reachable return is copied directly at later call
// sites.  The return itself is omitted, so the copied epilogue falls through
// into the caller.  Unsafe shapes (calls, stack arguments, internal symbol
// relocations, multiple returns, or a body over 192 bytes) simply stay calls.

enum {
  CPRIME_OPT_INLINE_MAX = 192,
  CPRIME_OPT_INLINE_REL_MAX = 16
};

typedef struct CprimeOptInlineFn {
  struct CprimeOptInlineFn* next;
  u32 sym;
  u16 size;
  u16 nrel;
  u16 rel_at[CPRIME_OPT_INLINE_REL_MAX];
  u32 rel_kind[CPRIME_OPT_INLINE_REL_MAX];
  u32 rel_sym[CPRIME_OPT_INLINE_REL_MAX];
  i64 rel_add[CPRIME_OPT_INLINE_REL_MAX];
  u8  code[CPRIME_OPT_INLINE_MAX];
} CprimeOptInlineFn;

typedef struct CprimeOptInlineCache {
  CprimeOptInlineFn* bucket[1024];
} CprimeOptInlineCache;

static u8 cprime_opt_reach[CPRIME_OPT_MAX_INSNS];
static u32 cprime_opt_work[CPRIME_OPT_MAX_INSNS];

static int cprime_opt_find_exact(const CprimeOptIns* ins, u32 n, u32 off) {
  u32 lo = 0, hi = n;
  while (lo < hi) {
    u32 mid = lo + (hi - lo) / 2;
    if (ins[mid].off < off) lo = mid + 1;
    else hi = mid;
  }
  return lo < n && ins[lo].off == off ? (int)lo : -1;
}

static int cprime_opt_try_inline(CprimeObj* o, u32 sym) {
  if (!o || !o->inline_cache || cprime_rec_on) return 0;
  CprimeOptInlineCache* c = (CprimeOptInlineCache*)o->inline_cache;
  CprimeOptInlineFn* fn = 0;
  for (CprimeOptInlineFn* q = c->bucket[sym & 1023]; q; q = q->next) {
    if (q->sym == sym) { fn = q; break; }
  }
  if (!fn) return 0;
  CprimeBuf* b = &o->sec[CPRIME_SEC_TEXT];
  while (b->n + fn->size > b->cap) {
    cprime_buf_grow(b);
    if (b->overflow || b->n + fn->size > b->cap) return 0;
  }
  u32 at = (u32)b->n;
  cprime_opt_copy_bytes(b->p + at, fn->code, fn->size);
  b->n += fn->size;
  for (u32 i = 0; i < fn->nrel; i++) {
    cprime_obj_reloc_add(o, at + fn->rel_at[i], fn->rel_kind[i],
                     CPRIME_SEC_TEXT, fn->rel_sym[i], fn->rel_add[i]);
  }
  return 1;
}

static void cprime_opt_inline_add(CprimeObj* o, CprimeOutSym* os, u64 end) {
  if (!o || !os || !os->defined || !os->is_func || os->is_weak
      || os->section != CPRIME_SEC_TEXT) return;
  u64 start = os->offset;
  if (end < start + 2 || end - start > CPRIME_OPT_MAX_BYTES) return;
  u32 bytes = (u32)(end - start);
  CprimeBuf* b = &o->sec[CPRIME_SEC_TEXT];
  u32 used = 0, pos = 0, n = 0;
  while (pos < bytes) {
    if (n >= CPRIME_OPT_MAX_INSNS) return;
    CprimeOptIns* d = &cprime_opt_ins[n];
    d->off = pos;
    if (!cprime_opt_decode(b->p + start + pos, bytes - pos, d, &used)) return;
    if (!d->len || pos + d->len > bytes) return;
    if (d->op == 0xE8 || (d->op == 0xFF && (d->reg & 7) == 2)
        || (d->op == 0xFF && (d->reg & 7) == 4) || d->op == 0xC2)
      return;
    pos += d->len;
    n++;
  }
  if (!n || pos != bytes) return;

  for (u32 i = 0; i < n; i++) cprime_opt_reach[i] = 0;
  cprime_opt_reach[0] = 1;
  u32 wn = 1;
  cprime_opt_work[0] = 0;
  u32 nret = 0, ret_ix = 0, max_ix = 0;
  while (wn) {
    u32 i = cprime_opt_work[--wn];
    CprimeOptIns* d = &cprime_opt_ins[i];
    if (i > max_ix) max_ix = i;
    if (d->op == 0xC3) {
      nret++;
      ret_ix = i;
      continue;
    }
    if (d->branch) {
      u32 at = d->off + d->len - d->branch;
      i64 delta = cprime_opt_rd_disp(b->p + start + at, d->branch);
      i64 target = (i64)d->off + d->len + delta;
      if (target < 0 || target >= bytes) return;
      int ti = cprime_opt_find_exact(cprime_opt_ins, n, (u32)target);
      if (ti < 0) return;
      // The final ret is omitted from the copied body.  A branch that enters
      // it directly would fall through at the end of the copied bytes instead
      // of following the function's normal return path to the caller.
      if (cprime_opt_ins[ti].op == 0xC3) return;
      if (!cprime_opt_reach[ti]) {
        cprime_opt_reach[ti] = 1;
        cprime_opt_work[wn++] = (u32)ti;
      }
      if (d->op != 0xE9 && d->op != 0xEB) {
        if (i + 1 >= n) return;
        if (!cprime_opt_reach[i + 1]) {
          cprime_opt_reach[i + 1] = 1;
          cprime_opt_work[wn++] = i + 1;
        }
      }
    } else {
      if (i + 1 >= n) return;
      if (!cprime_opt_reach[i + 1]) {
        cprime_opt_reach[i + 1] = 1;
        cprime_opt_work[wn++] = i + 1;
      }
    }
  }
  if (nret != 1 || max_ix != ret_ix) return;
  if (cprime_opt_ins[ret_ix].off > CPRIME_OPT_INLINE_MAX) return;
  u32 copy_len = cprime_opt_ins[ret_ix].off;
  if (!copy_len) return;

  u32 nrel = 0;
  for (u32 i = 0; i < o->nrel; i++) {
    CprimeReloc* r = &o->rel[i];
    if (r->section != CPRIME_SEC_TEXT || r->at < start
        || r->at >= start + copy_len) continue;
    if (nrel >= CPRIME_OPT_INLINE_REL_MAX) return;
    CprimeOutSym* ts = r->sym < o->nsyms ? o->syms[r->sym] : 0;
    if (ts && ts->section == CPRIME_SEC_TEXT && ts->offset >= start
        && ts->offset < end) return;
    nrel++;
  }

  CprimeOptInlineCache* c = (CprimeOptInlineCache*)o->inline_cache;
  if (!c) {
    c = (CprimeOptInlineCache*)cprime_alloc0(o->arena, sizeof(CprimeOptInlineCache), 8);
    if (!c) return;
    o->inline_cache = c;
  }
  CprimeOptInlineFn* fn = (CprimeOptInlineFn*)cprime_alloc0(o->arena,
                                                 sizeof(CprimeOptInlineFn), 8);
  if (!fn) return;
  fn->sym = os->index;
  fn->size = (u16)copy_len;
  fn->nrel = 0;
  for (u32 i = 0; i < copy_len; i++) fn->code[i] = b->p[start + i];
  for (u32 i = 0; i < o->nrel; i++) {
    CprimeReloc* r = &o->rel[i];
    if (r->section != CPRIME_SEC_TEXT || r->at < start
        || r->at >= start + copy_len) continue;
    u32 q = fn->nrel++;
    fn->rel_at[q] = (u16)(r->at - start);
    fn->rel_kind[q] = r->kind;
    fn->rel_sym[q] = r->sym;
    fn->rel_add[q] = r->addend;
  }
  u32 bucket = os->index & 1023;
  fn->next = c->bucket[bucket];
  c->bucket[bucket] = fn;
}
