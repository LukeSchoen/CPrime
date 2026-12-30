// cprime - the runtime-code-generation library.
//
// A host program hands cprime a translation unit as a *string*, has it compiled
// and linked into the host's own address space, and calls the result through an
// ordinary function pointer.  That is the one thing an executable compiler
// cannot do for itself, and it is the whole of what `libcprime.dll` is for.
// `sdk/cprime.h` is the header a host includes and `sdk/cprimerun.c` is a host
// that does exactly this in twenty lines.
//
// The library is not a second compiler.  The front end, the object model, the
// import resolution and the encoder are the same code the command-line compiler
// runs - this file is a driver that stops one step earlier and puts the image
// somewhere else.  `cprime_obj_write_exe` lays the sections out in a *file* and lets
// the operating system's loader place them; `cprime_link_image` below lays the
// same sections out at an address `VirtualAlloc` hands back, applies the
// relocations against that address, and writes the resolved addresses of the
// imported functions into an import address table that lives inside the image.
// Nothing is written to disk and no loader runs: a symbol is an address in the
// caller's process, and the call is an ordinary indirect call.
//
// One source per state.  A state owns one arena and one module - the arena is a
// bump allocator over the unit - so a second `cprime_compile_string` on the same
// state is refused rather than silently sharing the first one's tables.

// --- the state -------------------------------------------------------------

struct CprimeExt { cstr name; void* addr; };

struct CprimeState {
  CprimeArena  arena;
  CprimeComp*  c;
  CprimeObj*   obj;
  CprimeP*     p;
  Pp*      pp;
  u8*      image;
  u64      image_size;
  u64      image_base;
  u32      sec_vaddr[CPRIME_SEC_MAX];
  int      compiled;
  int      linked;
  char     err[512];
  void   (*err_fn)(void*, cstr);
  void*    err_opaque;
  // The caller's own strings live in the state, not in the arena: the arena
  // belongs to one compilation, and a host may configure a state before it
  // compiles anything.
  char     inc_store[16][256];
  cstr     inc[16];
  u32      n_inc;
  char     def_store[32][256];
  cstr     defs[32];
  u32      n_def;
  char     lib_store[8][64];
  cstr     libs[8];
  u32      n_libs;
  CprimeExt ext[16];
  u32      n_ext;
};

static void cprime_err(CprimeState* s, cstr msg) {
  u64 i = 0;
  for (; msg && msg[i] && i + 1 < sizeof(s->err); i++) s->err[i] = msg[i];
  s->err[i] = 0;
  if (!i && (!msg || !msg[0])) s->err[0] = 0;
  if (s->err_fn) s->err_fn(s->err_opaque, s->err);
}

static void cprime_str_into(char* dst, u64 cap, cstr src) {
  u64 i = 0;
  while (src[i] && i + 1 < cap) { dst[i] = src[i]; i++; }
  dst[i] = 0;
}

// --- the memory link -------------------------------------------------------

// Lay the module's sections out in memory at an address the allocator chooses,
// resolve every import against the libraries already loaded in this process, and
// apply the relocations against that address.  This is the mechanism the whole
// library rests on; everything above it is a caller.
static int cprime_link_image(CprimeLink* k, cstr* libs, u32 nlibs, u8** out_mem,
                            u64* out_size, u32* sec_vaddr, cstr* err) {
  CprimeObj* o = k->obj;
  *err = 0;
  *out_mem = 0;
  *out_size = 0;

  if (nlibs == 0) {
    static cstr dflt[3] = {"kernel32", "msvcrt", "ucrtbase"};
    libs = dflt;
    nlibs = 3;
  }
  for (u32 i = 0; i < nlibs; i++) cprime_link_add_dll(k, libs[i]);

  cstr missing = 0;
  if (!cprime_link_resolve(k, &missing)) {
    *err = missing ? missing : "an import could not be resolved";
    return 0;
  }

  // One 8-byte slot per imported symbol, in .data so the image may write it -
  // this is the import address table, and it is the whole of the "import
  // directory": nothing has to describe it to a loader, because the host's own
  // loader already resolved these names into this process.
  u64* iat_off = (u64*)cprime_alloc0(k->arena, (o->nsyms + 1) * sizeof(u64), 8);
  if (!iat_off) { *err = "out of memory"; return 0; }
  for (u32 i = 0; i < o->nsyms; i++) {
    CprimeOutSym* s = o->syms[i];
    if (!s->import_dll) continue;
    iat_off[i] = o->sec[CPRIME_SEC_DATA].n;
    for (u32 q = 0; q < 8; q++) cprime_emit_byte(&o->sec[CPRIME_SEC_DATA], 0);
  }

  // Every imported symbol gets a callable stub in .text, `jmp [rip + slot]`,
  // exactly as the file writer does - and for the same reason: the call was
  // already emitted as a plain branch before the linker had a say, so the
  // instruction form never had to be guessed at parse time.
  u64* stub_at = (u64*)cprime_alloc0(k->arena, (o->nsyms + 1) * sizeof(u64), 8);
  if (!stub_at) { *err = "out of memory"; return 0; }
  for (u32 i = 0; i < o->nsyms; i++) {
    CprimeOutSym* s = o->syms[i];
    if (!s->import_dll) continue;
    CprimeBuf* t = &o->sec[CPRIME_SEC_TEXT];
    stub_at[i] = t->n;
    cprime_emit_byte(t, 0xFF);
    cprime_emit_byte(t, 0x25);
    cprime_emit_u32(t, 0);
    s->section = CPRIME_SEC_TEXT;
    s->offset = stub_at[i];
    s->size = 8;
    s->defined = 1;
  }

  // Section placement.  Page-aligned and in the order the writer uses, so a
  // symbol's address is `image + section + offset` the same way an RVA is
  // `image base + RVA` in a file.
  const u64 sec_align = 0x1000;
  u64 rva = sec_align;
  for (u32 sec = CPRIME_SEC_NONE + 1; sec <= CPRIME_SEC_BSS; sec++) {
    CprimeBuf* b = &o->sec[sec];
    sec_vaddr[sec] = (u32)rva;
    rva += cprime_align_up(b->n ? b->n : 1, sec_align);
  }
  u64 total = rva;

  u8* mem = (u8*)VirtualAlloc(0, total, CPRIME_MEM_COMMIT | CPRIME_MEM_RESERVE,
                              CPRIME_PAGE_EXECUTE_READWRITE);
  if (!mem) { *err = "the image could not be allocated"; return 0; }

  // The stubs' displacements, now that the slots have addresses.  Patching the
  // section bytes before they are copied keeps this a one-pass link.
  for (u32 i = 0; i < o->nsyms; i++) {
    CprimeOutSym* s = o->syms[i];
    if (!s->import_dll) continue;
    u32 slot_rva = sec_vaddr[CPRIME_SEC_DATA] + (u32)iat_off[i];
    i64 disp = (i64)slot_rva - (i64)(sec_vaddr[CPRIME_SEC_TEXT] + stub_at[i] + 6);
    cprime_patch_u32(&o->sec[CPRIME_SEC_TEXT], stub_at[i] + 2, (u32)(i32)disp);
  }

  for (u32 sec = CPRIME_SEC_NONE + 1; sec <= CPRIME_SEC_BSS; sec++) {
    CprimeBuf* b = &o->sec[sec];
    if (sec == CPRIME_SEC_BSS) continue;          // the allocator already zeroed it
    u8* src = b->p;
    if (!src) continue;
    for (u64 i = 0; i < b->n; i++) mem[sec_vaddr[sec] + i] = src[i];
  }

  // The relocations, against the address the image actually landed at.
  for (u32 i = 0; i < o->nrel; i++) {
    CprimeReloc* r = &o->rel[i];
    if (r->section >= CPRIME_SEC_MAX || r->section == CPRIME_SEC_BSS) continue;
    u32 sec_rva = sec_vaddr[r->section];
    if (!sec_rva) continue;
    if (r->at + 8 > o->sec[r->section].n) continue;
    CprimeOutSym* s = o->syms[r->sym];
    u64 target;
    if (s->ext_addr) {
      target = s->ext_addr;                   // a symbol the *host* supplied
    } else if (s->defined && s->section) {
      target = (u64)(mem + sec_vaddr[s->section] + s->offset);
    } else if (s->section == CPRIME_SEC_NONE && s->defined) {
      target = (u64)(mem + s->offset);         // an absolute the module wrote
    } else {
      *err = s->name;
      VirtualFree(mem, 0, CPRIME_MEM_RELEASE);
      return 0;
    }
    if (r->kind == CPRIME_REL_REL32) {
      i64 disp = (i64)target - (i64)(mem + sec_rva + r->at) + r->addend;
      *(u32*)(mem + sec_rva + r->at) = (u32)(i32)disp;
    } else if (r->kind == CPRIME_REL_ABS64) {
      *(u64*)(mem + sec_rva + r->at) = target + (u64)r->addend;
    }
  }

  // The slots themselves: the address the host's loader gave each name.
  for (u32 i = 0; i < o->nsyms; i++) {
    CprimeOutSym* s = o->syms[i];
    if (!s->import_dll) continue;
    u32 d = s->import_dll - 1;
    void* fn = GetProcAddress(k->dlls[d].mod, s->name);
    if (!fn) {
      *err = s->name;
      VirtualFree(mem, 0, CPRIME_MEM_RELEASE);
      return 0;
    }
    u64 slot_rva = sec_vaddr[CPRIME_SEC_DATA] + iat_off[i];
    *(u64*)(mem + slot_rva) = (u64)fn;
  }

  FlushInstructionCache((handle)-1, mem, total);
  *out_mem = mem;
  *out_size = total;
  return 1;
}

// The address of a symbol in the linked image, or 0.  Lookup only: asking for a
// name the module never heard of must not add it to the module's table.
static u64 cprime_find_addr(CprimeState* s, cstr name) {
  if (!s->obj || !s->linked || !name) return 0;
  for (u32 i = 0; i < s->obj->nsyms; i++) {
    CprimeOutSym* y = s->obj->syms[i];
    if (!y->name || !cprime_eq(y->name, name)) continue;
    if (y->ext_addr) return y->ext_addr;
    if (!y->defined) return 0;
    if (!y->section) return y->offset;
    return (u64)(s->image + s->sec_vaddr[y->section] + y->offset);
  }
  return 0;
}

// --- the API ---------------------------------------------------------------

CPRIME_EXTERN_C_BEGIN

CprimeState* cprime_new(void) {
  CprimeState* s = (CprimeState*)VirtualAlloc(0, sizeof(CprimeState),
                                            CPRIME_MEM_COMMIT | CPRIME_MEM_RESERVE,
                                            CPRIME_PAGE_READWRITE);
  if (!s) return 0;
  u8* z = (u8*)s;
  for (u64 i = 0; i < sizeof(CprimeState); i++) z[i] = 0;
  return s;
}

void cprime_delete(CprimeState* s) {
  if (!s) return;
  if (s->image) VirtualFree(s->image, 0, CPRIME_MEM_RELEASE);
  VirtualFree(s, 0, CPRIME_MEM_RELEASE);
}

const char* cprime_error(CprimeState* s) { return s ? s->err : "no state"; }

void cprime_set_error_func(CprimeState* s, void* opaque,
                          void (*fn)(void*, const char*)) {
  if (!s) return;
  s->err_opaque = opaque;
  s->err_fn = fn;
}

int cprime_add_include_path(CprimeState* s, const char* path) {
  if (!s || !path || s->n_inc >= 16) return 0;
  cprime_str_into(s->inc_store[s->n_inc], sizeof(s->inc_store[0]), path);
  s->inc[s->n_inc] = s->inc_store[s->n_inc];
  s->n_inc++;
  return 1;
}

void cprime_define_symbol(CprimeState* s, const char* name, const char* value) {
  if (!s || !name || s->n_def >= 32) return;
  char* b = s->def_store[s->n_def];
  cprime_str_into(b, sizeof(s->def_store[0]), name);
  if (value && value[0]) {
    u64 n = cprime_len(b);
    if (n + 1 < sizeof(s->def_store[0])) { b[n] = '='; b[n + 1] = 0; }
    char* v = b + cprime_len(b);
    u64 room = sizeof(s->def_store[0]) - cprime_len(b);
    cprime_str_into(v, room, value);
  }
  s->defs[s->n_def] = b;
  s->n_def++;
}

// A symbol the compiled code may call *back into the host* through: the address
// is the host's, and the link writes it where the code reaches for it.
int cprime_add_symbol(CprimeState* s, const char* name, const void* addr) {
  if (!s || !name || s->n_ext >= 16) return 0;
  s->ext[s->n_ext].name = name;
  s->ext[s->n_ext].addr = (void*)addr;
  s->n_ext++;
  return 1;
}

int cprime_add_library(CprimeState* s, const char* lib) {
  if (!s || !lib || s->n_libs >= 8) return 0;
  cprime_str_into(s->lib_store[s->n_libs], sizeof(s->lib_store[0]), lib);
  s->libs[s->n_libs] = s->lib_store[s->n_libs];
  s->n_libs++;
  return 1;
}

static int cprime_compile(CprimeState* s, const char* src, cstr name) {
  if (!s || !src) return 0;
  s->err[0] = 0;
  if (s->compiled) { cprime_err(s, "one source per state"); return 0; }

  cprime_arena_init(&s->arena, 64 * 1024);
  if (cprime_arena_full(&s->arena)) { cprime_err(s, "the arena could not be allocated"); return 0; }
  s->pp = (Pp*)cprime_alloc0(&s->arena, sizeof(Pp), 8);
  s->c = (CprimeComp*)cprime_alloc0(&s->arena, sizeof(CprimeComp), 8);
  s->obj = (CprimeObj*)cprime_alloc0(&s->arena, sizeof(CprimeObj), 8);
  s->p = (CprimeP*)cprime_alloc0(&s->arena, sizeof(CprimeP), 8);
  if (!s->pp || !s->c || !s->obj || !s->p) {
    cprime_err(s, "the compiler could not start");
    return 0;
  }

  pp_init(s->pp, &s->arena);
  // The same search the driver uses: beside the image, one level up, the
  // working directory, the unpacked payload of a packed image, then the
  // caller's own -I directories.
  {
    static char exe[1024];
    static char dir[1024];
    static char sub[1024];
    u32 n = GetModuleFileNameA(0, exe, sizeof(exe));
    if (n && n < sizeof(exe)) {
      cprime_path_dir(exe, dir, sizeof(dir));
      cprime_path_join(dir, "include", sub, sizeof(sub));
      pp_add_include_dir(s->pp, sub);
    }
    pp_add_include_dir(s->pp, "include");
  }
  {
    cstr diag = 0;
    cstr inst = cprime_install_include(&diag);   // a packed DLL carries its own headers too
    if (inst) pp_add_include_dir(s->pp, inst);
  }
  for (u32 i = 0; i < s->n_inc; i++) pp_add_include_dir(s->pp, s->inc[i]);
  for (u32 i = 0; i < s->n_def; i++) pp_define_cmdline(s->pp, s->defs[i]);

  if (!name) name = "<string>";
  s->pp->given = (const u8*)src;
  s->pp->given_len = cprime_len(src);
  s->pp->given_name = name;
  if (!pp_run(s->pp, name)) { cprime_err(s, s->pp->err.msg); return 0; }

  cprime_type_init(s->c);
  s->c->arena = &s->arena;
  cprime_obj_init(s->obj, &s->arena);
  s->p->c = s->c;
  s->p->obj = s->obj;
  s->p->pp = s->pp;
  s->p->scope = &s->p->file_scope;
  cprime_parse_unit(s->p);
  if (s->p->failed) {
    cprime_err(s, s->p->err_msg ? s->p->err_msg : "the source could not be compiled");
    return 0;
  }
  cprime_emit_runtime(s->p);
  cprime_emit_startup(s->p);
  if (s->p->failed) {
    cprime_err(s, s->p->err_msg ? s->p->err_msg : "the module could not be emitted");
    return 0;
  }
  // The host's own symbols: a name the code declares and calls, answered with
  // the host's address instead of a DLL export.
  for (u32 i = 0; i < s->n_ext; i++) {
    CprimeOutSym* y = cprime_obj_sym(s->obj, s->ext[i].name);
    if (!y) continue;
    y->defined = 1;
    y->section = CPRIME_SEC_NONE;
    y->offset = 0;
    y->ext_addr = (u64)s->ext[i].addr;
  }
  s->compiled = 1;
  return 1;
}

int cprime_compile_string(CprimeState* s, const char* src) {
  return cprime_compile(s, src, "<string>");
}

int cprime_compile_string_file(CprimeState* s, const char* src, const char* name) {
  return cprime_compile(s, src, name ? name : "<string>");
}

int cprime_relocate(CprimeState* s) {
  if (!s) return 0;
  if (!s->compiled) { cprime_err(s, "nothing has been compiled"); return 0; }
  if (s->linked) return 1;
  CprimeLink k;
  cprime_link_init(&k, s->obj, &s->arena);
  cstr e = 0;
  u8* mem = 0;
  u64 size = 0;
  if (!cprime_link_image(&k, s->libs, s->n_libs, &mem, &size, s->sec_vaddr, &e)) {
    cprime_err(s, e ? e : "the module could not be linked");
    return 0;
  }
  s->image = mem;
  s->image_size = size;
  s->image_base = (u64)mem;
  s->linked = 1;
  return 1;
}

void* cprime_get_symbol(CprimeState* s, const char* name) {
  u64 a = cprime_find_addr(s, name);
  return (void*)a;
}

int cprime_output_file(CprimeState* s, const char* path) {
  if (!s || !path) return 0;
  if (!s->compiled) { cprime_err(s, "nothing has been compiled"); return 0; }
  if (s->linked) { cprime_err(s, "this state has already been relocated"); return 0; }
  CprimeLink k;
  cprime_link_init(&k, s->obj, &s->arena);
  cstr e = 0;
  if (!cprime_obj_write_exe(&k, path, s->libs, s->n_libs, "_start", &e)) {
    cprime_err(s, e ? e : "the image could not be written");
    return 0;
  }
  return 1;
}

CPRIME_EXTERN_C_END
