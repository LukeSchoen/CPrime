// cprime - the object writer: a PE32+ image with an import table.
//
// The compiler emits one module and this turns it into a Windows executable.  A
// symbol the module does not define is looked for in the libraries named on the
// command line, turned into an import, and reached through the import address
// table; everything else is a plain relocation the writer applies once every
// section has an address.
//
// There is no linker, no library format to read and no dependency beyond the
// operating system's own loader: the image this writes is the program.

struct CprimeDll {
  cstr   name;
  handle mod;
  u32    first;      // first symbol index imported from this library
  u32    count;
  u32    ilt_rva;
  u32    iat_rva;
  u32    desc_rva;
};

struct CprimeLink {
  CprimeObj* obj;
  CprimeDll* dlls;
  u32    ndlls;
  u32    dll_cap;
  CprimeArena* arena;
  int    report_missing;
  cstr*  lib_dirs;
  u32    nlib_dirs;
  u8*    keep_rel;     // executable link: relocations in reachable functions
};

static u64 cprime_align_up(u64 v, u64 a) { return (v + a - 1) & ~(a - 1); }

// A library name as the command line writes it, as the loader wants it.
static void cprime_lib_name(cstr lib, char* out, u64 cap) {
  u64 n = 0;
  while (lib[n] && n + 5 < cap) { out[n] = lib[n]; n++; }
  out[n] = 0;
  if (n >= 4 && cprime_ci_eq(out + n - 4, ".lib")) n -= 4;
  int has_dll = n >= 4 && cprime_ci_eq(out + n - 4, ".dll");
  if (!has_dll) {
    static const char ext[] = ".dll";
    for (u32 i = 0; i < 4 && n + 1 < cap; i++) out[n++] = ext[i];
  }
  out[n] = 0;
}

static void cprime_link_init(CprimeLink* k, CprimeObj* o, CprimeArena* a) {
  k->obj = o;
  k->arena = a;
  k->dlls = 0;
  k->ndlls = 0;
  k->dll_cap = 0;
  k->report_missing = 0;
  k->lib_dirs = 0;
  k->nlib_dirs = 0;
  k->keep_rel = 0;
}

static int cprime_link_add_dll(CprimeLink* k, cstr lib) {
  for (u32 i = 0; i < k->ndlls; i++) if (cprime_ci_eq(k->dlls[i].name, lib)) return i + 1;
  if (k->ndlls >= k->dll_cap) {
    u32 cap = k->dll_cap ? k->dll_cap * 2 : 8;
    CprimeDll* grown = (CprimeDll*)cprime_alloc0(k->arena, (u64)cap * sizeof(CprimeDll), 8);
    if (!grown) return 0;
    for (u32 i = 0; i < k->ndlls; i++) grown[i] = k->dlls[i];
    k->dlls = grown;
    k->dll_cap = cap;
  }
  char full[256];
  cprime_lib_name(lib, full, sizeof(full));
  char* keep = (char*)cprime_alloc(k->arena, cprime_len(full) + 1, 1);
  if (!keep) return 0;
  for (u64 i = 0; i <= cprime_len(full); i++) keep[i] = full[i];
  handle m = LoadLibraryA(keep);
  if (!m) return 0;
  k->dlls[k->ndlls].name = keep;
  k->dlls[k->ndlls].mod = m;
  k->dlls[k->ndlls].first = 0;
  k->dlls[k->ndlls].count = 0;
  k->dlls[k->ndlls].ilt_rva = 0;
  k->dlls[k->ndlls].iat_rva = 0;
  k->dlls[k->ndlls].desc_rva = 0;
  k->ndlls++;
  return (int)k->ndlls;
}

// A short import object already carries both the DLL and the exported name.
// The DLL is not needed to write an import table, so do not make linking one
// executable depend on the target being loadable on the build machine.
static int cprime_link_add_declared_dll(CprimeLink* k, cstr lib) {
  char full[256];
  cprime_lib_name(lib, full, sizeof(full));
  for (u32 i = 0; i < k->ndlls; i++)
    if (cprime_ci_eq(k->dlls[i].name, full)) return i + 1;
  if (k->ndlls >= k->dll_cap) {
    u32 cap = k->dll_cap ? k->dll_cap * 2 : 8;
    CprimeDll* grown = (CprimeDll*)cprime_alloc0(k->arena, (u64)cap * sizeof(CprimeDll), 8);
    if (!grown) return 0;
    for (u32 i = 0; i < k->ndlls; i++) grown[i] = k->dlls[i];
    k->dlls = grown;
    k->dll_cap = cap;
  }
  char* keep = (char*)cprime_alloc(k->arena, cprime_len(full) + 1, 1);
  if (!keep) return 0;
  for (u64 i = 0; i <= cprime_len(full); i++) keep[i] = full[i];
  k->dlls[k->ndlls].name = keep;
  k->dlls[k->ndlls].mod = 0;
  k->dlls[k->ndlls].first = 0;
  k->dlls[k->ndlls].count = 0;
  k->dlls[k->ndlls].ilt_rva = 0;
  k->dlls[k->ndlls].iat_rva = 0;
  k->dlls[k->ndlls].desc_rva = 0;
  k->ndlls++;
  return (int)k->ndlls;
}

// Resolve every symbol the module does not define against the libraries, in the
// order they were named.  A miss is a link error with a name in it.
static u32 cprime_link_resolve(CprimeLink* k, cstr* missing_name) {
  CprimeObj* o = k->obj;
  *missing_name = 0;
  u32 nmissing = 0;
  // Which symbols a relocation actually refers to, marked in one pass.  Asking
  // "is symbol i referenced?" by walking every relocation is O(symbols x
  // relocations) - the shape grows with the program and the question is asked
  // once per undefined symbol.
  u8* referenced = (u8*)cprime_alloc0(k->arena, o->nsyms + 1, 1);
  if (!referenced) { *missing_name = "out of memory"; return 0; }
  for (u32 r = 0; r < o->nrel; r++) {
    if (k->keep_rel && !k->keep_rel[r]) continue;
    if (o->rel[r].sym <= o->nsyms) referenced[o->rel[r].sym] = 1;
  }
  for (u32 i = 0; i < o->nsyms; i++) {
    CprimeOutSym* s = o->syms[i];
    // A declaration nothing reaches - an unused prototype in a header, say -
    // is not a link error.  Only a name the code actually refers to must
    // resolve, which is what a relocation records.
    if (!referenced[i]) continue;
    if (s->import_dll_name) {
      int d = cprime_link_add_dll(k, s->import_dll_name);
      if (!d && s->import_name && k->keep_rel)
        d = cprime_link_add_declared_dll(k, s->import_dll_name);
      if (!d) {
        if (!k->report_missing) {
          *missing_name = s->import_dll_name;
          return 0;
        }
        handle e = GetStdHandle(CPRIME_STD_ERR);
        cprime_ws(e, "cprime: unresolved dll: ");
        cprime_ws(e, s->import_dll_name);
        cprime_ws(e, "\r\n");
        nmissing++;
        continue;
      }
      s->import_dll = (u32)d;
      if (cprime_eq_n(s->name, "__imp_", 6)) {
        s->is_import_ptr = 1;
        if (!s->import_name) s->import_name = s->name + 6;
      }
      if (!s->import_name) s->import_name = s->name;
      continue;
    }
    if (s->defined) continue;
    int found = 0;
    cstr lookup = s->name;
    if (cprime_eq_n(lookup, "__imp_", 6)) {
      lookup += 6;
      s->is_import_ptr = 1;
    }
    cstr alias = 0;
    if (cprime_eq(lookup, "snprintf")) alias = "_snprintf";
    else if (cprime_eq(lookup, "strdup")) alias = "_strdup";
    // The DLL CRT exports its POSIX-compatible spellings with an underscore.
    // Static libcurl objects refer to the unadorned compatibility names.
    else if (cprime_eq(lookup, "access")) alias = "_access";
    else if (cprime_eq(lookup, "open")) alias = "_open";
    else if (cprime_eq(lookup, "read")) alias = "_read";
    else if (cprime_eq(lookup, "write")) alias = "_write";
    else if (cprime_eq(lookup, "close")) alias = "_close";
    // x64 `time_t` is 64-bit.  The public localtime_s spelling in the CL
    // headers is the same two-argument wrapper as msvcrt's exported
    // _localtime64_s.
    else if (cprime_eq(lookup, "localtime_s")) alias = "_localtime64_s";
    else if (cprime_eq(lookup, "gmtime_s")) alias = "_gmtime64_s";
    // MSVC names these x86/x64 interlocked intrinsics with a leading
    // underscore; kernel32 publishes the same operations under the API
    // spelling used by the Windows headers.
    else if (cprime_eq(lookup, "_InterlockedExchangeAdd"))
      alias = "InterlockedExchangeAdd";
    else if (cprime_eq(lookup, "_InterlockedIncrement"))
      alias = "InterlockedIncrement";
    else if (cprime_eq(lookup, "_InterlockedDecrement"))
      alias = "InterlockedDecrement";
    // On Windows x64 `long double` is `double`: the C ABI and result of
    // sqrtl are therefore identical to sqrt, which msvcrt exports.
    else if (cprime_eq(lookup, "sqrtl")) alias = "sqrt";
    // MSVC's static math object names the double-precision vector entry point
    // separately from the exported C `pow` symbol.  The calling convention and
    // operands are identical (xmm0, xmm1 -> xmm0).
    else if (cprime_eq(lookup, "__vdecl_pow2")) alias = "pow";
    // MSVC 14.2 objects use the sized global delete spelling, while the
    // Windows CRT export is the original one-argument delete.  The extra size
    // argument is caller cleanup ABI only and is ignored by the callee.
    else if (cprime_eq(lookup, "??3@YAXPEAX_K@Z")) alias = "??3@YAXPEAX@Z";
    else if (cprime_eq(lookup, "??_V@YAXPEAX_K@Z")) alias = "??_V@YAXPEAX@Z";
    cstr imported_as = lookup;
    for (u32 d = 0; d < k->ndlls && !found; d++) {
      void* p = GetProcAddress(k->dlls[d].mod, lookup);
      if (!p && alias) {
        p = GetProcAddress(k->dlls[d].mod, alias);
        if (p) imported_as = alias;
      }
      if (p) {
        s->import_dll = d + 1;
        s->import_name = imported_as;
        found = 1;
      }
    }
    if (!found) {
      if (!k->report_missing) {
        *missing_name = s->name;
        return 0;
      }
      handle e = GetStdHandle(CPRIME_STD_ERR);
      cprime_ws(e, "cprime: unresolved symbol: ");
      cprime_ws(e, s->name);
      cprime_ws(e, "\r\n");
      nmissing++;
    }
  }
  if (nmissing) {
    *missing_name = "unresolved symbols";
    return 0;
  }
  return 1;
}

// --- CRT compatibility entry points ----------------------------------------
//
// A cprime image imports the ordinary C runtime from msvcrt.  Native MSVC
// objects compiled for the UCRT can still arrive inside static libraries, and
// their inline stdio wrappers reference `__stdio_common_*`; the CL platform
// headers also name `__acrt_iob_func` and `_ftelli64`, neither of which is
// exported by msvcrt.  Resolving those few names to ucrtbase would give the
// image two incompatible kinds of FILE object: `_wfopen`/`fseek` from msvcrt
// return a legacy FILE, while `_ftelli64` from ucrtbase reads it with the UCRT
// layout and walks an uninitialised lock pointer in ntdll.
//
// Keep the whole image on msvcrt by providing the small compatibility layer
// here.  Dedicated internal import symbols name the exact msvcrt export even
// when a native archive member also carries an inline UCRT definition of a
// public name (libtiff does this for `sscanf`).
static CprimeOutSym* cprime_link_crt_import(CprimeObj* o, cstr internal, cstr dll,
                                    cstr export_name) {
  CprimeOutSym* s = cprime_obj_sym(o, internal);
  if (!s) return 0;
  s->import_dll_name = dll;
  s->import_name = export_name;
  return s;
}

static void cprime_link_emit_call(CprimeObj* o, CprimeOutSym* target) {
  CprimeBuf* b = &o->sec[CPRIME_SEC_TEXT];
  cprime_emit_byte(b, 0xE8);
  cprime_obj_reloc_add(o, b->n, CPRIME_REL_REL32, CPRIME_SEC_TEXT, target->index, -4);
  cprime_emit_u32(b, 0);
}

static int cprime_link_sym_referenced(CprimeObj* o, CprimeOutSym* s) {
  if (!o || !s) return 0;
  for (u32 i = 0; i < o->nrel; i++) {
    if (o->rel[i].sym == s->index) return 1;
  }
  return 0;
}

static CprimeOutSym* cprime_link_compat_begin(CprimeObj* o, cstr name) {
  CprimeOutSym* s = cprime_obj_sym_find(o, name);
  if (!s || s->defined || !cprime_link_sym_referenced(o, s)) return 0;
  s->section = CPRIME_SEC_TEXT;
  s->offset = o->sec[CPRIME_SEC_TEXT].n;
  s->defined = 1;
  s->is_func = 1;
  s->is_global = 1;
  return s;
}

// Emit the adapters only when the merged image actually refers to them.  They
// are all straight-line leaf wrappers around explicit msvcrt imports, so their
// machine code is deliberately small and local to the image writer.
static int cprime_link_emit_crt_compat(CprimeObj* o) {
  CprimeBuf* b = &o->sec[CPRIME_SEC_TEXT];

  // int __stdio_common_vfprintf(options, FILE *stream, const char *format,
  //                             locale, va_list ap)
  //   -> int vfprintf(FILE *stream, const char *format, va_list ap)
  {
    CprimeOutSym* s = cprime_link_compat_begin(o, "__stdio_common_vfprintf");
    if (s) {
      CprimeOutSym* vf = cprime_link_crt_import(
        o, "__cprime_msvcrt_vfprintf", "msvcrt", "vfprintf");
      if (!vf) return 0;
      x_mov_rr(b, X_10, X_8);
      x_mov_rm(b, X_8, X_SP, 0x28);
      x_mov_rr(b, X_CX, X_DX);
      x_mov_rr(b, X_DX, X_10);
      x_sub_ri(b, X_SP, 0x28);
      cprime_link_emit_call(o, vf);
      x_add_ri(b, X_SP, 0x28);
      x_ret(b);
      s->size = (u32)(b->n - s->offset);
    }
  }

  // int __stdio_common_vsprintf(options, char *buffer, size_t count,
  //                             const char *format, locale, va_list ap)
  //   -> int _vsnprintf(char *buffer, size_t count, const char *format, va_list)
  {
    CprimeOutSym* s = cprime_link_compat_begin(o, "__stdio_common_vsprintf");
    if (s) {
      CprimeOutSym* vs = cprime_link_crt_import(
        o, "__cprime_msvcrt_vsnprintf", "msvcrt", "_vsnprintf");
      if (!vs) return 0;
      x_mov_rr(b, X_10, X_9);
      x_mov_rm(b, X_9, X_SP, 0x30);
      x_mov_rr(b, X_CX, X_DX);
      x_mov_rr(b, X_DX, X_8);
      x_mov_rr(b, X_8, X_10);
      x_sub_ri(b, X_SP, 0x28);
      cprime_link_emit_call(o, vs);
      x_add_ri(b, X_SP, 0x28);
      x_ret(b);
      s->size = (u32)(b->n - s->offset);
    }
  }

  // msvcrt has no vsscanf, but on Windows x64 a varargs list is a contiguous
  // array of eight-byte argument slots: the next registers followed by the
  // caller's stack arguments.  Re-shape that array as a variadic call to
  // msvcrt's sscanf.  Sixteen forwarded arguments cover the CL format surface
  // with ample margin.
  {
    CprimeOutSym* s = cprime_link_compat_begin(o, "__stdio_common_vsscanf");
    if (s) {
      CprimeOutSym* ss = cprime_link_crt_import(
        o, "__cprime_msvcrt_sscanf", "msvcrt", "sscanf");
      if (!ss) return 0;
      enum { CPRIME_SCAN_FORWARD = 16 };
      x_mov_rm(b, X_10, X_SP, 0x30);       // r10 = va_list
      x_mov_rr(b, X_11, X_9);              // r11 = format
      x_mov_rr(b, X_CX, X_DX);             // rcx = input
      x_mov_rr(b, X_DX, X_11);             // rdx = format
      x_mov_rm(b, X_8, X_10, 0);           // first two varargs
      x_mov_rm(b, X_9, X_10, 8);
      // 32 bytes of shadow space plus CPRIME_SCAN_FORWARD stack slots.  The extra
      // eight bytes keep RSP 16-byte aligned before the call.
      i32 frame = 0x28 + CPRIME_SCAN_FORWARD * 8;
      x_sub_ri(b, X_SP, frame);
      for (u32 i = 0; i < CPRIME_SCAN_FORWARD; i++) {
        x_mov_rm(b, X_11, X_10, (i32)(16 + i * 8));
        x_mov_mr(b, X_SP, (i32)(0x20 + i * 8), X_11);
      }
      cprime_link_emit_call(o, ss);
      x_add_ri(b, X_SP, frame);
      x_ret(b);
      s->size = (u32)(b->n - s->offset);
    }
  }

  // FILE *__acrt_iob_func(unsigned index): msvcrt's __iob_func() returns the
  // base of its legacy FILE array, whose stride is the classic 48-byte
  // _iobuf.
  {
    CprimeOutSym* s = cprime_link_compat_begin(o, "__acrt_iob_func");
    if (s) {
      CprimeOutSym* iob = cprime_link_crt_import(
        o, "__cprime_msvcrt_iob_func", "msvcrt", "__iob_func");
      if (!iob) return 0;
      x_sub_ri(b, X_SP, 0x28);
      x_mov_mr(b, X_SP, 0x20, X_CX);
      cprime_link_emit_call(o, iob);
      x_mov_rm(b, X_CX, X_SP, 0x20);
      x_imul_ri(b, X_CX, 0x30);
      x_add_rr(b, X_AX, X_CX);
      x_add_ri(b, X_SP, 0x28);
      x_ret(b);
      s->size = (u32)(b->n - s->offset);
    }
  }

  // long long _ftelli64(FILE *stream): msvcrt exposes the 64-bit descriptor
  // position and the stream's descriptor, but not the combined spelling.
  {
    CprimeOutSym* s = cprime_link_compat_begin(o, "_ftelli64");
    if (s) {
      CprimeOutSym* fd = cprime_link_crt_import(
        o, "__cprime_msvcrt_fileno", "msvcrt", "_fileno");
      CprimeOutSym* tell = cprime_link_crt_import(
        o, "__cprime_msvcrt_telli64", "msvcrt", "_telli64");
      if (!fd || !tell) return 0;
      x_sub_ri(b, X_SP, 0x28);
      cprime_link_emit_call(o, fd);
      x_mov_rr(b, X_CX, X_AX);
      cprime_link_emit_call(o, tell);
      x_add_ri(b, X_SP, 0x28);
      x_ret(b);
      s->size = (u32)(b->n - s->offset);
    }
  }

  // wchar_t *wmemcpy(wchar_t *dst, const wchar_t *src, size_t count):
  // Windows wchar_t is two bytes, while msvcrt exports the byte-oriented
  // memcpy entry point.  Preserve the returned destination across that call.
  {
    CprimeOutSym* s = cprime_link_compat_begin(o, "wmemcpy");
    if (s) {
      CprimeOutSym* mc = cprime_link_crt_import(
        o, "__cprime_msvcrt_memcpy", "msvcrt", "memcpy");
      if (!mc) return 0;
      x_sub_ri(b, X_SP, 0x28);
      x_mov_mr(b, X_SP, 0x20, X_CX);
      x_add_rr(b, X_8, X_8);
      cprime_link_emit_call(o, mc);
      x_mov_rm(b, X_AX, X_SP, 0x20);
      x_add_ri(b, X_SP, 0x28);
      x_ret(b);
      s->size = (u32)(b->n - s->offset);
    }
  }

  // __m128d __vdecl_sin2(__m128d): MSVC's auto-vectorizer emits this helper
  // for a loop of two `sin(double)` calls.  The DLL CRT has only the scalar
  // entry point, so apply it to each lane and pack the pair back for the
  // caller.  Soloud's static library uses this in its synthesis path.
  {
    CprimeOutSym* s = cprime_link_compat_begin(o, "__vdecl_sin2");
    if (s) {
      CprimeOutSym* sin_fn = cprime_link_crt_import(
        o, "__cprime_msvcrt_sin", "msvcrt", "sin");
      if (!sin_fn) return 0;
      x_sub_ri(b, X_SP, 0x38);
      static const u8 save_pair[] = {
        0x66, 0x0F, 0x11, 0x44, 0x24, 0x20  // movupd [rsp+20h], xmm0
      };
      for (u32 i = 0; i < sizeof(save_pair); i++) cprime_emit_byte(b, save_pair[i]);
      static const u8 upper_lane[] = {
        0x66, 0x0F, 0x15, 0xC0              // unpckhpd xmm0, xmm0
      };
      for (u32 i = 0; i < sizeof(upper_lane); i++) cprime_emit_byte(b, upper_lane[i]);
      cprime_link_emit_call(o, sin_fn);
      static const u8 save_upper[] = {
        0xF2, 0x0F, 0x11, 0x44, 0x24, 0x28  // movsd [rsp+28h], xmm0
      };
      for (u32 i = 0; i < sizeof(save_upper); i++) cprime_emit_byte(b, save_upper[i]);
      static const u8 load_lower[] = {
        0xF2, 0x0F, 0x10, 0x44, 0x24, 0x20  // movsd xmm0, [rsp+20h]
      };
      for (u32 i = 0; i < sizeof(load_lower); i++) cprime_emit_byte(b, load_lower[i]);
      cprime_link_emit_call(o, sin_fn);
      static const u8 load_upper[] = {
        0x66, 0x0F, 0x16, 0x44, 0x24, 0x28  // movhpd xmm0, [rsp+28h]
      };
      for (u32 i = 0; i < sizeof(load_upper); i++) cprime_emit_byte(b, load_upper[i]);
      x_add_ri(b, X_SP, 0x38);
      x_ret(b);
      s->size = (u32)(b->n - s->offset);
    }
  }
  return 1;
}

// --- the image -------------------------------------------------------------

static void pe16(CprimeBuf* b, u16 v) {
  cprime_emit_byte(b, (u8)v);
  cprime_emit_byte(b, (u8)(v >> 8));
}
static void pe32(CprimeBuf* b, u32 v) { cprime_emit_u32(b, v); }
static void pe64(CprimeBuf* b, u64 v) {
  for (u32 i = 0; i < 8; i++) cprime_emit_byte(b, (u8)(v >> (8 * i)));
}
static void pe_zeros(CprimeBuf* b, u32 n) { cprime_emit_zeros(b, n); }

static void pe_cstr(CprimeBuf* b, cstr s, u32 cap) {
  u32 n = 0;
  for (; s[n] && n + 1 < cap; n++) cprime_emit_byte(b, (u8)s[n]);
  for (; n < cap; n++) cprime_emit_byte(b, 0);
}

struct PeSecInfo {
  cstr name;
  u32  vsize;
  u32  vaddr;
  u32  raw_size;
  u32  raw_ptr;
  u32  characteristics;
  CprimeBuf* data;
};

// --- the object file (`-c`) --------------------------------------------------
//
// A *translation unit*, not an image: the sections the emitter filled, a COFF
// symbol table, and the relocations the emitter recorded - with **no startup and
// no entry point**, and with every symbol the unit does not define left
// undefined, which is the whole point of a companion file
// (`Classes/pass/static_member_linkage_other.cpp` defines what its partner
// declares, and neither has a `main`).  A real linker consumes this; cprime's own
// `-o`/`-run` path is untouched and still writes an image.
static void coff_u16(CprimeBuf* b, u32 v) {
  cprime_emit_byte(b, (u8)v);
  cprime_emit_byte(b, (u8)(v >> 8));
}

static void coff_u32(CprimeBuf* b, u32 v) { cprime_emit_u32(b, v); }

static void coff_u64(CprimeBuf* b, u64 v) {
  for (u32 i = 0; i < 8; i++) cprime_emit_byte(b, (u8)(v >> (8 * i)));
}

static int cprime_obj_write_coff(CprimeObj* o, cstr path, cstr* err_out) {
  *err_out = 0;
  static const cstr sec_name[CPRIME_SEC_MAX] = {
    0, ".text", ".rdata", ".data", ".bss", ".rsrc", ".drectve"
  };
  // Bits 20..23 hold log2(alignment)+1.  16-byte sections cover the x64
  // natural alignment of every object cprime emits; leaving the field at zero
  // made static objects in the second translation unit start at a one-byte
  // boundary when the linker combined sections, even though each object's
  // offsets assumed its declared alignment.
  static const u32 sec_chars[CPRIME_SEC_MAX] = {
    0, 0x60500020u, 0x40500040u, 0xC0500040u, 0xC0500080u, 0x40000040u,
    0x00100A00u
  };
  // The sections that exist, in a fixed order, and each one's COFF number
  // (1-based; 0 means "this module has no such section").
  u32 order[CPRIME_SEC_MAX];
  u32 secmap[CPRIME_SEC_MAX];
  u32 nsec = 0;
  for (u32 s = 1; s < CPRIME_SEC_MAX; s++) secmap[s] = 0;
  for (u32 s = CPRIME_SEC_TEXT; s < CPRIME_SEC_MAX; s++) {
    if (!o->sec[s].n && s != CPRIME_SEC_TEXT) continue;    // always keep .text
    order[nsec] = s;
    secmap[s] = nsec + 1;
    nsec++;
  }
  // Relocations per section.
  u32 nrel[CPRIME_SEC_MAX];
  for (u32 s = 0; s < CPRIME_SEC_MAX; s++) nrel[s] = 0;
  for (u32 i = 0; i < o->nrel; i++) {
    CprimeReloc* r = &o->rel[i];
    if (r->section < CPRIME_SEC_MAX && secmap[r->section]) nrel[r->section]++;
  }
  // The addends live in the section bytes: a COFF REL32 is measured from the end
  // of the field, so the emitter's `-4` becomes a zero field (and any other
  // addend shifts by the same four bytes).
  for (u32 i = 0; i < o->nrel; i++) {
    CprimeReloc* r = &o->rel[i];
    if (r->section >= CPRIME_SEC_MAX || !secmap[r->section]) continue;
    CprimeBuf* b = &o->sec[r->section];
    if (r->kind == CPRIME_REL_REL32) cprime_patch_u32(b, r->at, (u32)(r->addend + 4));
    else if (r->kind == CPRIME_REL_ABS64) cprime_patch_u64(b, r->at, (u64)r->addend);
  }
  // The string table: COFF names longer than eight bytes live here, and the
  // four-byte size includes itself.
  CprimeBuf str;
  cprime_buf_init(&str, o->arena, 0, 0);
  while (str.cap < 4096) cprime_buf_grow(&str);
  while (str.n < 4) cprime_emit_byte(&str, 0);
  CprimeBuf body;
  cprime_buf_init(&body, o->arena, 0, 0);
  while (body.cap < (1 << 16)) cprime_buf_grow(&body);
  // Layout: headers, section data, relocations, symbols, string table.
  u32 header_bytes = 20 + 40 * nsec;
  u64 at = header_bytes;
  u64 data_at[CPRIME_SEC_MAX];
  u32 raw_len[CPRIME_SEC_MAX];
  for (u32 i = 0; i < nsec; i++) {
    u32 s = order[i];
    // COFF stores an uninitialized section's size in SizeOfRawData with a null
    // file pointer.  Writing zero here discarded the size of `.bss`, so the
    // linker allocated one byte for every object's globals while references
    // still used their real offsets into following sections.
    raw_len[i] = (u32)o->sec[s].n;
    if (raw_len[i] && s != CPRIME_SEC_BSS) {
      at = cprime_align_up(at, 4);
      data_at[i] = at;
      at += raw_len[i];
    } else {
      data_at[i] = 0;
    }
  }
  u64 rel_at[CPRIME_SEC_MAX];
  for (u32 i = 0; i < nsec; i++) {
    u32 s = order[i];
    if (!nrel[s]) { rel_at[i] = 0; continue; }
    at = cprime_align_up(at, 4);
    rel_at[i] = at;
    at += (u64)nrel[s] * 10;
  }
  u64 sym_at = cprime_align_up(at, 4);
  u32* sym_map = (u32*)cprime_alloc(o->arena, (u64)(o->nsyms + 1) * sizeof(u32), 4);
  if (!sym_map) { *err_out = "out of memory while writing an object"; return 0; }
  u64 nsyms = 0;
  for (u32 i = 0; i < o->nsyms; i++) {
    CprimeOutSym* s = o->syms[i];
    sym_map[i] = (u32)nsyms;
    nsyms++;
    if (s->defined && s->is_func && s->section >= 1 && s->section < CPRIME_SEC_MAX)
      nsyms++;
  }
  at = sym_at + nsyms * 18;
  u64 str_at = at;
  // Write the headers.
  CprimeBuf f;
  cprime_buf_init(&f, o->arena, 0, 0);
  while (f.cap < at + str.n + 64) cprime_buf_grow(&f);
  coff_u16(&f, 0x8664);          // IMAGE_FILE_MACHINE_AMD64
  coff_u16(&f, nsec);
  coff_u32(&f, 0);               // TimeDateStamp: deterministic output
  coff_u32(&f, (u32)sym_at);
  coff_u32(&f, (u32)nsyms);
  coff_u16(&f, 0);               // SizeOfOptionalHeader: an object has none
  coff_u16(&f, 0);               // Characteristics
  for (u32 i = 0; i < nsec; i++) {
    u32 s = order[i];
    cstr nm = sec_name[s];
    u32 k = 0;
    for (; nm[k] && k < 8; k++) cprime_emit_byte(&f, (u8)nm[k]);
    for (; k < 8; k++) cprime_emit_byte(&f, 0);
    coff_u32(&f, 0);                          // VirtualSize
    coff_u32(&f, 0);                          // VirtualAddress
    coff_u32(&f, raw_len[i]);                 // SizeOfRawData
    coff_u32(&f, (u32)data_at[i]);            // PointerToRawData
    coff_u32(&f, (u32)rel_at[i]);             // PointerToRelocations
    coff_u32(&f, 0);                          // PointerToLinenumbers
    coff_u16(&f, nrel[s]);                    // NumberOfRelocations
    coff_u16(&f, 0);                          // NumberOfLinenumbers
    coff_u32(&f, sec_chars[s]);               // Characteristics
  }
  // Section bytes.
  for (u32 i = 0; i < nsec; i++) {
    u32 s = order[i];
    if (!raw_len[i] || s == CPRIME_SEC_BSS) continue;
    while (f.n < data_at[i]) cprime_emit_byte(&f, 0);
    for (u64 q = 0; q < raw_len[i]; q++) cprime_emit_byte(&f, o->sec[s].p[q]);
  }
  // Relocations.
  for (u32 i = 0; i < nsec; i++) {
    u32 s = order[i];
    if (!nrel[s]) continue;
    while (f.n < rel_at[i]) cprime_emit_byte(&f, 0);
    for (u32 q = 0; q < o->nrel; q++) {
      CprimeReloc* r = &o->rel[q];
      if (r->section != s) continue;
      coff_u32(&f, (u32)r->at);
      coff_u32(&f, sym_map[r->sym]);
      u32 kind = 0;
      if (r->kind == CPRIME_REL_ABS64) kind = 0x0001;
      else if (r->kind == CPRIME_REL_ABS32) kind = 0x0002;
      else if (r->kind == CPRIME_REL_ADDR32NB) kind = 0x0003;
      else if (r->kind == CPRIME_REL_REL32) kind = 0x0004;
      else if (r->kind >= CPRIME_REL_REL32_1 && r->kind <= CPRIME_REL_REL32_5)
        kind = 0x0005 + (r->kind - CPRIME_REL_REL32_1);
      else if (r->kind == CPRIME_REL_SECTION) kind = 0x000A;
      else if (r->kind == CPRIME_REL_SECREL) kind = 0x000B;
      coff_u16(&f, kind);
    }
  }
  // Symbols.
  while (f.n < sym_at) cprime_emit_byte(&f, 0);
  for (u32 i = 0; i < o->nsyms; i++) {
    CprimeOutSym* s = o->syms[i];
    cstr nm = s->name ? s->name : "";
    u32 len = 0;
    while (nm[len]) len++;
    if (len <= 8) {
      for (u32 q = 0; q < len; q++) cprime_emit_byte(&f, (u8)nm[q]);
      for (u32 q = len; q < 8; q++) cprime_emit_byte(&f, 0);
    } else {
      coff_u32(&f, 0);
      coff_u32(&f, (u32)str.n);
      for (u32 q = 0; q < len; q++) cprime_emit_byte(&str, (u8)nm[q]);
      cprime_emit_byte(&str, 0);
    }
    int defined = s->section != CPRIME_SEC_MAX && s->section >= 1 && s->section < CPRIME_SEC_MAX
                  && s->defined;
    coff_u32(&f, defined ? (u32)s->offset : 0);            // Value
    coff_u16(&f, defined ? (u32)secmap[s->section] : 0);   // SectionNumber
    coff_u16(&f, s->is_func ? 0x20 : 0);                   // Type
    cprime_emit_byte(&f, (u8)(s->is_global ? 2 : 3));          // StorageClass
    u8 aux = (u8)(defined && s->is_func ? 1 : 0);
    cprime_emit_byte(&f, aux);                                 // NumberOfAuxSymbols
    if (aux) {
      // Function definition auxiliary record.  The linker uses TotalSize to
      // distinguish reachable functions from dead inline bodies after
      // separate compilation.
      coff_u32(&f, 0);                                     // TagIndex
      coff_u32(&f, s->size);                               // TotalSize
      coff_u32(&f, 0);                                     // PointerToLinenumber
      coff_u32(&f, 0);                                     // PointerToNextFunction
      coff_u16(&f, 0);                                     // TvIndex
    }
  }
  // The string table (its four-byte size includes itself).
  cprime_patch_u32(&str, 0, (u32)str.n);
  while (f.n < str_at) cprime_emit_byte(&f, 0);
  for (u64 q = 0; q < str.n; q++) cprime_emit_byte(&f, str.p[q]);
  if (f.cap < f.n + 4) cprime_buf_grow(&f);
  cprime_emit_u32(&f, 0);            // pad
  if (!cprime_write_file(path, f.p, f.n)) { *err_out = "the object could not be written"; return 0; }
  return 1;
}

struct CprimeLinkSpan {
  u64 off;
  u64 end;
  u32 sym;
};

static int cprime_link_span_less(const CprimeLinkSpan* a, const CprimeLinkSpan* b) {
  if (a->off != b->off) return a->off < b->off;
  if (a->end != b->end) return a->end < b->end;
  return a->sym < b->sym;
}

static void cprime_link_span_sort(CprimeLinkSpan* a, u32 n) {
  // Heapsort keeps the linker free of recursive stack use and has no
  // allocation or runtime dependency.
  for (u32 start = n / 2; start > 0; start--) {
    u32 i = start - 1;
    for (;;) {
      u32 l = i * 2 + 1;
      if (l >= n) break;
      u32 best = l;
      u32 r = l + 1;
      if (r < n && cprime_link_span_less(&a[best], &a[r])) best = r;
      if (!cprime_link_span_less(&a[i], &a[best])) break;
      CprimeLinkSpan t = a[i]; a[i] = a[best]; a[best] = t;
      i = best;
    }
  }
  for (u32 end = n; end > 1; end--) {
    CprimeLinkSpan t = a[0]; a[0] = a[end - 1]; a[end - 1] = t;
    u32 i = 0;
    for (;;) {
      u32 l = i * 2 + 1;
      if (l >= end - 1) break;
      u32 best = l;
      u32 r = l + 1;
      if (r < end - 1 && cprime_link_span_less(&a[best], &a[r])) best = r;
      if (!cprime_link_span_less(&a[i], &a[best])) break;
      CprimeLinkSpan u = a[i]; a[i] = a[best]; a[best] = u;
      i = best;
    }
  }
}

static void cprime_link_mark_sym(CprimeObj* o, u8* live, u32* queue, u32* tail,
                             u32 sym) {
  if (sym >= o->nsyms) return;
  CprimeOutSym* s = o->syms[sym];
  while (s && s->weak_target && !s->defined) s = s->weak_target;
  if (!s || s->index >= o->nsyms || live[s->index]) return;
  live[s->index] = 1;
  if (s->defined && s->is_func && s->section == CPRIME_SEC_TEXT && *tail < o->nsyms)
    queue[(*tail)++] = s->index;
}

// Mark the relocations that can execute.  Objects from C++ headers contain
// inline functions the program never calls, and a whole-object pull otherwise
// makes every dependency named inside them mandatory.  CL's Assimp object has
// exactly that shape: the reachable importer uses Assimp's C API, while an
// unused sample function constructs aiScene through a C++ ABI we do not bind.
// Reachability starts at the entry point; every data relocation remains live
// because vtables and constructor tables reach functions through data.
static int cprime_link_mark_live(CprimeLink* k, cstr entry_name) {
  CprimeObj* o = k->obj;
  if (!o->nrel) return 1;
  u8* keep = (u8*)cprime_alloc0(o->arena, o->nrel, 1);
  u8* live = (u8*)cprime_alloc0(o->arena, o->nsyms + 1, 1);
  u32* queue = (u32*)cprime_alloc(o->arena, (u64)(o->nsyms + 1) * sizeof(u32), 8);
  u32* owner = (u32*)cprime_alloc(o->arena, (u64)o->nrel * sizeof(u32), 8);
  u32* next = (u32*)cprime_alloc(o->arena, (u64)o->nrel * sizeof(u32), 8);
  if (!keep || !live || !queue || !owner || !next) return 0;
  k->keep_rel = keep;

  u32 nspan = 0;
  for (u32 i = 0; i < o->nsyms; i++) {
    CprimeOutSym* s = o->syms[i];
    if (s->defined && s->is_func && s->section == CPRIME_SEC_TEXT && s->size)
      nspan++;
  }
  CprimeLinkSpan* spans = 0;
  u32* span_of_sym = 0;
  u32* head = 0;
  if (nspan) {
    spans = (CprimeLinkSpan*)cprime_alloc(o->arena, (u64)nspan * sizeof(CprimeLinkSpan), 8);
    span_of_sym = (u32*)cprime_alloc(o->arena, (u64)(o->nsyms + 1) * sizeof(u32), 8);
    head = (u32*)cprime_alloc(o->arena, (u64)nspan * sizeof(u32), 8);
    if (!spans || !span_of_sym || !head) return 0;
    for (u32 i = 0; i <= o->nsyms; i++) span_of_sym[i] = 0xFFFFFFFFu;
    u32 at = 0;
    for (u32 i = 0; i < o->nsyms; i++) {
      CprimeOutSym* s = o->syms[i];
      if (!s->defined || !s->is_func || s->section != CPRIME_SEC_TEXT || !s->size)
        continue;
      spans[at].off = s->offset;
      spans[at].end = s->offset + s->size;
      spans[at].sym = i;
      span_of_sym[i] = at;
      head[at] = 0xFFFFFFFFu;
      at++;
    }
    cprime_link_span_sort(spans, nspan);
    for (u32 i = 0; i < nspan; i++) span_of_sym[spans[i].sym] = i;
  }

  u32 tail = 0;
  CprimeOutSym* entry = cprime_obj_sym_find(o, entry_name);
  if (entry) cprime_link_mark_sym(o, live, queue, &tail, entry->index);
  for (u32 i = 0; i < o->nsyms; i++) {
    CprimeOutSym* s = o->syms[i];
    if (s->defined && s->is_func && s->section == CPRIME_SEC_TEXT
        && ((cprime_eq_n(s->name, "__cprime_init", 13)
             && (!s->name[13] || s->name[13] == '$'))
            || (cprime_eq_n(s->name, "__cprime_fini", 13)
                && (!s->name[13] || s->name[13] == '$'))))
      cprime_link_mark_sym(o, live, queue, &tail, i);
  }

  for (u32 i = 0; i < o->nrel; i++) {
    CprimeReloc* r = &o->rel[i];
    owner[i] = 0xFFFFFFFFu;
    next[i] = 0xFFFFFFFFu;
    if (r->section != CPRIME_SEC_TEXT) {
      keep[i] = 1;
      cprime_link_mark_sym(o, live, queue, &tail, r->sym);
      continue;
    }
    if (!nspan) {
      keep[i] = 1;
      cprime_link_mark_sym(o, live, queue, &tail, r->sym);
      continue;
    }
    u32 lo = 0, hi = nspan;
    while (lo < hi) {
      u32 mid = lo + (hi - lo) / 2;
      if (spans[mid].off <= r->at) lo = mid + 1;
      else hi = mid;
    }
    if (lo) {
      u32 si = lo - 1;
      if (r->at < spans[si].end) {
        owner[i] = si;
        next[i] = head[si];
        head[si] = i;
        continue;
      }
    }
    keep[i] = 1;
    cprime_link_mark_sym(o, live, queue, &tail, r->sym);
  }

  u32 qi = 0;
  while (qi < tail) {
    u32 sym = queue[qi++];
    u32 si = (span_of_sym && sym < o->nsyms) ? span_of_sym[sym] : 0xFFFFFFFFu;
    if (si == 0xFFFFFFFFu) continue;
    for (u32 r = head[si]; r != 0xFFFFFFFFu; r = next[r]) {
      keep[r] = 1;
      cprime_link_mark_sym(o, live, queue, &tail, o->rel[r].sym);
    }
  }
  return 1;
}

// Writes the module as a Windows executable.  `libs` are the libraries to
// resolve against, `entry` the symbol the loader starts at.
static int cprime_obj_write_exe(CprimeLink* k, cstr path, cstr* libs, u32 nlibs,
                            cstr entry_name, cstr* err_out) {
  CprimeObj* o = k->obj;
  *err_out = 0;

  if (nlibs == 0) {
    static cstr dflt[3] = {"kernel32", "msvcrt", "ucrtbase"};
    libs = dflt;
    nlibs = 3;
  }
  for (u32 i = 0; i < nlibs; i++) cprime_link_add_dll(k, libs[i]);
  // Import libraries supply some of these as short-import objects, while
  // objects from third-party static libraries also reference IAT names such
  // as __imp_LoadLibraryA directly.  Keep the process/runtime DLLs available
  // even when other libraries were named explicitly.
  cprime_link_add_dll(k, "kernel32");
  cprime_link_add_dll(k, "msvcrt");
  cprime_link_add_dll(k, "ucrtbase");
  if (cprime_obj_sym_find(o, "CommandLineToArgvW"))
    cprime_link_add_dll(k, "shell32");
  {
    // kernel32 exports the capture entry under its NT spelling; Win32's
    // CaptureStackBackTrace is the same x64 ABI and forwarding name.
    CprimeOutSym* cs = cprime_obj_sym(o, "CaptureStackBackTrace");
    if (cs && !cs->defined && !cs->import_dll_name) {
      cs->import_dll_name = "kernel32";
      cs->import_name = "RtlCaptureStackBackTrace";
    }
  }

  CprimeOutSym* entry = cprime_obj_sym(o, entry_name);
  if (!entry) { *err_out = "no entry point"; return 0; }
  entry->defined = 1;

  // Symbols the Microsoft x64 toolchain provides to an image rather than to
  // an object file.  The security and GS hooks are no-ops here: static
  // libraries compiled by MSVC reference them, but their normal exception
  // path never enters these checks.
  {
    CprimeOutSym* ib = cprime_obj_sym(o, "__ImageBase");
    if (!ib->defined) {
      ib->section = CPRIME_SEC_MAX;
      ib->offset = 0;
      ib->defined = 1;
      ib->is_global = 1;
    }
    static const u8 ret[] = { 0xC3 };
    static const cstr funcs[] = {
      "__security_check_cookie", "__GSHandlerCheck", "__report_rangecheckfailure"
    };
    for (u32 i = 0; i < 3; i++) {
      CprimeOutSym* s = cprime_obj_sym(o, funcs[i]);
      if (s->defined) continue;
      u64 at = cprime_obj_sec_append(o, CPRIME_SEC_TEXT, ret, 1, 1);
      s->section = CPRIME_SEC_TEXT;
      s->offset = at;
      s->size = 1;
      s->defined = 1;
      s->is_func = 1;
      s->is_global = 1;
    }
    static const u8 cookie[8] = {
      0x32, 0xA2, 0xDF, 0x2D, 0x99, 0x2B, 0x00, 0x00
    };
    static const u8 complement[8] = {
      0xCD, 0x5D, 0x20, 0xD2, 0x66, 0xD4, 0xFF, 0xFF
    };
    static const u8 isa[4] = { 6, 0, 0, 0 };
    static const u8 one[4] = { 1, 0, 0, 0 };
    struct { cstr name; const u8* p; u32 n; } data[] = {
      { "__security_cookie", cookie, 8 },
      { "__security_cookie_complement", complement, 8 },
      { "__isa_available", isa, 4 },
      { "_fltused", one, 4 }
    };
    for (u32 i = 0; i < 4; i++) {
      CprimeOutSym* s = cprime_obj_sym(o, data[i].name);
      if (s->defined) continue;
      u64 at = cprime_obj_sec_append(o, CPRIME_SEC_DATA, data[i].p, data[i].n, data[i].n);
      s->section = CPRIME_SEC_DATA;
      s->offset = at;
      s->size = data[i].n;
      s->defined = 1;
      s->is_global = 1;
    }
  }
  // More symbols an MSVC-built static library expects the CRT or compiler
  // support object to provide.  The process already uses the DLL CRT and its
  // own entry point, so the single-thread initialization helpers are reduced
  // to their guard transitions and type_info's vtable points at the exported
  // MSVC run-time methods.
  {
    static const u8 thread_header[] = {
      0xC7, 0x01, 0xFF, 0xFF, 0xFF, 0xFF,   // mov dword ptr [rcx], -1
      0xC3                                   // ret
    };
    static const u8 thread_footer[] = {
      0xC7, 0x01, 0x00, 0x00, 0x00, 0x00,   // mov dword ptr [rcx], 0
      0xC3                                   // ret
    };
    struct { cstr name; const u8* code; u32 n; } funcs[] = {
      { "_Init_thread_header", thread_header, 7 },
      { "_Init_thread_footer", thread_footer, 7 }
    };
    for (u32 i = 0; i < 2; i++) {
      CprimeOutSym* s = cprime_obj_sym(o, funcs[i].name);
      if (s->defined) continue;
      u64 at = cprime_obj_sec_append(o, CPRIME_SEC_TEXT, funcs[i].code, funcs[i].n, 1);
      s->section = CPRIME_SEC_TEXT;
      s->offset = at;
      s->size = funcs[i].n;
      s->defined = 1;
      s->is_func = 1;
      s->is_global = 1;
      s->is_weak = 0;
      s->weak_target = 0;
    }
    static const u8 zero[4] = { 0, 0, 0, 0 };
    static const cstr data[] = { "_tls_index", "_Init_thread_epoch" };
    for (u32 i = 0; i < 2; i++) {
      CprimeOutSym* s = cprime_obj_sym(o, data[i]);
      if (s->defined) continue;
      u64 at = cprime_obj_sec_append(o, CPRIME_SEC_DATA, zero, 4, 4);
      s->section = CPRIME_SEC_DATA;
      s->offset = at;
      s->size = 4;
      s->defined = 1;
      s->is_global = 1;
      s->is_weak = 0;
      s->weak_target = 0;
    }
    CprimeOutSym* vt = cprime_obj_sym(o, "??_7type_info@@6B@");
    if (!vt->defined) {
      static const cstr vfns[] = {
        "??1type_info@@UEAA@XZ",
        "??8type_info@@QEBAHAEBV0@@Z",
        "??9type_info@@QEBAHAEBV0@@Z",
        "?before@type_info@@QEBAHAEBV1@@Z"
      };
      u8 zeros[32];
      for (u32 i = 0; i < 32; i++) zeros[i] = 0;
      u64 at = cprime_obj_sec_append(o, CPRIME_SEC_RDATA, zeros, 32, 8);
      vt->section = CPRIME_SEC_RDATA;
      vt->offset = at;
      vt->size = 32;
      vt->defined = 1;
      vt->is_global = 1;
      vt->is_weak = 0;
      vt->weak_target = 0;
      for (u32 i = 0; i < 4; i++) {
        CprimeOutSym* f = cprime_obj_sym(o, vfns[i]);
        cprime_obj_reloc_add(o, at + (u64)i * 8, CPRIME_REL_ABS64,
                         CPRIME_SEC_RDATA, f->index, 0);
      }
    }
  }

  if (!cprime_link_emit_crt_compat(o)) {
    *err_out = "out of memory while building CRT compatibility stubs";
    return 0;
  }

  if (!cprime_link_mark_live(k, entry_name)) {
    *err_out = "out of memory while marking live relocations";
    return 0;
  }

  cstr missing = 0;
  if (!cprime_link_resolve(k, &missing)) { *err_out = missing; return 0; }

  // --- the import directory ------------------------------------------------
  //
  // Built before the RVAs are known, in its own buffer, so that its size is
  // known when the sections are placed.
  CprimeBuf idata;
  cprime_buf_init(&idata, k->arena, 0, 0);
  while (idata.cap < 65536) cprime_buf_grow(&idata);

  // Per symbol: the hint/name entry's offset inside the import buffer.
  u64* name_off = (u64*)cprime_alloc0(k->arena, (o->nsyms + 1) * sizeof(u64), 8);
  u32* dll_of = (u32*)cprime_alloc0(k->arena, (o->nsyms + 1) * sizeof(u32), 8);
  for (u32 i = 0; i < o->nsyms; i++) dll_of[i] = o->syms[i]->import_dll;

  // Reserve the descriptor block: one per library plus the null terminator.
  u32 ndesc = 0;
  for (u32 d = 0; d < k->ndlls; d++) {
    int used = 0;
    for (u32 i = 0; i < o->nsyms; i++) if (dll_of[i] == d + 1) used = 1;
    if (used) ndesc++;
  }
  u32 desc_off = (u32)idata.n;
  for (u32 i = 0; i < (ndesc + 1) * 20; i++) cprime_emit_byte(&idata, 0);

  // Per library: the import lookup table, the address table and the names.
  u64* ilt_off = (u64*)cprime_alloc0(k->arena, (u64)(k->ndlls + 1) * sizeof(u64), 8);
  u64* iat_off = (u64*)cprime_alloc0(k->arena, (u64)(k->ndlls + 1) * sizeof(u64), 8);
  u64* name_tab_off = (u64*)cprime_alloc0(k->arena, (u64)(k->ndlls + 1) * sizeof(u64), 8);
  if (!ilt_off || !iat_off || !name_tab_off) {
    *err_out = "out of memory while writing the import table";
    return 0;
  }

  for (u32 d = 0; d < k->ndlls; d++) {
    u32 count = 0;
    for (u32 i = 0; i < o->nsyms; i++) if (dll_of[i] == d + 1) count++;
    if (!count) continue;

    u32 ilt = (u32)idata.n;
    for (u32 i = 0; i < count + 1; i++) pe64(&idata, 0);
    u32 iat = (u32)idata.n;
    for (u32 i = 0; i < count + 1; i++) pe64(&idata, 0);
    ilt_off[d] = ilt;
    iat_off[d] = iat;

    // The DLL name string.
    u64 name_at = idata.n;
    pe_cstr(&idata, k->dlls[d].name, (u32)cprime_len(k->dlls[d].name) + 1);
    while (idata.n & 1) cprime_emit_byte(&idata, 0);
    name_tab_off[d] = name_at;

    u32 slot = 0;
    for (u32 i = 0; i < o->nsyms; i++) {
      if (dll_of[i] != d + 1) continue;
      u64 hn = idata.n;
      pe16(&idata, 0);                       // hint
      cstr import_name = o->syms[i]->import_name
                         ? o->syms[i]->import_name : o->syms[i]->name;
      pe_cstr(&idata, import_name, (u32)cprime_len(import_name) + 1);
      while (idata.n & 1) cprime_emit_byte(&idata, 0);
      name_off[i] = hn;
      o->syms[i]->import_ord = slot;
      slot++;
    }
    k->dlls[d].first = 0;
    k->dlls[d].count = count;
  }

  // Every imported symbol gets a callable stub in .text: `jmp [rip + iat]`.
  // A `call` that a single pass already emitted is then a plain branch to the
  // stub, and the instruction form never had to be guessed at parse time.
  u64* stub_at = (u64*)cprime_alloc0(k->arena, (o->nsyms + 1) * sizeof(u64), 8);
  for (u32 i = 0; i < o->nsyms; i++) {
    CprimeOutSym* s = o->syms[i];
    if (!s->import_dll || s->is_import_ptr) continue;
    CprimeBuf* t = &o->sec[CPRIME_SEC_TEXT];
    stub_at[i] = t->n;
    cprime_emit_byte(t, 0xFF);
    cprime_emit_byte(t, 0x25);          // jmp qword ptr [rip + disp32]
    cprime_emit_u32(t, 0);              // patched once the IAT has an address
  }

  // --- section placement ---------------------------------------------------
  u64 base = 0x140000000ull;
  u64 sec_align = 0x1000;
  u64 file_align = 0x200;

  PeSecInfo si[7];
  u32 nsi = 0;

  si[nsi].name = ".text";  si[nsi].data = &o->sec[CPRIME_SEC_TEXT];
  si[nsi].characteristics = 0x60000020; nsi++;
  si[nsi].name = ".rdata"; si[nsi].data = &o->sec[CPRIME_SEC_RDATA];
  si[nsi].characteristics = 0x40000040; nsi++;
  si[nsi].name = ".data";  si[nsi].data = &o->sec[CPRIME_SEC_DATA];
  si[nsi].characteristics = 0xC0000040; nsi++;
  si[nsi].name = ".bss";   si[nsi].data = &o->sec[CPRIME_SEC_BSS];
  si[nsi].characteristics = 0xC0000080; nsi++;
  si[nsi].name = ".rsrc";  si[nsi].data = &o->sec[CPRIME_SEC_RSRC];
  si[nsi].characteristics = 0x40000040; nsi++;

  u32 rva = (u32)sec_align;
  for (u32 i = 0; i < nsi; i++) {
    CprimeBuf* b = si[i].data;
    u32 vsize = (u32)cprime_align_up(b->n ? b->n : 1, sec_align);
    si[i].vaddr = rva;
    si[i].vsize = vsize;
    rva += vsize;
  }
  u32 idata_rva = rva;
  u32 idata_vsize = (u32)cprime_align_up(idata.n ? idata.n : 1, sec_align);
  rva += idata_vsize;
  u32 reloc_rva = rva;

  // Fill the import descriptors, the two thunk arrays and the name entries now
  // that the import section has an address.
  u32 desc_slot = 0;
  for (u32 d = 0; d < k->ndlls; d++) {
    if (!k->dlls[d].count) continue;
    u32 desc_at = desc_off + desc_slot * 20;
    u32 ilt = idata_rva + (u32)ilt_off[d];
    u32 iat = idata_rva + (u32)iat_off[d];
    u32 nam = idata_rva + (u32)name_tab_off[d];
    cprime_patch_u32(&idata, desc_at + 0, ilt);
    cprime_patch_u32(&idata, desc_at + 4, 0);
    cprime_patch_u32(&idata, desc_at + 8, 0);
    cprime_patch_u32(&idata, desc_at + 12, nam);
    cprime_patch_u32(&idata, desc_at + 16, iat);
    k->dlls[d].desc_rva = idata_rva + desc_at;
    k->dlls[d].ilt_rva = ilt;
    k->dlls[d].iat_rva = iat;
    desc_slot++;
  }
  for (u32 i = 0; i < o->nsyms; i++) {
    CprimeOutSym* s = o->syms[i];
    if (!s->import_dll) continue;
    u32 d = s->import_dll - 1;
    u32 slot = s->import_ord;
    u32 hn_rva = idata_rva + (u32)name_off[i];
    cprime_patch_u64(&idata, ilt_off[d] + (u64)slot * 8, hn_rva);
    // The address table starts life holding the same name pointers as the
    // lookup table, which is what a bound image looks like and what the loader
    // expects to see before it writes the resolved addresses into it.
    cprime_patch_u64(&idata, iat_off[d] + (u64)slot * 8, hn_rva);
    // The symbol's address is its stub, and the stub reaches the IAT slot.
    u32 iat_slot = k->dlls[d].iat_rva + slot * 8;
    if (s->is_import_ptr) {
      s->section = CPRIME_SEC_MAX;
      s->offset = iat_slot;
      s->size = 8;
      s->defined = 1;
      continue;
    }
    u64 at = stub_at[i];
    i64 disp = (i64)iat_slot - (i64)(si[0].vaddr + at + 6);
    cprime_patch_u32(&o->sec[CPRIME_SEC_TEXT], at + 2, (u32)(i32)disp);
    s->section = CPRIME_SEC_TEXT;
    s->offset = at;
    s->size = 8;
    s->defined = 1;
  }

  // --- relocations ---------------------------------------------------------
  u32 reloc_bytes = 0;
  CprimeBuf reloc;
  cprime_buf_init(&reloc, k->arena, 0, 0);
  while (reloc.cap < 4096) cprime_buf_grow(&reloc);
  {
    u32 cur_page = 0xFFFFFFFFu;
    u32 block_count = 0;
    u64 block_size_at = 0;
    for (u32 i = 0; i < o->nrel; i++) {
      if (k->keep_rel && !k->keep_rel[i]) continue;
      CprimeReloc* r = &o->rel[i];
      if (r->kind != CPRIME_REL_ABS64) continue;
      if (r->section == CPRIME_SEC_TEXT) r->at += si[0].vaddr;
      else if (r->section == CPRIME_SEC_RDATA) r->at += si[1].vaddr;
      else if (r->section == CPRIME_SEC_DATA) r->at += si[2].vaddr;
      else if (r->section == CPRIME_SEC_RSRC) r->at += si[4].vaddr;
      else continue;
      u32 page = (u32)(r->at >> 12);
      u32 off = (u32)(r->at & 0xFFF);
      if (page != cur_page) {
        if (cur_page != 0xFFFFFFFFu) {
          cprime_patch_u32(&reloc, block_size_at, block_count * 2 + 8);
        }
        block_count = 0;
        cprime_emit_u32(&reloc, page * 0x1000);
        block_size_at = reloc.n;
        cprime_emit_u32(&reloc, 0);
        cur_page = page;
      }
      pe16(&reloc, (u16)((3u << 12) | off));
      block_count++;
    }
    if (cur_page != 0xFFFFFFFFu) {
      cprime_patch_u32(&reloc, block_size_at, block_count * 2 + 8);
    }
    reloc_bytes = (u32)reloc.n;
    si[5].name = ".idata"; si[5].data = &idata;
    si[5].characteristics = 0xC0000040;
    si[5].vaddr = idata_rva; si[5].vsize = idata_vsize;
    si[6].name = ".reloc"; si[6].data = &reloc;
    si[6].characteristics = 0x42000040;
    si[6].vaddr = reloc_rva;
    si[6].vsize = (u32)cprime_align_up(reloc.n ? reloc.n : 1, sec_align);
    nsi = 7;
    rva += si[6].vsize;
  }

  // Apply the relocations into the section bytes.
  {
    for (u32 i = 0; i < o->nrel; i++) {
      if (k->keep_rel && !k->keep_rel[i]) continue;
      CprimeReloc* r = &o->rel[i];
      if (r->section >= CPRIME_SEC_MAX || r->section == CPRIME_SEC_BSS) continue;
      u32 sec_rva = 0;
      if (r->section == CPRIME_SEC_TEXT) sec_rva = si[0].vaddr;
      else if (r->section == CPRIME_SEC_RDATA) sec_rva = si[1].vaddr;
      else if (r->section == CPRIME_SEC_DATA) sec_rva = si[2].vaddr;
      else if (r->section == CPRIME_SEC_RSRC) sec_rva = si[4].vaddr;
      else continue;

      CprimeOutSym* s = o->syms[r->sym];
      u32 ssec = s->section;
      u32 sym_rva;
      if (ssec == CPRIME_SEC_MAX) sym_rva = (u32)s->offset;
      else if (ssec == CPRIME_SEC_TEXT) sym_rva = si[0].vaddr + (u32)s->offset;
      else if (ssec == CPRIME_SEC_RDATA) sym_rva = si[1].vaddr + (u32)s->offset;
      else if (ssec == CPRIME_SEC_DATA) sym_rva = si[2].vaddr + (u32)s->offset;
      else if (ssec == CPRIME_SEC_BSS) sym_rva = si[3].vaddr + (u32)s->offset;
      else if (ssec == CPRIME_SEC_RSRC) sym_rva = si[4].vaddr + (u32)s->offset;
      else continue;

      CprimeBuf* b = &o->sec[r->section];
      u64 at = r->at;
      if (r->kind >= CPRIME_REL_REL32 && r->kind <= CPRIME_REL_REL32_5) {
        u32 patch = sec_rva + (u32)at;
        i64 disp = (i64)sym_rva - (i64)patch + r->addend;
        cprime_patch_u32(b, at, (u32)(i32)disp);
      } else if (r->kind == CPRIME_REL_ABS64) {
        // r->at was shifted into RVA space above; recover the section offset.
        u64 off = r->at - sec_rva;
        cprime_patch_u64(b, off, base + (u64)sym_rva + (u64)r->addend);
      } else if (r->kind == CPRIME_REL_ABS32) {
        cprime_patch_u32(b, at, (u32)(base + (u64)sym_rva + (u64)r->addend));
      } else if (r->kind == CPRIME_REL_ADDR32NB) {
        cprime_patch_u32(b, at, (u32)(sym_rva + r->addend));
      } else if (r->kind == CPRIME_REL_SECREL) {
        cprime_patch_u32(b, at, (u32)(s->offset + r->addend));
      } else if (r->kind == CPRIME_REL_SECTION) {
        u32 ord = 0;
        if (ssec == CPRIME_SEC_TEXT) ord = 1;
        else if (ssec == CPRIME_SEC_RDATA) ord = 2;
        else if (ssec == CPRIME_SEC_DATA) ord = 3;
        else if (ssec == CPRIME_SEC_BSS) ord = 4;
        else if (ssec == CPRIME_SEC_RSRC) ord = 5;
        cprime_patch_u32(b, at, ord + (u32)r->addend);
      }
    }
  }

  // --- headers and file offsets -------------------------------------------
  u32 header_size = 0x40 + 4 + 20 + 240 + 40 * nsi;
  header_size = (u32)cprime_align_up(header_size, file_align);

  u32 file_at = header_size;
  for (u32 i = 0; i < nsi; i++) {
    // Uninitialized data lives only in the image: no bytes in the file.
    int uninit = cprime_eq(si[i].name, ".bss");
    si[i].raw_size = uninit ? 0 : (u32)cprime_align_up(si[i].data->n, file_align);
    si[i].raw_ptr = uninit ? 0 : (si[i].data->n ? file_at : 0);
    file_at += si[i].raw_size;
  }

  u32 entry_rva = 0;
  if (entry->section == CPRIME_SEC_TEXT) entry_rva = si[0].vaddr + (u32)entry->offset;
  else { *err_out = "entry point is not in .text"; return 0; }

  u32 size_of_image = (u32)cprime_align_up(rva, sec_align);
  u32 size_of_code = si[0].vsize;
  u32 size_of_init = si[1].vsize + si[2].vsize;
  u32 size_of_uninit = si[3].vsize;

  CprimeBuf h;
  cprime_buf_init(&h, k->arena, 0, 0);
  while (h.cap < header_size + 4096) cprime_buf_grow(&h);

  // the DOS header
  cprime_emit_byte(&h, 'M'); cprime_emit_byte(&h, 'Z');
  pe_zeros(&h, 0x3A);
  pe32(&h, 0x40);                     // e_lfanew
  cprime_emit_byte(&h, 'P'); cprime_emit_byte(&h, 'E');
  cprime_emit_byte(&h, 0); cprime_emit_byte(&h, 0);

  pe16(&h, 0x8664);                   // Machine: x64
  pe16(&h, (u16)nsi);
  pe32(&h, 0);                        // TimeDateStamp
  pe32(&h, 0);                        // PointerToSymbolTable
  pe32(&h, 0);                        // NumberOfSymbols
  pe16(&h, 240);                      // SizeOfOptionalHeader
  pe16(&h, 0x0022);                   // EXECUTABLE_IMAGE | LARGE_ADDRESS_AWARE

  pe16(&h, 0x20B);                    // PE32+
  cprime_emit_byte(&h, 14);               // MajorLinkerVersion
  cprime_emit_byte(&h, 0);
  pe32(&h, size_of_code);
  pe32(&h, size_of_init);
  pe32(&h, size_of_uninit);
  pe32(&h, entry_rva);
  pe32(&h, si[0].vaddr);              // BaseOfCode
  pe64(&h, base);
  pe32(&h, sec_align);
  pe32(&h, file_align);
  pe16(&h, 6); pe16(&h, 0);           // OS version
  pe16(&h, 0); pe16(&h, 0);           // image version
  pe16(&h, 6); pe16(&h, 0);           // subsystem version
  pe32(&h, 0);                        // Win32VersionValue
  pe32(&h, size_of_image);
  pe32(&h, header_size);
  pe32(&h, 0);                        // CheckSum
  pe16(&h, 3);                        // Subsystem: console
  // The image is mapped at its preferred base: code reaches everything
  // RIP-relative, so it needs no loader fixups, and asking for ASLR with an
  // empty relocation section is a move the loader refuses.
  pe16(&h, 0x0100);                   // DllCharacteristics: NX_COMPAT
  pe64(&h, 0x800000);                 // stack reserve (8 MB, Windows default)
  pe64(&h, 0x1000);                   // stack commit
  pe64(&h, 0x100000);                 // heap reserve
  pe64(&h, 0x1000);                   // heap commit
  pe32(&h, 0);                        // LoaderFlags
  pe32(&h, 16);                       // NumberOfRvaAndSizes

  for (u32 i = 0; i < 16; i++) { pe32(&h, 0); pe32(&h, 0); }
  // import directory
  if (ndesc) {
    cprime_patch_u32(&h, 0x40 + 4 + 20 + 112 + 8, idata_rva + desc_off);
    cprime_patch_u32(&h, 0x40 + 4 + 20 + 112 + 12, ndesc * 20);
  }
  // resource directory
  if (o->sec[CPRIME_SEC_RSRC].n) {
    cprime_patch_u32(&h, 0x40 + 4 + 20 + 112 + 2 * 8, si[4].vaddr);
    cprime_patch_u32(&h, 0x40 + 4 + 20 + 112 + 2 * 8 + 4,
                 (u32)o->sec[CPRIME_SEC_RSRC].n);
  }
  // base relocation directory
  {
    u32 at = 0x40 + 4 + 20 + 112 + 5 * 8;
    cprime_patch_u32(&h, at, reloc_rva);
    cprime_patch_u32(&h, at + 4, reloc.n);
  }
  // import address table directory
  {
    u32 iat_rva = 0, iat_size = 0;
    for (u32 d = 0; d < k->ndlls; d++) {
      if (k->dlls[d].count && !iat_rva) iat_rva = k->dlls[d].iat_rva;
      iat_size += (k->dlls[d].count + 1) * 8;
    }
    u32 at = 0x40 + 4 + 20 + 112 + 12 * 8;
    cprime_patch_u32(&h, at, iat_rva);
    cprime_patch_u32(&h, at + 4, iat_size);
  }

  for (u32 i = 0; i < nsi; i++) {
    pe_cstr(&h, si[i].name, 8);
    pe32(&h, si[i].vsize);
    pe32(&h, si[i].vaddr);
    pe32(&h, si[i].raw_size);
    pe32(&h, si[i].raw_ptr);
    pe32(&h, 0); pe32(&h, 0);
    pe16(&h, 0); pe16(&h, 0);
    pe32(&h, si[i].characteristics);
  }
  while (h.n < header_size) cprime_emit_byte(&h, 0);

  // --- the file ------------------------------------------------------------
  u64 total = file_at;
  u8* image = (u8*)VirtualAlloc(0, total + 4096, CPRIME_MEM_COMMIT | CPRIME_MEM_RESERVE,
                                CPRIME_PAGE_READWRITE);
  if (!image) { *err_out = "out of memory"; return 0; }
  // The gaps between the headers and the sections are already zero: this is a
  // fresh commit and Windows hands out zero-filled pages, the same fact that
  // let cprime_alloc0 stop writing zeros byte by byte (cprime_arena.h).  The explicit
  // loop touched the whole file a second time before the real bytes arrived.
  for (u64 i = 0; i < h.n && i < header_size; i++) image[i] = h.p[i];
  for (u32 i = 0; i < nsi; i++) {
    if (!si[i].raw_ptr) continue;
    // Both sides are 8-aligned (the file offset is section-aligned and the
    // section buffer comes from the arena at 16), so the copy is a word at a
    // time with a byte tail - the section was being laid down one byte per
    // iteration.
    u8* dst = image + si[i].raw_ptr;
    const u8* src = si[i].data->p;
    u64 n = si[i].data->n;
    u64 k = 0;
    for (; k + 8 <= n; k += 8) {
      dst[k] = src[k]; dst[k + 1] = src[k + 1];
      dst[k + 2] = src[k + 2]; dst[k + 3] = src[k + 3];
      dst[k + 4] = src[k + 4]; dst[k + 5] = src[k + 5];
      dst[k + 6] = src[k + 6]; dst[k + 7] = src[k + 7];
    }
    for (; k < n; k++) dst[k] = src[k];
  }
  int ok = cprime_write_file(path, image, total);
  VirtualFree(image, 0, CPRIME_MEM_RELEASE);
  if (!ok) { *err_out = "cannot write the output file"; return 0; }
  return 1;
}

static void elf16(CprimeBuf* b, u16 v) {
  cprime_emit_byte(b, (u8)v);
  cprime_emit_byte(b, (u8)(v >> 8));
}

static void elf32(CprimeBuf* b, u32 v) { cprime_emit_u32(b, v); }

static void elf64(CprimeBuf* b, u64 v) {
  for (u32 i = 0; i < 8; i++) cprime_emit_byte(b, (u8)(v >> (8 * i)));
}

static void elf_patch64(CprimeBuf* b, u64 at, u64 v) {
  if (at + 8 > b->n) return;
  for (u32 i = 0; i < 8; i++) b->p[at + i] = (u8)(v >> (8 * i));
}

static u64 cprime_elf_sym_addr(CprimeOutSym* s, const u64* sec_off, u64 base) {
  return base + sec_off[s->section] + s->offset;
}

// Initial ELF support is a static x86-64 executable: no dynamic loader,
// external libraries, relocatable output, or platform startup objects.
static int cprime_obj_write_elf_exe(CprimeLink* k, cstr path, cstr entry_name,
                                    cstr* err_out) {
  CprimeObj* o = k->obj;
  const u64 base = 0x400000;
  u64 sec_off[CPRIME_SEC_MAX];
  for (u32 i = 0; i < CPRIME_SEC_MAX; i++) sec_off[i] = 0;
  *err_out = 0;

  CprimeOutSym* entry = cprime_obj_sym_find(o, entry_name);
  if (!entry || !entry->defined || entry->section != CPRIME_SEC_TEXT) {
    *err_out = "Linux ELF entry point is missing or is not in .text";
    return 0;
  }
  CprimeOutSym* exit_stub = cprime_obj_sym(o, "ExitProcess");
  if (exit_stub && !exit_stub->defined) {
    CprimeBuf* text = &o->sec[CPRIME_SEC_TEXT];
    exit_stub->section = CPRIME_SEC_TEXT;
    exit_stub->offset = text->n;
    exit_stub->defined = 1;
    exit_stub->is_func = 1;
    exit_stub->is_global = 1;
    cprime_emit_byte(text, 0x89); cprime_emit_byte(text, 0xCF); // edi = ecx
    cprime_emit_byte(text, 0xB8); cprime_emit_u32(text, 60);   // exit syscall
    cprime_emit_byte(text, 0x0F); cprime_emit_byte(text, 0x05);
    cprime_emit_byte(text, 0x0F); cprime_emit_byte(text, 0x0B);
    exit_stub->size = (u32)(text->n - exit_stub->offset);
  }
  if (!cprime_link_mark_live(k, entry_name)) {
    *err_out = "out of memory while marking live relocations";
    return 0;
  }
  if (o->sec[CPRIME_SEC_DRECTVE].n) {
    *err_out = "Linux ELF output does not support COFF linker directives";
    return 0;
  }

  CprimeBuf file;
  cprime_buf_init(&file, k->arena, 0, 0);
  while (file.cap < 65536) cprime_buf_grow(&file);
  elf64(&file, 0x00010102464C457Full); // ELF64 little-endian executable identity bytes
  cprime_emit_zeros(&file, 8);
  elf16(&file, 2);                      // ET_EXEC
  elf16(&file, 62);                     // EM_X86_64
  elf32(&file, 1);
  elf64(&file, 0);                      // entry, patched after placement
  elf64(&file, 64);                     // program-header offset
  elf64(&file, 0);                      // no section-header table in an executable
  elf32(&file, 0);
  elf16(&file, 64);
  elf16(&file, 56);
  elf16(&file, 1);
  elf16(&file, 64);
  elf16(&file, 0);
  elf16(&file, 0);

  elf32(&file, 1);                      // PT_LOAD
  elf32(&file, 7);                      // R | W | X
  elf64(&file, 0);                      // file offset
  elf64(&file, base);                   // virtual address
  elf64(&file, base);                   // physical address
  elf64(&file, 0);                      // file size, patched
  elf64(&file, 0);                      // memory size, patched
  elf64(&file, 0x1000);
  while (file.n < 128) cprime_emit_byte(&file, 0);

  static const u32 order[] = {
    CPRIME_SEC_TEXT, CPRIME_SEC_RDATA, CPRIME_SEC_DATA, CPRIME_SEC_RSRC
  };
  static const u32 align[] = { 1, 16, 8, 8, 8 };
  for (u32 i = 0; i < sizeof(order) / sizeof(order[0]); i++) {
    u32 sec = order[i];
    u64 a = align[i + 1];
    while (file.n & (a - 1)) cprime_emit_byte(&file, 0);
    sec_off[sec] = file.n;
    cprime_emit_bytes(&file, o->sec[sec].p, o->sec[sec].n);
  }
  while (file.n & 7) cprime_emit_byte(&file, 0);
  sec_off[CPRIME_SEC_BSS] = file.n;
  u64 file_size = file.n;
  u64 mem_size = file_size + o->sec[CPRIME_SEC_BSS].n;

  for (u32 i = 0; i < o->nrel; i++) {
    if (k->keep_rel && !k->keep_rel[i]) continue;
    CprimeReloc* r = &o->rel[i];
    if (r->sym >= o->nsyms || r->section >= CPRIME_SEC_MAX) {
      *err_out = "invalid relocation in Linux ELF output";
      return 0;
    }
    if (r->section == CPRIME_SEC_BSS) {
      *err_out = "relocations in .bss are not supported by Linux ELF output";
      return 0;
    }
    CprimeOutSym* s = o->syms[r->sym];
    if (!s->defined || s->section >= CPRIME_SEC_MAX || s->section == CPRIME_SEC_NONE) {
      *err_out = s->name;
      return 0;
    }
    u64 at = sec_off[r->section] + r->at;
    u64 place = base + at;
    u64 target = cprime_elf_sym_addr(s, sec_off, base);
    if (r->kind >= CPRIME_REL_REL32 && r->kind <= CPRIME_REL_REL32_5) {
      i64 disp = (i64)target - (i64)place + r->addend;
      cprime_patch_u32(&file, at, (u32)(i32)disp);
    } else if (r->kind == CPRIME_REL_ABS64) {
      elf_patch64(&file, at, target + (u64)r->addend);
    } else if (r->kind == CPRIME_REL_ABS32) {
      u64 value = target + (u64)r->addend;
      if (value > 0xFFFFFFFFu) {
        *err_out = "32-bit absolute relocation is out of range in Linux ELF output";
        return 0;
      }
      cprime_patch_u32(&file, at, (u32)value);
    } else if (r->kind == CPRIME_REL_ADDR32NB) {
      cprime_patch_u32(&file, at, (u32)(target - base + (u64)r->addend));
    } else if (r->kind == CPRIME_REL_SECREL) {
      cprime_patch_u32(&file, at, (u32)(s->offset + r->addend));
    } else {
      *err_out = "unsupported relocation kind in Linux ELF output";
      return 0;
    }
  }
  elf_patch64(&file, 24, base + sec_off[CPRIME_SEC_TEXT] + entry->offset);
  elf_patch64(&file, 96, file_size);
  elf_patch64(&file, 104, mem_size);
  if (file.overflow || !cprime_write_file(path, file.p, file.n)) {
    *err_out = "cannot write the Linux ELF executable";
    return 0;
  }
#ifdef CPRIME_LINUX_HOST
  if (!CprimeSetExecutableA(path)) {
    *err_out = "cannot mark the Linux ELF executable as executable";
    return 0;
  }
#endif
  return 1;
}
