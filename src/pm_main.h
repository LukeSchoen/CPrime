// cprime - the driver: the command line, the file reader, and the run.
//
// Phase 0 deliverable: a cprime that builds, prints usage, and tokenises a file
// without emitting anything (plan.md).  The options that arrive with later
// phases are recognised here and answered with a coded diagnostic naming the
// phase they belong to, so the command line is complete from the start and
// nothing is silently ignored.

struct PmStrVec {
  cstr* v;
  u32   n;
  u32   cap;
};

typedef struct PmTypeVec PmTypeVec;
struct PmTypeVec {
  u8* v;
  u32 n;
  u32 cap;
};

// Per-input language override from `-x`.  `PM_X_AUTO` returns to extension
// detection; `PM_X_ASMPP` is the conventional preprocessed-assembly type.
enum {
  PM_X_AUTO = 0,
  PM_X_C = 1,
  PM_X_ASMPP = 2,
  PM_X_BIN = 3
};

// Effective input kind after combining `-x` with the file name.
enum {
  PM_IK_C = 0,
  PM_IK_CPP = 1,
  PM_IK_ASM_RAW = 2,
  PM_IK_ASM_PP = 3,
  PM_IK_LINK = 4
};

struct PmArgs {
  PmArena* arena;
  PmStrVec inputs;
  PmTypeVec input_types;
  u8 input_force;
  cstr input;
  cstr output;
  int  help;
  int  pre;            // -E
  int  tokens;         // -tokens
  int  compile_only;   // -c
  int  emit_asm;       // -S: mnemonic assembly text
  int  emit_asm_bytes; // -Sbytes: byte-exact assembly text
  int  run;            // -run
  int  why;            // -why-expr
  int  stats;          // -stats: the loop's visit counts, for the gates
  cstr map_path;       // -map <file>: write the function map (name/offset/size)
  int  anchor;         // -anchor: print the address of `_start` and exit
  int  bad;
  cstr bad_opt;
  PmStrVec inc_dirs;
  PmStrVec defs;
  PmStrVec undefs;
  PmStrVec libs;
  PmStrVec lib_dirs;
  PmStrVec forced_includes;
  cstr pack_dir;       // -pack <dir>: append this tree to a copy of the image
  int  search_dirs;    // -print-search-dirs: report the include/library layout
  int  resource_only;  // -r: merge COFF inputs into one object
  int  archive;        // -ar rcs: write a COFF archive
  int  dependency;     // -MD: emit a dependency file
  cstr dep_file;       // -MF
  int  subsystem;      // 2 console, 3 windows; 0 means the default
  cstr entry_name;     // -Wl,-e=<name>
  u32  opt_level;      // accepted build-project optimization switch
  int  warnings_as_error;
  PmBytes stdin_bytes;
  int  stdin_loaded;
  int  stdin_failed;
};

static void pm_usage(handle h) {
  pm_ws(h, "cprime - a small, fast C++17 compiler\r\n");
#ifdef CPRIME_CLANG_HOST
  pm_ws(h, "host build: Clang/lld\r\n");
#endif
  pm_ws(h, "usage: cprime [-h] [-E] [-tokens] [-stats] [-c] [-S] [-run] [-why-expr]\r\n");
  pm_ws(h, "             [-Idir] [-Dname[=value]] [-Uname] [-o out] file\r\n");
  pm_ws(h, "  -h         print this help and exit\r\n");
  pm_ws(h, "  -E         preprocess only                  (phase 1)\r\n");
  pm_ws(h, "  -tokens    print the token stream           (phase 0)\r\n");
  pm_ws(h, "  -stats     print the loop's visit counts    (phase 0)\r\n");
  pm_ws(h, "  -c         compile to an object file        (phase 2)\r\n");
  pm_ws(h, "  -S         compile to mnemonic AT&T assembly text\r\n");
  pm_ws(h, "  -Sbytes    compile to byte-exact assembly text\r\n");
  pm_ws(h, "  -run       compile, link in memory, and run (phase 2)\r\n");
  pm_ws(h, "  -why-expr  print the decision row for an expression (phase 3)\r\n");
  pm_ws(h, "  -I<dir>    add an include directory\r\n");
  pm_ws(h, "  -D<name>   define a macro, as on the command line\r\n");
  pm_ws(h, "  -U<name>   undefine a macro\r\n");
  pm_ws(h, "  -o <file>  write the output to <file>\r\n");
  pm_ws(h, "  -O0|-O1|-O2|-Os  select the optimization setting\r\n");
  pm_ws(h, "  -MD [-MF file]   emit a dependency file\r\n");
  pm_ws(h, "  -Werror   accept warnings-as-errors mode\r\n");
  pm_ws(h, "  -L <dir>  add a library search directory\r\n");
  pm_ws(h, "  -l <name> add an import library\r\n");
  pm_ws(h, "  -r        merge COFF inputs into one object\r\n");
  pm_ws(h, "  -ar rcs <archive> <objects...>  write a COFF archive\r\n");
  pm_ws(h, "  -x c|a|b|n  set input type: C, preprocessed asm, binary, auto\r\n");
  pm_ws(h, "  input       .c/.cpp/.cc/.cxx compile, .s/.S/.asm assemble,\r\n");
  pm_ws(h, "              .obj/.lib link, or - for stdin\r\n");
  pm_ws(h, "  -pack <dir>  copy the image with <dir>'s tree appended as its payload,\r\n");
  pm_ws(h, "               which a packed cprime unpacks under %LOCALAPPDATA% on first use\r\n");
  pm_ws(h, "  -print-search-dirs  print the include and library layout and exit\r\n");
}

// Pulls one argument using the Windows command-line backslash rules.  A quote
// closes a quoted region unless it is preceded by an odd number of backslashes;
// pairs of backslashes collapse and an odd final backslash quotes the quote.
// CL's build driver writes every batch job in that spelling, including macro
// values such as `-Droot=\"..\\include\"`.
static int pm_next_arg(cstr* p, char* buf, u64 cap) {
  cstr s = *p;
  while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n' ||
         *s == '\f' || *s == '\v') s++;
  if (!*s) { *p = s; return 0; }

  u64 n = 0;
  int quoted = 0;
  while (*s) {
    if (*s == '\\') {
      cstr q = s;
      while (*q == '\\') q++;
      u64 k = (u64)(q - s);
      if (*q == '"') {
        for (u64 i = 0; i < k / 2; i++) if (n + 1 < cap) buf[n++] = '\\';
        if (k & 1) {
          if (n + 1 < cap) buf[n++] = '"';
        } else {
          quoted = !quoted;
        }
        s = q + 1;
        continue;
      }
      for (u64 i = 0; i < k; i++) if (n + 1 < cap) buf[n++] = '\\';
      s = q;
      continue;
    }
    if (*s == '"') {
      quoted = !quoted;
      s++;
      continue;
    }
    if (!quoted && (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n' ||
                    *s == '\f' || *s == '\v')) {
      break;
    }
    if (n + 1 < cap) buf[n++] = *s;
    s++;
  }
  buf[n] = 0;
  *p = s;
  return 1;
}

// The command line outlives the parse.  Its arena grows with the input instead
// of dropping entries at a compile-time ceiling.
static cstr pm_arg_str(PmArgs* a, cstr s) {
  u64 n = pm_len(s);
  char* keep = (char*)pm_alloc(a->arena, n + 1, 1);
  if (!keep) return 0;
  for (u64 i = 0; i <= n; i++) keep[i] = s[i];
  return keep;
}

static int pm_arg_push(PmArgs* a, PmStrVec* list, cstr s) {
  if (list->n == list->cap) {
    u32 cap = list->cap ? list->cap * 2 : 16;
    cstr* grown = (cstr*)pm_alloc(a->arena, (u64)cap * sizeof(cstr), 8);
    if (!grown) return 0;
    for (u32 i = 0; i < list->n; i++) grown[i] = list->v[i];
    list->v = grown;
    list->cap = cap;
  }
  cstr keep = pm_arg_str(a, s);
  if (!keep) return 0;
  list->v[list->n++] = keep;
  return 1;
}

static int pm_type_push(PmArgs* a, u8 type) {
  PmTypeVec* list = &a->input_types;
  if (list->n == list->cap) {
    u32 cap = list->cap ? list->cap * 2 : 16;
    u8* grown = (u8*)pm_alloc(a->arena, cap, 1);
    if (!grown) return 0;
    for (u32 i = 0; i < list->n; i++) grown[i] = list->v[i];
    list->v = grown;
    list->cap = cap;
  }
  list->v[list->n++] = type;
  return 1;
}

static int pm_input_push(PmArgs* a, cstr path) {
  if (!pm_arg_push(a, &a->inputs, path)) return 0;
  if (!pm_type_push(a, a->input_force)) {
    a->inputs.n--;
    return 0;
  }
  return 1;
}

static int pm_set_input_type(PmArgs* a, cstr value) {
  if (!value || !value[0] || value[1]) {
    a->bad = 1;
    a->bad_opt = "-x expects one of c, a, b, or n";
    return 0;
  }
  if (value[0] == 'c') a->input_force = PM_X_C;
  else if (value[0] == 'a') a->input_force = PM_X_ASMPP;
  else if (value[0] == 'b') a->input_force = PM_X_BIN;
  else if (value[0] == 'n') a->input_force = PM_X_AUTO;
  else {
    a->bad = 1;
    a->bad_opt = "-x expects one of c, a, b, or n";
    return 0;
  }
  return 1;
}

enum { PM_PEND_NONE = 0, PM_PEND_OUT, PM_PEND_INC, PM_PEND_DEF, PM_PEND_UNDEF,
       PM_PEND_MAP, PM_PEND_PACK, PM_PEND_LIB_DIR, PM_PEND_LIB, PM_PEND_DEP,
       PM_PEND_FORCE_INC, PM_PEND_X };

static void pm_parse_args_text(PmArgs* a, cstr text, u32 depth) {
  cstr line = text;
  char buf[1024];
  int pending = PM_PEND_NONE;
  if (depth > 16) {
    a->bad = 1;
    a->bad_opt = "response files are nested too deeply";
    return;
  }

  while (pm_next_arg(&line, buf, sizeof(buf))) {
    if (buf[0] == '@' && buf[1]) {
      PmBytes response;
      if (!pm_read_file(buf + 1, &response)) {
        a->bad = 1;
        a->bad_opt = pm_arg_str(a, buf);
        return;
      }
      pm_parse_args_text(a, (cstr)response.data, depth + 1);
      VirtualFree(response.data, 0, PM_MEM_RELEASE);
      if (a->bad) return;
      continue;
    }
    if (pending) {
      int ok = 1;
      if (pending == PM_PEND_OUT) a->output = pm_arg_str(a, buf);
      else if (pending == PM_PEND_MAP) a->map_path = pm_arg_str(a, buf);
      else if (pending == PM_PEND_PACK) a->pack_dir = pm_arg_str(a, buf);
      else if (pending == PM_PEND_DEP) a->dep_file = pm_arg_str(a, buf);
      else if (pending == PM_PEND_INC) ok = pm_arg_push(a, &a->inc_dirs, buf);
      else if (pending == PM_PEND_DEF) ok = pm_arg_push(a, &a->defs, buf);
      else if (pending == PM_PEND_UNDEF) ok = pm_arg_push(a, &a->undefs, buf);
      else if (pending == PM_PEND_LIB_DIR) ok = pm_arg_push(a, &a->lib_dirs, buf);
      else if (pending == PM_PEND_LIB) ok = pm_arg_push(a, &a->libs, buf);
      else if (pending == PM_PEND_FORCE_INC) ok = pm_arg_push(a, &a->forced_includes, buf);
      else if (pending == PM_PEND_X) {
        if (!pm_set_input_type(a, buf)) {
          pending = PM_PEND_NONE;
          continue;
        }
      }
      if (!ok) {
        a->bad = 1;
        a->bad_opt = "out of memory while parsing the command line";
      }
      pending = PM_PEND_NONE;
      continue;
    }
    if (buf[0] == '-' && buf[1]) {
      cstr o = buf;
      if      (pm_eq(o, "-h") || pm_eq(o, "--help")) a->help = 1;
      else if (pm_eq(o, "-E"))                        a->pre = 1;
      else if (pm_eq(o, "-tokens"))                   a->tokens = 1;
      else if (pm_eq(o, "-stats"))                    a->stats = 1;
      else if (pm_eq(o, "-c"))                        a->compile_only = 1;
      else if (pm_eq(o, "-S")) {                      a->emit_asm = 1; a->emit_asm_bytes = 0; }
      else if (pm_eq(o, "-Sbytes")) {                 a->emit_asm = 0; a->emit_asm_bytes = 1; }
      else if (pm_eq(o, "-run"))                      a->run = 1;
      else if (pm_eq(o, "-why-expr"))                 a->why = 1;
      else if (pm_eq(o, "-anchor"))                   a->anchor = 1;
      else if (pm_eq(o, "-print-search-dirs"))        a->search_dirs = 1;
      else if (pm_eq(o, "-O0") || pm_eq(o, "-O1") ||
               pm_eq(o, "-O2") || pm_eq(o, "-Os"))
        a->opt_level = (u32)(o[2] == '0' ? 0 : o[2] == '1' ? 1 : o[2] == '2' ? 2 : 3);
      else if (pm_eq(o, "-Werror"))                   a->warnings_as_error = 1;
      else if (pm_eq(o, "-MD"))                       a->dependency = 1;
      else if (pm_eq(o, "-MF"))                       pending = PM_PEND_DEP;
      else if (pm_eq(o, "-include"))                  pending = PM_PEND_FORCE_INC;
      else if (pm_eq(o, "-r"))                        a->resource_only = 1;
      else if (pm_eq(o, "-ar"))                       a->archive = 1;
      else if (pm_eq(o, "-Wl,-subsystem=windows"))    a->subsystem = 3;
      else if (pm_eq(o, "-Wl,-subsystem=console"))    a->subsystem = 2;
      else if (pm_starts(o, "-Wl,-e="))               a->entry_name = pm_arg_str(a, o + 7);
      else if (pm_eq(o, "-o"))                        pending = PM_PEND_OUT;
      else if (pm_eq(o, "-map"))                      pending = PM_PEND_MAP;
      else if (pm_eq(o, "-pack"))                     pending = PM_PEND_PACK;
      else if (pm_eq(o, "-x"))                        pending = PM_PEND_X;
      else if (o[1] == 'x') {
        cstr value = o + 2;
        if (*value == '=') value++;
        pm_set_input_type(a, value);
      }
      else if (o[1] == 'I') {
        if (o[2]) { if (!pm_arg_push(a, &a->inc_dirs, o + 2)) a->bad = 1; }
        else pending = PM_PEND_INC;
      }
      else if (o[1] == 'D') {
        if (o[2]) { if (!pm_arg_push(a, &a->defs, o + 2)) a->bad = 1; }
        else pending = PM_PEND_DEF;
      }
      else if (o[1] == 'U') {
        if (o[2]) { if (!pm_arg_push(a, &a->undefs, o + 2)) a->bad = 1; }
        else pending = PM_PEND_UNDEF;
      }
      else if (o[1] == 'L') {
        if (o[2]) { if (!pm_arg_push(a, &a->lib_dirs, o + 2)) a->bad = 1; }
        else pending = PM_PEND_LIB_DIR;
      }
      else if (o[1] == 'l') {
        if (o[2]) { if (!pm_arg_push(a, &a->libs, o + 2)) a->bad = 1; }
        else pending = PM_PEND_LIB;
      }
      else {
        a->bad = 1;
        a->bad_opt = pm_arg_str(a, o);
      }
    } else if (a->archive && pm_ci_eq(buf, "rcs")) {
      continue;
    } else if (!a->input) {
      a->input = pm_arg_str(a, buf);
      if (!a->input || !pm_input_push(a, buf)) {
        a->bad = 1;
        a->bad_opt = "out of memory while parsing the command line";
      }
    } else {
      if (!pm_input_push(a, buf)) {
        a->bad = 1;
        a->bad_opt = "out of memory while parsing the command line";
      }
    }
  }
  if (pending) {
    a->bad = 1;
    a->bad_opt = "a command-line option is missing its value";
  }
}

static void pm_parse_args(PmArgs* a) {
  cstr line = GetCommandLineA();
  char exe[1024];
  pm_next_arg(&line, exe, sizeof(exe));       // argv[0]
  pm_parse_args_text(a, line, 0);
}

static void pm_print_tokens(const PmUnit* u) {
  handle o = GetStdHandle(PM_STD_OUT);
  for (u64 i = 0; i < u->ntoks; i++) {
    const PmTok* t = &u->toks[i];
    if (t->kind == PM_TK_END) break;
    pm_ws(o, pm_tok_kind_name(t->kind));
    pm_ws(o, " ");
    pm_write_u64(o, t->line);
    pm_ws(o, ":");
    pm_write_u64(o, t->col);
    pm_ws(o, " ");
    if (t->kind == PM_TK_PUNCT) {
      pm_ws(o, pm_punct_name(t->id));
      pm_ws(o, " ");
    }
    if (t->len) pm_write(o, t->text, t->len);
    if (t->flags & PM_TOK_SPLICED) pm_ws(o, " spliced");
    if (t->flags & PM_TOK_RAW)     pm_ws(o, " raw");
    if (t->flags & PM_TOK_PREFIX)  pm_ws(o, " prefix");
    if (t->flags & PM_TOK_SUFFIX)  pm_ws(o, " suffix");
    pm_ws(o, "\r\n");
  }
}

// `-E`: the preprocessed token stream, laid out the way it was written.  A line
// marker is emitted when the file changes or the line is not the next one, and
// two tokens are separated by a space only when the source did not already
// separate them - so text that no macro touched comes back byte for byte.
// The preprocessed text goes out through a buffer.  Writing it token by token
// was three `WriteFile` calls a line, and on the million-line unit that was 60%
// of the profile - a syscall per token, where the work of preprocessing is a
// fraction of a microsecond (G1.3).  One write per 64 KiB now.
static u8     pp_obuf[1 << 16];
static u64    pp_on;
static handle pp_oh;

static void pp_flush(void) {
  if (pp_on) {
    pm_write(pp_oh, pp_obuf, pp_on);
    pp_on = 0;
  }
}

static void pp_put(const void* p, u64 n) {
  const u8* b = (const u8*)p;
  while (n) {
    u64 room = sizeof(pp_obuf) - pp_on;
    u64 take = n < room ? n : room;
    for (u64 i = 0; i < take; i++) pp_obuf[pp_on + i] = b[i];
    pp_on += take;
    b += take;
    n -= take;
    if (pp_on == sizeof(pp_obuf)) pp_flush();
  }
}

static void pp_puts(cstr s) { pp_put(s, pm_len(s)); }

static void pp_put_u64(u64 v) {
  char dig[24];
  u32 d = 0;
  if (!v) dig[d++] = '0';
  while (v) { dig[d++] = (char)('0' + (u32)(v % 10)); v /= 10; }
  char out[24];
  u32 k = 0;
  while (d) out[k++] = dig[--d];
  pp_put(out, k);
}

static void pm_print_preprocessed(Pp* pp, handle o) {
  pp_oh = o;
  pp_on = 0;
  u32 last_file = 0xFFFFFFFFu;
  u32 last_line = 0;
  const PmTok* prev = 0;
  int first_on_line = 1;
  for (u64 i = 0; i < pp->out.n; i++) {
    const PmTok* t = &pp->out.v[i];
    if (t->kind == PM_TK_END) break;
    if (t->file != last_file) {
      if (i) pp_puts("\r\n");
      pp_puts("# ");
      pp_put_u64(t->line);
      pp_puts(" \"");
      cstr name = t->file < pp->nfiles ? pp->files[t->file].name : "";
      pp_puts(name);
      pp_puts("\"\r\n");
      last_line = t->line;
      last_file = t->file;
      first_on_line = 1;
    } else if (t->line != last_line) {
      pp_puts("\r\n");
      if (t->line != last_line + 1) {
        pp_puts("# ");
        pp_put_u64(t->line);
        pp_puts(" \"");
        cstr name = t->file < pp->nfiles ? pp->files[t->file].name : "";
        pp_puts(name);
        pp_puts("\"\r\n");
      }
      last_line = t->line;
      first_on_line = 1;
    } else if (!first_on_line && prev) {
      if (pp_need_space(prev, t)
          && !(pp->asm_mode && prev->len == 1 && prev->text[0] == '$'))
        pp_puts(" ");
    }
    if (t->len) pp_put(t->text, t->len);
    prev = t;
    first_on_line = 0;
  }
  pp_puts("\r\n");
  pp_flush();
}

static void pm_buf_cstr(PmBuf* b, cstr s) {
  while (s && *s) pm_emit_byte(b, (u8)*s++);
}

// Reconstruct preprocessed text into memory.  This is used for `.S` input:
// macros, conditionals, and includes have already run, and the resulting token
// stream is handed to the assembler in the same spelling a source file would
// have had.
static int pm_render_preprocessed(Pp* pp, PmBuf* b) {
  u32 last_file = 0xFFFFFFFFu;
  u32 last_line = 0;
  const PmTok* prev = 0;
  int first_on_line = 1;
  for (u64 i = 0; i < pp->out.n; i++) {
    const PmTok* t = &pp->out.v[i];
    if (t->kind == PM_TK_END) break;
    if (t->file != last_file || t->line != last_line) {
      if (!first_on_line) pm_emit_byte(b, '\n');
      if (t->file != last_file) {
        // Keep the file transition visible to diagnostics without relying on
        // the assembler remembering multiple input names.
        last_file = t->file;
      }
      last_line = t->line;
      first_on_line = 1;
      prev = 0;
    } else if (!first_on_line && prev) {
      if (pp_need_space(prev, t)
          && !(pp->asm_mode && prev->len == 1 && prev->text[0] == '$'))
        pm_emit_byte(b, ' ');
    }
    if (t->len) {
      for (u64 k = 0; k < t->len; k++) pm_emit_byte(b, (u8)t->text[k]);
    }
    prev = t;
    first_on_line = 0;
  }
  if (!first_on_line) pm_emit_byte(b, '\n');
  return !b->overflow;
}

// Shared include path setup for the driver's preprocessor, used by both C/C++
// translation units and uppercase `.S` files.
static int pm_pp_prepare_paths(PmArgs* a, Pp* pp, PmArena* arena,
                               cstr* diag_out) {
  *diag_out = 0;
  static char exe[1024];
  static char dir[1024];
  static char sub[1024];
  static char up[1024];
  u32 n = GetModuleFileNameA(0, exe, sizeof(exe));
  if (n && n < sizeof(exe)) {
    pm_path_dir(exe, dir, sizeof(dir));
    pm_path_join(dir, "include", sub, sizeof(sub));
    pp_add_include_dir(pp, pm_arg_str(a, sub));
    {
      u64 dn = pm_len(dir);
      while (dn > 0 && (dir[dn - 1] == '\\' || dir[dn - 1] == '/')) dn--;
      while (dn > 0 && dir[dn - 1] != '\\' && dir[dn - 1] != '/') dn--;
      while (dn > 0 && (dir[dn - 1] == '\\' || dir[dn - 1] == '/')) dn--;
      if (dn >= sizeof(up)) dn = sizeof(up) - 1;
      for (u64 i = 0; i < dn; i++) up[i] = dir[i];
      up[dn] = 0;
    }
    pm_path_join(up, "include", sub, sizeof(sub));
    pp_add_include_dir(pp, pm_arg_str(a, sub));
  }
  pp_add_include_dir(pp, "include");
  cstr pack_diag = 0;
  cstr install_inc = pm_install_include(&pack_diag);
  if (install_inc) pp_add_include_dir(pp, install_inc);
  else if (pack_diag) {
    *diag_out = pack_diag;
    return 0;
  }
  for (u32 i = 0; i < a->inc_dirs.n; i++)
    pp_add_include_dir(pp, a->inc_dirs.v[i]);
  (void)arena;
  return 1;
}

static void pm_print_stats(const PmUnit* u, const PmArena* ar) {
  handle o = GetStdHandle(PM_STD_OUT);
  pm_ws(o, "cprime: tokens ");
  pm_write_u64(o, u->ntoks - 1);   // the END token is the terminator, not input
  pm_ws(o, ", decls ");
  pm_write_u64(o, u->decls);
  pm_ws(o, ", stmts ");
  pm_write_u64(o, u->stmts);
  pm_ws(o, ", exprs ");
  pm_write_u64(o, u->exprs);
  pm_ws(o, ", directives ");
  pm_write_u64(o, u->directives);
  pm_ws(o, ", blocks ");
  pm_write_u64(o, u->blocks);
  // The arena's growth is the allocation evidence the G1.3 gate reads: a chunk
  // is one VirtualAlloc and a megabyte of payload, so "no allocation per token"
  // is a statement about how few chunks a million tokens took.
  pm_ws(o, ", arena chunks ");
  pm_write_u64(o, ar ? ar->chunks : 0);
  pm_ws(o, ", arena bytes ");
  pm_write_u64(o, ar ? ar->total : 0);
  pm_ws(o, "\r\n");
}

// The function map: one `<name> <offset> <size>` line per defined function, in
// .text, for the sampling profiler behind `-Gate profile` (G7.1).  A sampler
// reads the *offset* of the instruction pointer, so the map is offsets, not
// addresses: the module's load address is ASLR's business, and the profile run
// asks the binary for one anchor address to subtract.
static void pm_write_function_map(PmP* p, cstr path) {
  static char buf[1 << 16];
  u64 n = 0;
  cstr head = "# cprime function map: name offset size\n";
  for (u32 i = 0; head[i] && n + 1 < sizeof(buf); i++) buf[n++] = head[i];
  for (u32 i = 0; i < p->obj->nsyms && n + 128 < sizeof(buf); i++) {
    PmOutSym* s = p->obj->syms[i];
    if (!s || !s->defined || !s->is_func || s->section != PM_SEC_TEXT) continue;
    if (!s->name || !s->name[0] || !s->size) continue;
    for (u32 q = 0; s->name[q] && n + 64 < sizeof(buf); q++) buf[n++] = s->name[q];
    buf[n++] = ' ';
    char dig[24];
    u32 d = 0;
    u64 v = s->offset;
    if (!v) dig[d++] = '0';
    while (v) { dig[d++] = (char)('0' + v % 10); v /= 10; }
    while (d) buf[n++] = dig[--d];
    buf[n++] = ' ';
    d = 0;
    v = s->size;
    while (v) { dig[d++] = (char)('0' + v % 10); v /= 10; }
    while (d) buf[n++] = dig[--d];
    buf[n++] = '\n';
  }
  pm_write_file(path, buf, n);
}

static void pm_dep_path(PmBuf* b, cstr path) {
  for (u64 i = 0; path[i]; i++) {
    if (path[i] == ' ' || path[i] == '#') pm_emit_byte(b, '\\');
    pm_emit_byte(b, (u8)path[i]);
  }
}

static void pm_emit_link_directives(PmObj* obj, Pp* pp) {
  if (!pp || !pp->link_libs) return;
  PmBuf d;
  pm_buf_init(&d, obj->arena, 0, 0);
  for (PpLinkLib* l = pp->link_libs; l; l = l->next) {
    pm_emit_bytes(&d, " /DEFAULTLIB:\"", 14);
    for (u32 i = 0; l->name[i]; i++) pm_emit_byte(&d, (u8)l->name[i]);
    pm_emit_byte(&d, '"');
  }
  if (d.n && !d.overflow)
    pm_obj_sec_append(obj, PM_SEC_DRECTVE, d.p, d.n, 1);
}

static void pm_write_source_dep(PmArgs* a, Pp* pp) {
  if (!a->dependency) return;
  char target[1024], dep[1024];
  if (a->output) {
    u64 i = 0;
    for (; a->output[i] && i + 1 < sizeof(target); i++) target[i] = a->output[i];
    target[i] = 0;
  } else {
    pm_path_set_ext(a->input, ".obj", target, sizeof(target));
  }
  if (a->dep_file) {
    u64 i = 0;
    for (; a->dep_file[i] && i + 1 < sizeof(dep); i++) dep[i] = a->dep_file[i];
    dep[i] = 0;
  } else {
    pm_path_set_ext(target, ".d", dep, sizeof(dep));
  }
  PmBuf b;
  pm_buf_init(&b, a->arena, 0, 0);
  while (b.cap < 4096) pm_buf_grow(&b);
  pm_dep_path(&b, target);
  pm_emit_byte(&b, ':');
  for (u32 i = 0; i < pp->nfiles; i++) {
    cstr name = pp->files[i].key ? pp->files[i].key : pp->files[i].name;
    if (!name || name[0] == '<') continue;
    pm_emit_byte(&b, ' ');
    pm_dep_path(&b, name);
  }
  pm_emit_byte(&b, '\n');
  pm_write_file(dep, b.p, b.n);
}

static int pm_wants_asm(PmArgs* a) {
  return a->emit_asm || a->emit_asm_bytes;
}

static int pm_path_ends_exact(cstr path, cstr ext) {
  u64 n = 0, e = 0;
  while (path && path[n]) n++;
  while (ext && ext[e]) e++;
  if (n < e) return 0;
  for (u64 i = 0; i < e; i++)
    if (path[n - e + i] != ext[i]) return 0;
  return 1;
}

static int pm_path_has_extension(cstr path) {
  int dot = 0;
  for (u64 i = 0; path && path[i]; i++) {
    if (path[i] == '/' || path[i] == '\\') dot = 0;
    else if (path[i] == '.') dot = 1;
  }
  return dot;
}

// `.s` (and the extra `.asm` spelling this compiler accepts) are raw GAS
// input.  Uppercase `.S` is the conventional preprocessed assembly spelling.
// `-x` overrides the extension for the inputs that follow it, matching cpc's
// per-file filetype state.
static u8 pm_input_kind(cstr path, u8 forced) {
  if (forced == PM_X_C) return PM_IK_C;
  if (forced == PM_X_ASMPP) return PM_IK_ASM_PP;
  if (forced == PM_X_BIN) return PM_IK_LINK;
  if (!path || pm_eq(path, "-")) return PM_IK_C;
  if (pm_path_ends_exact(path, ".S")) return PM_IK_ASM_PP;
  if (pm_path_ends_exact(path, ".s") || pm_path_has_ext_ci(path, ".asm"))
    return PM_IK_ASM_RAW;
  if (pm_path_has_ext_ci(path, ".cc") || pm_path_has_ext_ci(path, ".cpp") ||
      pm_path_has_ext_ci(path, ".cxx") || pm_path_has_ext_ci(path, ".c++"))
    return PM_IK_CPP;
  if (pm_path_has_ext_ci(path, ".c") || pm_path_has_ext_ci(path, ".h") ||
      pm_path_has_ext_ci(path, ".i") || !pm_path_has_extension(path))
    return PM_IK_C;
  return PM_IK_LINK;
}

static u8 pm_input_kind_at(PmArgs* a, u32 i) {
  cstr path = i < a->inputs.n ? a->inputs.v[i] : a->input;
  u8 forced = i < a->input_types.n ? a->input_types.v[i] : PM_X_AUTO;
  return pm_input_kind(path, forced);
}

static int pm_kind_source(u8 kind) {
  return kind == PM_IK_C || kind == PM_IK_CPP;
}

static int pm_kind_asm(u8 kind) {
  return kind == PM_IK_ASM_RAW || kind == PM_IK_ASM_PP;
}

static int pm_args_stdin(PmArgs* a, PmBytes* out) {
  if (!a->stdin_loaded) {
    a->stdin_loaded = 1;
    if (!pm_read_stdin(&a->stdin_bytes)) a->stdin_failed = 1;
  }
  if (a->stdin_failed) return 0;
  *out = a->stdin_bytes;
  return 1;
}

static void pm_output_path(cstr input, cstr output, cstr ext,
                           char* path, u64 cap) {
  if (output) {
    u64 i = 0;
    for (; output[i] && i + 1 < cap; i++) path[i] = output[i];
    path[i] = 0;
    return;
  }
  if (pm_eq(input, "-")) {
    u64 n = 0;
    if (n + 1 < cap) path[n++] = 'a';
    for (u64 i = 0; ext[i] && n + 1 < cap; i++) path[n++] = ext[i];
    path[n] = 0;
    return;
  }
  pm_path_set_ext(input, ext, path, cap);
}

static int pm_find_library(PmArgs* a, cstr name, char* out, u64 cap) {
  if (pm_file_exists(name)) {
    u64 n = pm_len(name);
    if (n + 1 > cap) return 0;
    for (u64 i = 0; i <= n; i++) out[i] = name[i];
    return 1;
  }
  char leaf[1024];
  u64 n = pm_len(name);
  if (n + 5 > sizeof(leaf)) return 0;
  for (u64 i = 0; i < n; i++) leaf[i] = name[i];
  leaf[n] = 0;
  if (!pm_path_has_ext_ci(leaf, ".lib")) {
    leaf[n++] = '.'; leaf[n++] = 'l'; leaf[n++] = 'i'; leaf[n++] = 'b';
    leaf[n] = 0;
  }
  for (u32 i = 0; i < a->lib_dirs.n; i++) {
    pm_path_join(a->lib_dirs.v[i], leaf, out, cap);
    if (pm_file_exists(out)) return 1;
  }
  return 0;
}

static void pm_write_link_dep(cstr out, PmArgs* a, cstr* libs, u32 nlibs) {
  if (!a->dependency) return;
  char dep[1024];
  if (a->dep_file) {
    u64 i = 0;
    for (; a->dep_file[i] && i + 1 < sizeof(dep); i++) dep[i] = a->dep_file[i];
    dep[i] = 0;
  } else {
    pm_path_set_ext(out, ".d", dep, sizeof(dep));
  }
  PmBuf b;
  pm_buf_init(&b, a->arena, 0, 0);
  while (b.cap < 4096) pm_buf_grow(&b);
  for (u64 i = 0; out[i]; i++) pm_emit_byte(&b, (u8)out[i]);
  pm_emit_byte(&b, ':');
  for (u32 i = 0; i < a->inputs.n; i++) {
    pm_emit_byte(&b, ' ');
    for (u64 q = 0; a->inputs.v[i][q]; q++) pm_emit_byte(&b, (u8)a->inputs.v[i][q]);
  }
  for (u32 i = 0; i < nlibs; i++) {
    pm_emit_byte(&b, ' ');
    for (u64 q = 0; libs[i][q]; q++) pm_emit_byte(&b, (u8)libs[i][q]);
  }
  pm_emit_byte(&b, '\n');
  pm_write_file(dep, b.p, b.n);
}

static u32 pm_run_link_inputs(PmArgs* a, handle out, handle err, PmArena* arena) {
  cstr lerr = 0;
  if (a->archive) {
    cstr path = a->output;
    cstr* members = a->inputs.v;
    u32 nmembers = a->inputs.n;
    if (!path) {
      if (!nmembers) {
        pm_diag(err, "PM0001", 0, 0, 0, "-ar needs an archive output");
        return PM_E_USAGE;
      }
      path = members[0];
      members++;
      nmembers--;
    }
    if (!pm_write_archive(arena, members, nmembers, path, &lerr)) {
      pm_diag(err, "PM0031", path, 0, 0, lerr ? lerr : "cannot write the archive");
      return PM_E_INTERNAL;
    }
    pm_ws(out, "cprime: wrote ");
    pm_ws(out, path);
    pm_ws(out, "\r\n");
    return PM_OK;
  }

  PmObj* obj = (PmObj*)pm_alloc0(arena, sizeof(PmObj), 8);
  if (!obj) {
    pm_diag(err, "PM0004", a->input, 0, 0, "the linker could not start");
    return PM_E_INTERNAL;
  }
  pm_obj_init(obj, arena);
  for (u32 i = 0; i < a->inputs.n; i++) {
    cstr input = a->inputs.v[i];
    if (pm_ci_eq(input, "rcs")) continue;
    if (!pm_obj_load_link_file(obj, input, !a->resource_only, &lerr)) {
      pm_diag(err, "PM0031", input, 0, 0, lerr ? lerr : "cannot read link input");
      return PM_E_INTERNAL;
    }
    if (a->stats) {
      pm_ws(out, "link arena ");
      pm_write_u64(out, arena->total);
      pm_ws(out, " ");
      pm_ws(out, input);
      pm_ws(out, "\r\n");
    }
  }

  cstr* resolved = (cstr*)pm_alloc0(arena, (a->libs.n + 1) * sizeof(cstr), 8);
  cstr* direct = (cstr*)pm_alloc0(arena, (a->libs.n + 1) * sizeof(cstr), 8);
  if (!resolved || !direct) {
    pm_ws(err, "cprime: link arena used ");
    pm_write_u64(err, arena->total);
    pm_ws(err, " bytes before the allocation failed\r\n");
    pm_diag(err, "PM0004", a->input, 0, 0, "the linker could not start");
    return PM_E_INTERNAL;
  }
  u32 nresolved = 0, ndirect = 0;
  for (u32 i = 0; i < a->libs.n; i++) {
    char path[1024];
    if (pm_find_library(a, a->libs.v[i], path, sizeof(path))) {
      cstr keep = pm_arg_str(a, path);
      resolved[nresolved++] = keep;
      if (!pm_obj_load_link_file(obj, keep, !a->resource_only, &lerr)) {
        pm_diag(err, "PM0031", keep, 0, 0, lerr ? lerr : "cannot read library");
        return PM_E_INTERNAL;
      }
    }
    // Keep the conventional library name available as a DLL fallback even
    // when its import archive was loaded; some exports (and cprime's CRT name
    // aliases) are resolved by the loader by DLL name.
    direct[ndirect++] = a->libs.v[i];
  }

  char path[1024];
  pm_output_path(a->input, a->output, a->resource_only ? ".obj" : ".exe",
                 path, sizeof(path));
  if (a->resource_only) {
    if (!pm_obj_write_coff(obj, path, &lerr)) {
      pm_diag(err, "PM0031", path, 0, 0, lerr ? lerr : "cannot write the object");
      return PM_E_INTERNAL;
    }
  } else {
    if (!pm_link_make_startup(obj, a->entry_name, &lerr)) {
      pm_diag(err, "PM0033", a->input, 0, 0, lerr ? lerr : "no entry point");
      return PM_E_PHASE;
    }
    PmLink k;
    pm_link_init(&k, obj, arena);
    k.lib_dirs = a->lib_dirs.v;
    k.nlib_dirs = a->lib_dirs.n;
    if (a->stats) k.report_missing = 1;
    if (!pm_link_pull_archives(&k, &lerr)) {
      pm_diag(err, "PM0031", path, 0, 0, lerr ? lerr : "an archive member could not be read");
      return PM_E_INTERNAL;
    }
    pm_link_emit_global_wrappers(obj);
    if (!pm_obj_write_exe(&k, path, direct, ndirect, "_start", &lerr)) {
      pm_diag(err, "PM0031", path, 0, 0, lerr ? lerr : "cannot link the image");
      return PM_E_INTERNAL;
    }
  }
  pm_write_link_dep(path, a, resolved, nresolved);
  pm_ws(out, "cprime: wrote ");
  pm_ws(out, path);
  pm_ws(out, "\r\n");
  return PM_OK;
}

static u32 pm_exec_image(cstr path, handle err) {
  PmProcessInfo pi;
  PmStartupInfo si;
  u8* zero = (u8*)&pi;
  for (u64 i = 0; i < sizeof(pi); i++) zero[i] = 0;
  u8* z2 = (u8*)&si;
  for (u64 i = 0; i < sizeof(si); i++) z2[i] = 0;
  si.cb = sizeof(PmStartupInfo);
  char line[1024];
  u64 m = 0;
  line[m++] = '"';
  for (u64 i = 0; path[i] && m + 2 < sizeof(line); i++) line[m++] = path[i];
  line[m++] = '"';
  line[m] = 0;
  if (!CreateProcessA(path, line, 0, 0, 0, 0, 0, 0, &si, &pi)) {
    pm_diag(err, "PM0032", path, 0, 0, "cannot start the program");
    return PM_E_INTERNAL;
  }
  u32 code = 0;
  WaitForSingleObject(pi.process, PM_INFINITE);
  GetExitCodeProcess(pi.process, &code);
  CloseHandle(pi.thread);
  CloseHandle(pi.process);
  return code;
}

static u32 pm_write_assembled_image(PmObj* obj, PmArgs* a,
                                    const u8* asm_text, u64 asm_len,
                                    handle out, handle err) {
  char path[1024];
  pm_output_path(a->input, a->output,
                 pm_wants_asm(a) ? ".s"
                 : (a->compile_only || a->resource_only) ? ".obj" : ".exe",
                 path, sizeof(path));
  cstr lerr = 0;
  if (a->emit_asm) {
    // A raw `.s` input already has its default output name.  A preprocessed
    // `.S`, an `.asm`, stdin, or an explicit -o writes the exact text the
    // assembler consumed.
    if (!pm_eq(path, a->input)) {
      if (!asm_text || !pm_write_file(path, asm_text, asm_len)) {
        pm_diag(err, "PM0031", path, 0, 0, "cannot write assembly");
        return PM_E_INTERNAL;
      }
    }
    pm_ws(out, "cprime: wrote ");
    pm_ws(out, path);
    pm_ws(out, "\r\n");
    return PM_OK;
  }
  if (a->emit_asm_bytes) {
    if (!pm_obj_write_asm_bytes(obj, path, &lerr)) {
      pm_diag(err, "PM0031", path, 0, 0, lerr ? lerr : "cannot write assembly");
      return PM_E_INTERNAL;
    }
    pm_ws(out, "cprime: wrote ");
    pm_ws(out, path);
    pm_ws(out, "\r\n");
    return PM_OK;
  }
  if (a->compile_only || a->resource_only) {
    if (!pm_obj_write_coff(obj, path, &lerr)) {
      pm_diag(err, "PM0031", path, 0, 0, lerr ? lerr : "cannot write the object");
      return PM_E_INTERNAL;
    }
    if (!a->run) {
      pm_ws(out, "cprime: wrote ");
      pm_ws(out, path);
      pm_ws(out, "\r\n");
      return PM_OK;
    }
  } else {
    if (!pm_link_make_startup(obj, a->entry_name, &lerr)) {
      pm_diag(err, "PM0033", a->input, 0, 0, lerr ? lerr : "no entry point");
      return PM_E_PHASE;
    }
    PmLink k;
    pm_link_init(&k, obj, obj->arena);
    k.lib_dirs = a->lib_dirs.v;
    k.nlib_dirs = a->lib_dirs.n;
    if (a->stats) k.report_missing = 1;
    if (!pm_link_pull_archives(&k, &lerr)) {
      pm_diag(err, "PM0031", path, 0, 0, lerr ? lerr : "an archive member could not be read");
      return PM_E_INTERNAL;
    }
    pm_link_emit_global_wrappers(obj);
    if (!pm_obj_write_exe(&k, path, a->libs.v, a->libs.n, "_start", &lerr)) {
      pm_diag(err, "PM0031", path, 0, 0, lerr ? lerr : "cannot link the image");
      return PM_E_INTERNAL;
    }
    if (!a->run) {
      pm_ws(out, "cprime: wrote ");
      pm_ws(out, path);
      pm_ws(out, "\r\n");
      return PM_OK;
    }
  }
  return pm_exec_image(path, err);
}

// --- multi-module driver ----------------------------------------------------
//
// Every input is first turned into the same PmObj module shape: a source file
// through preprocessing and parsing, an assembly file through `.S`
// preprocessing (when requested) and the x64 assembler, and a COFF input
// through the existing COFF reader.  The modules are then merged and linked in
// one pass, so mixed C, C++, `.s`, `.S`, objects, and archives behave like one
// linker invocation.

static u32 pm_pp_source_run(PmArgs* a, cstr input, u8 kind, int builtins,
                            PmArena* arena, Pp** out_pp, handle err) {
  *out_pp = 0;
  if (!pm_eq(input, "-") && !pm_file_exists(input)) {
    pm_diag(err, "PM0003", input, 0, 0, "cannot read input file");
    return PM_E_FILE;
  }
  Pp* pp = (Pp*)pm_alloc0(arena, sizeof(Pp), 8);
  if (!pp) {
    pm_diag(err, "PM0004", input, 0, 0, "preprocessor could not start");
    return PM_E_INTERNAL;
  }
  pp_init(pp, arena);
  int c_input = kind == PM_IK_C;
  pp->builtins_prelude = builtins;
  if (c_input) pp_undef(pp, "__cplusplus", 11);
  cstr path_diag = 0;
  if (!pm_pp_prepare_paths(a, pp, arena, &path_diag)) {
    pm_diag(err, "PM0035", pm_self_path(), 0, 0,
            path_diag ? path_diag : "could not resolve the shipped include directories");
    return PM_E_FILE;
  }
  for (u32 i = 0; i < a->defs.n; i++) pp_define_cmdline(pp, a->defs.v[i]);
  for (u32 i = 0; i < a->undefs.n; i++)
    pp_undef(pp, a->undefs.v[i], (u32)pm_len(a->undefs.v[i]));
  if (pm_eq(input, "-")) {
    PmBytes in;
    if (!pm_args_stdin(a, &in)) {
      pm_diag(err, "PM0003", input, 0, 0, "cannot read standard input");
      return PM_E_FILE;
    }
    pp->given = in.data;
    pp->given_len = in.len;
    pp->given_name = input;
  }
  if (!pp_run_with_forced(pp, input, a->forced_includes.v,
                          a->forced_includes.n)) {
    pm_diag(err, pp->err.code, pp->err.file, pp->err.line, pp->err.col,
            pp->err.msg);
    return PM_E_LEX;
  }
  *out_pp = pp;
  return PM_OK;
}

static u32 pm_compile_source_module(PmArgs* a, cstr input, u8 kind,
                                    PmArena* arena,
                                    PmObj** out_obj, handle err) {
  *out_obj = 0;
  int c_input = kind == PM_IK_C;
  Pp* pp = 0;
  u32 rc = pm_pp_source_run(a, input, kind, c_input ? 0 : 1, arena, &pp, err);
  if (rc != PM_OK) return rc;

  PmComp* comp = (PmComp*)pm_alloc0(arena, sizeof(PmComp), 8);
  PmObj* obj = (PmObj*)pm_alloc0(arena, sizeof(PmObj), 8);
  PmP* p = (PmP*)pm_alloc0(arena, sizeof(PmP), 8);
  if (!comp || !obj || !p) {
    pm_diag(err, "PM0004", input, 0, 0, "the compiler could not start");
    return PM_E_INTERNAL;
  }
  pm_type_init(comp);
  comp->arena = arena;
  pm_obj_init(obj, arena);
  p->c = comp;
  p->obj = obj;
  p->pp = pp;
  p->scope = &p->file_scope;
  p->clink_depth = c_input ? 1 : 0;
  pm_parse_unit(p);
  if (!p->failed) {
    pm_emit_runtime(p);
    pm_emit_global_inits(p);
  }
  if (p->failed) {
    cstr msg = p->err_msg ? p->err_msg : "the input could not be compiled";
    if (!p->err_msg) {
      if (p->pp && p->at < p->pp->out.n) {
        const PmTok* t = &p->pp->out.v[p->at];
        p->err_line = t->line;
        p->err_col = t->col ? t->col : 1;
      }
      if (!p->err_file || !p->err_file[0]) p->err_file = input;
    }
    pm_diag(err, "PM0030", p->err_file ? p->err_file : input,
            p->err_line, p->err_col, msg);
    return PM_E_LEX;
  }
  pm_emit_link_directives(obj, pp);
  *out_obj = obj;
  return PM_OK;
}

static u32 pm_pp_asm_run(PmArgs* a, cstr input, PmArena* arena,
                         Pp** out_pp, handle err) {
  *out_pp = 0;
  Pp* pp = (Pp*)pm_alloc0(arena, sizeof(Pp), 8);
  if (!pp) {
    pm_diag(err, "PM0004", input, 0, 0, "preprocessor could not start");
    return PM_E_INTERNAL;
  }
  pp_init(pp, arena);
  pp->builtins_prelude = 0;
  pp->asm_mode = 1;
  pp_undef(pp, "__cplusplus", 11);
  pp_define_number(pp, "__ASSEMBLER__", 1);
  cstr path_diag = 0;
  if (!pm_pp_prepare_paths(a, pp, arena, &path_diag)) {
    pm_diag(err, "PM0035", pm_self_path(), 0, 0,
            path_diag ? path_diag : "could not resolve the shipped include directories");
    return PM_E_FILE;
  }
  for (u32 i = 0; i < a->defs.n; i++) pp_define_cmdline(pp, a->defs.v[i]);
  for (u32 i = 0; i < a->undefs.n; i++)
    pp_undef(pp, a->undefs.v[i], (u32)pm_len(a->undefs.v[i]));
  if (pm_eq(input, "-")) {
    PmBytes in;
    if (!pm_args_stdin(a, &in)) {
      pm_diag(err, "PM0003", input, 0, 0, "cannot read standard input");
      return PM_E_FILE;
    }
    pp->given = in.data;
    pp->given_len = in.len;
    pp->given_name = input;
  }
  if (!pp_run_with_forced(pp, input, a->forced_includes.v,
                          a->forced_includes.n)) {
    pm_diag(err, pp->err.code, pp->err.file, pp->err.line, pp->err.col,
            pp->err.msg);
    return PM_E_LEX;
  }
  *out_pp = pp;
  return PM_OK;
}

static u32 pm_asm_text(PmArgs* a, cstr input, u8 kind, PmArena* arena,
                       PmBuf* pre, PmBytes* raw, const u8** src_out,
                       u64* len_out, handle err) {
  raw->data = 0;
  raw->len = raw->cap = 0;
  pm_buf_init(pre, arena, 0, 0);
  if (kind == PM_IK_ASM_PP) {
    Pp* pp = 0;
    u32 rc = pm_pp_asm_run(a, input, arena, &pp, err);
    if (rc != PM_OK) return rc;
    if (!pm_render_preprocessed(pp, pre)) {
      pm_diag(err, "PM0004", input, 0, 0,
              "out of memory rendering preprocessed assembly");
      return PM_E_INTERNAL;
    }
    *src_out = pre->p;
    *len_out = pre->n;
    return PM_OK;
  }
  if (pm_eq(input, "-")) {
    PmBytes in;
    if (!pm_args_stdin(a, &in)) {
      pm_diag(err, "PM0003", input, 0, 0, "cannot read standard input");
      return PM_E_FILE;
    }
    *src_out = in.data;
    *len_out = in.len;
    return PM_OK;
  }
  if (!pm_read_file(input, raw)) {
    pm_diag(err, "PM0003", input, 0, 0, "cannot read input file");
    return PM_E_FILE;
  }
  *src_out = raw->data;
  *len_out = raw->len;
  return PM_OK;
}

static u32 pm_assemble_file_module(PmArgs* a, cstr input, u8 kind,
                                   PmArena* arena,
                                   PmObj** out_obj, handle err) {
  *out_obj = 0;
  PmObj* obj = (PmObj*)pm_alloc0(arena, sizeof(PmObj), 8);
  if (!obj) {
    pm_diag(err, "PM0004", input, 0, 0, "assembler could not start");
    return PM_E_INTERNAL;
  }
  pm_obj_init(obj, arena);
  const u8* src = 0;
  u64 len = 0;
  PmBytes raw;
  PmBuf pre;
  u32 rc = pm_asm_text(a, input, kind, arena, &pre, &raw, &src, &len, err);
  if (rc != PM_OK) return rc;
  u32 line = 0;
  cstr aerr = 0;
  int ok = pm_obj_assemble(obj, src, len, input, &line, &aerr);
  if (raw.data) VirtualFree(raw.data, 0, PM_MEM_RELEASE);
  if (!ok) {
    pm_diag(err, "PM0030", input, line, 1,
            aerr ? aerr : "assembly could not be read");
    return PM_E_LEX;
  }
  *out_obj = obj;
  return PM_OK;
}

static int pm_merge_obj(PmObj* dst, PmObj* src, cstr* err) {
  *err = 0;
  u64 base[PM_SEC_MAX];
  for (u32 s = 0; s < PM_SEC_MAX; s++) {
    base[s] = dst->sec[s].n;
    if (!src->sec[s].n) continue;
    if (s == PM_SEC_BSS) {
      base[s] = pm_obj_sec_zeros(dst, s, src->sec[s].n, 16);
    } else {
      base[s] = pm_obj_sec_append(dst, s, src->sec[s].p, src->sec[s].n, 16);
    }
    if (dst->sec[s].overflow) {
      *err = "out of memory merging translation units";
      return 0;
    }
  }
  u32* smap = (u32*)pm_alloc0(dst->arena, (u64)(src->nsyms + 1) * sizeof(u32), 8);
  if (!smap) { *err = "out of memory merging symbols"; return 0; }
  for (u32 i = 0; i < src->nsyms; i++) {
    PmOutSym* s = src->syms[i];
    PmOutSym* d = 0;
    int special = pm_eq(s->name, "__cprime_init") || pm_eq(s->name, "__cprime_fini");
    int local = !s->is_global || special
                || (s->name[0] == '.' && s->name[1] == 'L');
    if (s->defined && local) {
      d = pm_obj_sym_unique(dst, s->name[0] ? s->name : "module$local", i + 1);
      if (d) {
        d->defined = 1;
        d->section = s->section;
        d->offset = (s->section < PM_SEC_MAX ? base[s->section] : 0) + s->offset;
        d->is_func = s->is_func;
        d->is_global = 0;
        d->is_weak = s->is_weak;
        d->size = s->size;
      }
    } else if (s->defined) {
      PmOutSym* prior = pm_obj_sym_find(dst, s->name);
      d = pm_obj_sym(dst, s->name);
      if (d) {
        int replace = !prior || (!prior->defined && !prior->import_dll_name)
                      || (prior->defined && prior->is_weak && !s->is_weak);
        if (replace) {
          d->defined = 1;
          d->section = s->section;
          d->offset = (s->section < PM_SEC_MAX ? base[s->section] : 0) + s->offset;
          d->is_func = s->is_func;
          d->is_global = 1;
          d->is_weak = s->is_weak;
          d->size = s->size;
        }
      }
    } else {
      d = pm_obj_sym(dst, s->name);
    }
    if (!d) { *err = "out of memory merging symbols"; return 0; }
    smap[i] = d->index;
  }
  for (u32 i = 0; i < src->nrel; i++) {
    PmReloc* r = &src->rel[i];
    if (r->section >= PM_SEC_MAX || r->sym >= src->nsyms) continue;
    pm_obj_reloc_add(dst, base[r->section] + r->at, r->kind, r->section,
                     smap[r->sym], r->addend);
  }
  return 1;
}

static u32 pm_build_combined(PmArgs* a, PmArena* arena,
                             handle out, handle err) {
  PmObj* all = (PmObj*)pm_alloc0(arena, sizeof(PmObj), 8);
  if (!all) {
    pm_diag(err, "PM0004", a->input, 0, 0, "linker could not start");
    return PM_E_INTERNAL;
  }
  pm_obj_init(all, arena);
  for (u32 i = 0; i < a->inputs.n; i++) {
    cstr input = a->inputs.v[i];
    u8 kind = pm_input_kind_at(a, i);
    PmObj* mod = 0;
    u32 rc = PM_OK;
    if (pm_kind_source(kind)) {
      rc = pm_compile_source_module(a, input, kind, arena, &mod, err);
    } else if (pm_kind_asm(kind)) {
      rc = pm_assemble_file_module(a, input, kind, arena, &mod, err);
    } else {
      cstr lerr = 0;
      if (!pm_obj_load_link_file(all, input, !a->resource_only, &lerr)) {
        pm_diag(err, "PM0031", input, 0, 0,
                lerr ? lerr : "cannot read link input");
        return PM_E_INTERNAL;
      }
      continue;
    }
    if (rc != PM_OK) return rc;
    cstr merr = 0;
    if (!mod || !pm_merge_obj(all, mod, &merr)) {
      pm_diag(err, "PM0031", input, 0, 0,
              merr ? merr : "cannot merge translation unit");
      return PM_E_INTERNAL;
    }
  }

  cstr* resolved = (cstr*)pm_alloc0(arena, (a->libs.n + 1) * sizeof(cstr), 8);
  cstr* direct = (cstr*)pm_alloc0(arena, (a->libs.n + 1) * sizeof(cstr), 8);
  if (!resolved || !direct) {
    pm_diag(err, "PM0004", a->input, 0, 0, "linker could not allocate libraries");
    return PM_E_INTERNAL;
  }
  u32 nresolved = 0, ndirect = 0;
  for (u32 i = 0; i < a->libs.n; i++) {
    char lp[1024];
    if (pm_find_library(a, a->libs.v[i], lp, sizeof(lp))) {
      cstr keep = pm_arg_str(a, lp);
      cstr lerr = 0;
      resolved[nresolved++] = keep;
      if (!pm_obj_load_link_file(all, keep, !a->resource_only, &lerr)) {
        pm_diag(err, "PM0031", keep, 0, 0,
                lerr ? lerr : "cannot read library");
        return PM_E_INTERNAL;
      }
    }
    direct[ndirect++] = a->libs.v[i];
  }

  char path[1024];
  pm_output_path(a->input, a->output,
                 (a->compile_only || a->resource_only) ? ".obj" : ".exe",
                 path, sizeof(path));
  cstr lerr = 0;
  if (a->compile_only || a->resource_only) {
    if (!pm_obj_write_coff(all, path, &lerr)) {
      pm_diag(err, "PM0031", path, 0, 0,
              lerr ? lerr : "cannot write the object");
      return PM_E_INTERNAL;
    }
  } else {
    if (!pm_link_make_startup(all, a->entry_name, &lerr)) {
      pm_diag(err, "PM0033", a->input, 0, 0, lerr ? lerr : "no entry point");
      return PM_E_PHASE;
    }
    PmLink k;
    pm_link_init(&k, all, arena);
    k.lib_dirs = a->lib_dirs.v;
    k.nlib_dirs = a->lib_dirs.n;
    if (a->stats) k.report_missing = 1;
    if (!pm_link_pull_archives(&k, &lerr)) {
      pm_diag(err, "PM0031", path, 0, 0,
              lerr ? lerr : "an archive member could not be read");
      return PM_E_INTERNAL;
    }
    pm_link_emit_global_wrappers(all);
    if (!pm_obj_write_exe(&k, path, direct, ndirect, "_start", &lerr)) {
      pm_diag(err, "PM0031", path, 0, 0, lerr ? lerr : "cannot link the image");
      return PM_E_INTERNAL;
    }
  }
  pm_write_link_dep(path, a, resolved, nresolved);
  if (!a->run) {
    pm_ws(out, "cprime: wrote ");
    pm_ws(out, path);
    pm_ws(out, "\r\n");
    return PM_OK;
  }
  return pm_exec_image(path, err);
}

static u32 pm_preprocess_only(PmArgs* a, handle out, handle err,
                              PmArena* arena) {
  handle oh = out;
  int close_output = 0;
  if (a->output && !pm_eq(a->output, "-")) {
    oh = CreateFileA(a->output, PM_ACCESS_WRITE, 0, 0, PM_CREATE_ALWAYS,
                     PM_ATTR_NORMAL, 0);
    if ((u64)oh == PM_INVALID_HANDLE) {
      pm_diag(err, "PM0031", a->output, 0, 0, "cannot write preprocessed output");
      return PM_E_INTERNAL;
    }
    close_output = 1;
  }

  for (u32 i = 0; i < a->inputs.n; i++) {
    cstr input = a->inputs.v[i];
    u8 kind = pm_input_kind_at(a, i);
    if (kind == PM_IK_LINK) continue;
    Pp* pp = 0;
    u32 rc = pm_kind_asm(kind)
             ? pm_pp_asm_run(a, input, arena, &pp, err)
             : pm_pp_source_run(a, input, kind, 0, arena, &pp, err);
    if (rc != PM_OK) {
      if (close_output) CloseHandle(oh);
      return rc;
    }
    pm_print_preprocessed(pp, oh);
    pp_flush();
    if (a->tokens) {
      PmUnit u;
      u.toks = pp->out.v;
      u.ntoks = pp->out.n;
      u.at = 0;
      u.decls = u.stmts = u.exprs = u.directives = u.blocks = 0;
      pm_stmt(&u);
      pm_print_tokens(&u);
    }
  }
  if (close_output) CloseHandle(oh);
  return PM_OK;
}

static u32 pm_run_inner(PmArgs* a, PmArena* arena) {
  handle out = GetStdHandle(PM_STD_OUT);
  handle err = GetStdHandle(PM_STD_ERR);
  // Where the run's time went, for `-stats`: the input is read and preprocessed,
  // the front end parses and emits, and the writer lays the image down.  A
  // compiler this size is judged on the shape the numbers show, and this is the
  // measurement that names which of the three is paying.
  i64 t_a = 0, t_b = 0, t_c = 0, t_d = 0, hz = 0;
  QueryPerformanceFrequency(&hz);
  QueryPerformanceCounter(&t_a);

  if (a->help || (!a->input && !a->bad && !a->pack_dir && !a->search_dirs)) {
    pm_usage(out);
    return a->help ? PM_OK : PM_E_USAGE;
  }
  if (a->bad) {
    pm_diag(err, "PM0001", 0, 0, 0, a->bad_opt);
    pm_usage(err);
    return PM_E_USAGE;
  }

  // `-print-search-dirs`: the layout the compiler will use, printed and done.
  // A packed image unpacks here, so the report is also the first-use install.
  if (a->search_dirs) {
    pm_print_search_dirs();
    return PM_OK;
  }

  // `-pack <dir> -o <out>`: a copy of this image with <dir>'s tree appended as
  // the payload a copy of the exe unpacks for itself on first use.
  if (a->pack_dir) {
    if (!a->output) {
      pm_diag(err, "PM0001", 0, 0, 0, "-pack needs -o <out.exe>");
      return PM_E_USAGE;
    }
    if (!pm_pack_self(a->pack_dir, a->output)) {
      pm_diag(err, "PM0034", a->pack_dir, 0, 0, "could not pack this directory");
      return PM_E_FILE;
    }
    return PM_OK;
  }

  if (a->pre) {
    pm_arena_init(arena, 64 * 1024);
    if (pm_arena_full(arena)) {
      pm_diag(err, "PM0004", a->input, 0, 0, "arena could not be allocated");
      return PM_E_INTERNAL;
    }
    return pm_preprocess_only(a, out, err, arena);
  }

  if (pm_wants_asm(a) && a->inputs.n != 1) {
    pm_diag(err, "PM0001", a->input, 0, 0,
            "assembly text output requires exactly one input file");
    return PM_E_USAGE;
  }

  // Translation-unit compilation and linking: any assembly input, or more than
  // one input, takes the module pipeline.  A literal-looking `-S`/`-Sbytes`
  // request remains a single-unit export because one output text file cannot
  // represent several independent section streams without ambiguity.
  if (!a->archive && !a->tokens && !a->why && !pm_wants_asm(a)) {
    int has_asm = 0;
    for (u32 i = 0; i < a->inputs.n; i++)
      if (pm_kind_asm(pm_input_kind_at(a, i))) has_asm = 1;
    if (has_asm || a->inputs.n > 1) {
      pm_arena_init(arena, 64 * 1024);
      if (pm_arena_full(arena)) {
        pm_diag(err, "PM0004", a->input, 0, 0, "arena could not be allocated");
        return PM_E_INTERNAL;
      }
      return pm_build_combined(a, arena, out, err);
    }
  }

  u8 first_kind = a->input ? pm_input_kind_at(a, 0) : PM_IK_LINK;
  if (!a->archive && a->input && pm_kind_asm(first_kind)) {
    if (a->tokens || a->why) {
      pm_diag(err, "PM0001", a->input, 0, 0,
              "this analysis option is not supported for assembly input");
      return PM_E_USAGE;
    }
    PmArena asm_arena;
    pm_arena_init(&asm_arena, 64 * 1024);
    if (pm_arena_full(&asm_arena)) {
      pm_diag(err, "PM0004", a->input, 0, 0, "arena could not be allocated");
      return PM_E_INTERNAL;
    }
    PmObj* obj = (PmObj*)pm_alloc0(&asm_arena, sizeof(PmObj), 8);
    if (!obj) {
      pm_diag(err, "PM0004", a->input, 0, 0, "assembler could not start");
      return PM_E_INTERNAL;
    }
    pm_obj_init(obj, &asm_arena);
    PmBuf pre;
    PmBytes raw;
    const u8* src = 0;
    u64 len = 0;
    u32 rc = pm_asm_text(a, a->input, first_kind, &asm_arena,
                         &pre, &raw, &src, &len, err);
    if (rc != PM_OK) return rc;
    u32 line = 0;
    cstr aerr = 0;
    int ok = pm_obj_assemble(obj, src, len, a->input, &line, &aerr);
    if (raw.data) VirtualFree(raw.data, 0, PM_MEM_RELEASE);
    if (!ok) {
      pm_diag(err, "PM0030", a->input, line, 1,
              aerr ? aerr : "assembly could not be read");
      return PM_E_LEX;
    }
    return pm_write_assembled_image(obj, a, src, len, out, err);
  }

  if (a->archive || (a->input && !pm_kind_source(first_kind))) {
    PmArena link_arena;
    pm_arena_init(&link_arena, 64 * 1024);
    if (pm_arena_full(&link_arena)) {
      pm_diag(err, "PM0004", a->input, 0, 0, "arena could not be allocated");
      return PM_E_INTERNAL;
    }
    return pm_run_link_inputs(a, out, err, &link_arena);
  }

  if (!pm_eq(a->input, "-") && !pm_file_exists(a->input)) {
    pm_diag(err, "PM0003", a->input, 0, 0, "cannot read input file");
    return PM_E_FILE;
  }

  // The arena is supplied by the wrapper so a batch job can release it before
  // the next translation unit begins.
  pm_arena_init(arena, 64 * 1024);
  if (pm_arena_full(arena)) {
    pm_diag(err, "PM0004", a->input, 0, 0, "arena could not be allocated");
    return PM_E_INTERNAL;
  }

  int c_input = first_kind == PM_IK_C;
  int builtins = !c_input && (a->compile_only || pm_wants_asm(a) || a->run
                              || a->output || a->why) ? 1 : 0;
  Pp* pp = 0;
  u32 pp_rc = pm_pp_source_run(a, a->input, first_kind, builtins,
                               arena, &pp, err);
  if (pp_rc != PM_OK) return pp_rc;
  QueryPerformanceCounter(&t_b);

  if (a->compile_only || pm_wants_asm(a) || a->run || a->output || a->why) {
    // The front end runs over the preprocessed stream and emits as it goes.
    // The compiler's own state is arena-allocated: its tables are kilobytes
    // wide and the host charges a stack probe for a frame that large.
    PmComp* comp = (PmComp*)pm_alloc0(arena, sizeof(PmComp), 8);
    PmObj* obj = (PmObj*)pm_alloc0(arena, sizeof(PmObj), 8);
    PmP* p = (PmP*)pm_alloc0(arena, sizeof(PmP), 8);
    if (!comp || !obj || !p) {
      pm_diag(err, "PM0004", a->input, 0, 0, "the compiler could not start");
      return PM_E_INTERNAL;
    }
    pm_type_init(comp);
    comp->arena = arena;
    pm_obj_init(obj, arena);
    if (a->emit_asm) pm_rec_start(obj);
    p->c = comp;
    p->obj = obj;
    p->pp = pp;
    p->scope = &p->file_scope;
    p->why = a->why ? 1 : 0;
    // A C translation unit gives every function C linkage.  Signature-based
    // C++ naming made that explicit: without this, clKhashp.c defined a
    // decorated `khp_init` while its C++ callers referred to the C name.
    p->clink_depth = c_input ? 1 : 0;

    pm_parse_unit(p);
    // A program needs somewhere to start; saying so is clearer than letting the
    // writer report that the entry point is nowhere.
    int wants_artifact = a->compile_only || pm_wants_asm(a) || a->run || a->output;
    // `-c` writes a *translation unit*: no startup, no entry point, no
    // requirement that the unit have one.  The check below is the image's.
    if (wants_artifact && !a->compile_only && !pm_wants_asm(a) && !p->failed
        && !pm_scope_find_in(&p->file_scope, "main")
        && !pm_scope_find_in(&p->file_scope, "_start")) {
      pm_diag(err, "PM0033", a->input, 0, 0,
              "no entry point: define main or _start");
      return PM_E_PHASE;
    }
    if (wants_artifact && !p->failed) pm_emit_runtime(p);
    // Dynamic initialization belongs to the translation unit, not only to a
    // single-file executable.  A `-c` object is linked later, and every object
    // carries its own synthesized constructors/destructors for the linker's
    // startup to call.  Leaving this inside `pm_emit_startup` meant `-c`
    // objects had `.bss` storage but no initializer at all, so a static
    // `clMutex` reached `EnterCriticalSection` with a zeroed CRITICAL_SECTION.
    if (wants_artifact && !p->failed) pm_emit_global_inits(p);
    if (wants_artifact && !a->compile_only && !pm_wants_asm(a) && !p->failed)
      pm_emit_startup(p);
    // A function map for the sampling profiler (`-Gate profile`): one line per
    // defined function symbol, `<name> <offset> <size>`.  It is written from the
    // same symbol table the linker uses, so a sample's address can be named.
    if (a->map_path && !p->failed) pm_write_function_map(p, a->map_path);
    if (p->failed) {
      pm_rec_stop(obj);
      // A failure with no message of its own is located at the token the parser
      // stopped on: an internal `p->failed = 1` used to print the bare "the input
      // could not be compiled" with line 0, which no one can act on
      // (`test_condition_variable_handshake.cpp` and
      // `test_mutex_thread_exclusion.cpp` both hit that shape).
      if (!p->err_msg || !p->err_msg[0]) {
        if (p->pp && p->at < p->pp->out.n) {
          const PmTok* t0 = &p->pp->out.v[p->at];
          p->err_line = t0->line;
          p->err_col = (t0->col ? t0->col : 1);
        }
        // The file, too: an internal failure can happen before the parser has
        // named one, and a location with no file is not a location.
        if (!p->err_file || !p->err_file[0]) p->err_file = a->input;
        // And a *reason*: the token the parser stopped on, plus the function
        // whose body was being emitted.  An internal failure used to arrive as
        // "the input could not be compiled" with a line and nothing else, which
        // names no mechanism (`test_condition_variable_handshake.cpp:28:5`,
        // `test_cpp16_shared_mutex`'s 41:5, `test_mutex_thread_exclusion.cpp`).
        static char why[512];
        u32 wk = 0;
        for (cstr s = "the input could not be compiled"; *s && wk + 1 < sizeof(why); s++) why[wk++] = *s;
        if (p->cur_func && p->cur_func->name && p->cur_func->name[0]) {
          for (cstr s = " while emitting '"; *s && wk + 1 < sizeof(why); s++) why[wk++] = *s;
          for (u32 i = 0; p->cur_func->name[i] && wk + 1 < sizeof(why); i++) why[wk++] = p->cur_func->name[i];
          if (wk + 1 < sizeof(why)) why[wk++] = '\'';
        }
        if (p->pp && p->at < p->pp->out.n) {
          const PmTok* t1 = &p->pp->out.v[p->at];
          if (t1->kind != PM_TK_END && t1->text && t1->len) {
            for (cstr s = " at token '"; *s && wk + 1 < sizeof(why); s++) why[wk++] = *s;
            for (u32 i = 0; i < t1->len && i < 32 && wk + 1 < sizeof(why); i++) why[wk++] = t1->text[i];
            if (wk + 1 < sizeof(why)) why[wk++] = '\'';
          }
        }
        why[wk] = 0;
        if (wk) p->err_msg = why;
      }
      pm_diag(err, "PM0030", p->err_file, p->err_line, p->err_col,
              p->err_msg ? p->err_msg : "the input could not be compiled");
      return PM_E_LEX;
    }
    if (!wants_artifact) return PM_OK;   // -why-expr: evidence, no artifact

    char path[1024];
    pm_output_path(a->input, a->output,
                   pm_wants_asm(a) ? ".s"
                   : (a->compile_only || a->resource_only) ? ".obj" : ".exe",
                   path, sizeof(path));

  pm_emit_link_directives(obj, pp);
  PmLink k;
  pm_link_init(&k, obj, arena);
  cstr lerr = 0;
  QueryPerformanceCounter(&t_c);
  if (pm_wants_asm(a)) {
    pm_rec_stop(obj);
    int wrote = a->emit_asm
                ? pm_obj_write_asm_mnemonic(obj, path, &lerr)
                : pm_obj_write_asm_bytes(obj, path, &lerr);
    if (!wrote) {
      handle e2 = GetStdHandle(PM_STD_ERR);
      pm_ws(e2, "cprime: error PM0031: cannot write assembly: ");
      pm_ws(e2, lerr ? lerr : "unknown reason");
      pm_ws(e2, "\r\n");
      return PM_E_INTERNAL;
    }
    pm_write_source_dep(a, pp);
    pm_ws(out, "cprime: wrote ");
    pm_ws(out, path);
    pm_ws(out, "\r\n");
    return PM_OK;
  }
  if (a->compile_only) {
    // `-c`: the object writer.  The linker's import directory, the entry point
    // and the base relocations are the image's business and are not reached.
    if (!pm_obj_write_coff(obj, path, &lerr)) {
      handle e2 = GetStdHandle(PM_STD_ERR);
      pm_ws(e2, "cprime: error PM0031: cannot write the object: ");
      pm_ws(e2, lerr ? lerr : "unknown reason");
      pm_ws(e2, "\r\n");
      return PM_E_INTERNAL;
    }
    if (!a->run) {
      pm_write_source_dep(a, pp);
      pm_ws(out, "cprime: wrote ");
      pm_ws(out, path);
      pm_ws(out, "\r\n");
      return PM_OK;
    }
  }
  if (!pm_obj_write_exe(&k, path, a->libs.v, a->libs.n, "_start", &lerr)) {
      handle e2 = GetStdHandle(PM_STD_ERR);
      pm_ws(e2, "cprime: error PM0031: cannot link: ");
      pm_ws(e2, lerr ? lerr : "unknown reason");
      pm_ws(e2, "\r\n");
      return PM_E_INTERNAL;
    }
  if (!a->run) {
    pm_write_source_dep(a, pp);
    QueryPerformanceCounter(&t_d);
    if (a->stats) {
      pm_ws(out, "phases us: read+pp ");
      pm_write_u64(out, hz ? (u64)((t_b - t_a) * 1000000 / hz) : 0);
      pm_ws(out, ", parse+emit ");
      pm_write_u64(out, hz ? (u64)((t_c - t_b) * 1000000 / hz) : 0);
      pm_ws(out, ", link+write ");
      pm_write_u64(out, hz ? (u64)((t_d - t_c) * 1000000 / hz) : 0);
      pm_ws(out, "\r\n");
    }
    pm_ws(out, "cprime: wrote ");
    pm_ws(out, path);
    pm_ws(out, "\r\n");
    return PM_OK;
  }

    // `-run`: run what was just built and hand back its exit code.
    return pm_exec_image(path, err);
  }

  PmUnit u;
  u.toks = pp->out.v;
  u.ntoks = pp->out.n;
  u.at = 0;
  u.decls = u.stmts = u.exprs = u.directives = u.blocks = 0;
  pm_stmt(&u);

  if (a->tokens) pm_print_tokens(&u);
  if (a->stats) pm_print_stats(&u, arena);
  return PM_OK;
}

static u32 pm_run(PmArgs* a) {
  PmArena arena;
  arena.head = 0;
  arena.total = 0;
  arena.chunks = 0;
  arena.failed = 0;
  u32 result = pm_run_inner(a, &arena);
  if (arena.head) pm_arena_free(&arena);
  if (a->stdin_bytes.data) {
    VirtualFree(a->stdin_bytes.data, 0, PM_MEM_RELEASE);
    a->stdin_bytes.data = 0;
    a->stdin_bytes.len = a->stdin_bytes.cap = 0;
  }
  return result;
}

static u32 pm_run_batch(cstr path, int keep_going, int markers) {
  PmBytes file;
  if (!pm_read_file(path, &file)) {
    handle e = GetStdHandle(PM_STD_ERR);
    pm_ws(e, "cprime: error PM0018: cannot read batch file: ");
    pm_ws(e, path);
    pm_ws(e, "\r\n");
    return PM_E_FILE;
  }
  char* p = (char*)file.data;
  u32 result = PM_OK;
  u32 batch_job = 0;
  while (*p) {
    while (*p == '\r' || *p == '\n' || *p == ' ' || *p == '\t') p++;
    if (!*p) break;
    char* line = p;
    while (*p && *p != '\r' && *p != '\n') p++;
    if (*p) { *p = 0; p++; }
    batch_job++;

    PmArgs job;
    PmArena job_arena;
    pm_arena_init(&job_arena, 64 * 1024);
    job.arena = &job_arena;
    job.inputs.v = 0; job.inputs.n = job.inputs.cap = 0;
    job.input_types.v = 0; job.input_types.n = job.input_types.cap = 0;
    job.input_force = PM_X_AUTO;
    job.input = 0; job.output = 0;
    job.help = job.pre = job.tokens = job.compile_only = job.run = 0;
    job.emit_asm = job.emit_asm_bytes = 0;
    job.why = job.stats = job.bad = 0;
    job.bad_opt = "";
    job.map_path = 0; job.anchor = 0;
    job.inc_dirs.v = job.defs.v = job.undefs.v = job.libs.v =
    job.lib_dirs.v = job.forced_includes.v = 0;
    job.inc_dirs.n = job.inc_dirs.cap = job.defs.n = job.defs.cap = 0;
    job.undefs.n = job.undefs.cap = job.libs.n = job.libs.cap = 0;
    job.lib_dirs.n = job.lib_dirs.cap =
    job.forced_includes.n = job.forced_includes.cap = 0;
    job.pack_dir = 0; job.search_dirs = 0;
    job.resource_only = job.archive = job.dependency = job.warnings_as_error = 0;
    job.dep_file = 0; job.subsystem = 0; job.entry_name = 0; job.opt_level = 0;
    job.stdin_bytes.data = 0;
    job.stdin_bytes.len = job.stdin_bytes.cap = 0;
    job.stdin_loaded = job.stdin_failed = 0;
    pm_parse_args_text(&job, line, 0);
    handle e = GetStdHandle(PM_STD_ERR);
    u64 started = GetTickCount64();
    if (markers) {
      pm_ws(e, "# cprime batch start ");
      pm_write_u64(e, batch_job);
      pm_ws(e, "\r\n");
    }
    u32 job_result = pm_run(&job);
    if (job_result) result = job_result;
    u64 elapsed = GetTickCount64() - started;
    if (markers) {
      pm_ws(e, "# cprime batch end ");
      pm_write_u64(e, batch_job);
      pm_ws(e, " ");
      pm_write_u64(e, job_result);
      pm_ws(e, " ");
      pm_write_u64(e, elapsed);
      pm_ws(e, "\r\n");
    }
    pm_arena_free(&job_arena);
    if (job_result != PM_OK && !keep_going) break;
  }
  VirtualFree(file.data, 0, PM_MEM_RELEASE);
  return result;
}

// The entry point.  There is no runtime underneath this file, so the command
// line comes from the operating system directly and the exit is the
// operating system's (pm_os.h).
#ifdef __cplusplus
extern "C"
#endif
void _start(void) {
  cstr batch_line = GetCommandLineA();
  char batch_exe[1024], batch_file[1024], batch_tail[8];
  pm_next_arg(&batch_line, batch_exe, sizeof(batch_exe));
  int batch_first = pm_next_arg(&batch_line, batch_file, sizeof(batch_file));
  if (batch_first && batch_file[0] == '@' && batch_file[1] &&
      !pm_next_arg(&batch_line, batch_tail, sizeof(batch_tail))) {
    ExitProcess(pm_run_batch(batch_file + 1, 0, 1));
  }
  if (batch_first && pm_eq(batch_file, "--batch")) {
    if (!pm_next_arg(&batch_line, batch_file, sizeof(batch_file)))
      ExitProcess(PM_E_USAGE);
    ExitProcess(pm_run_batch(batch_file, 0, 1));
  }
  if (batch_first && pm_eq(batch_file, "--batch-continue")) {
    if (!pm_next_arg(&batch_line, batch_file, sizeof(batch_file)))
      ExitProcess(PM_E_USAGE);
    ExitProcess(pm_run_batch(batch_file, 1, 1));
  }

  PmArgs a;
  PmArena args_arena;
  pm_arena_init(&args_arena, 64 * 1024);
  a.arena = &args_arena;
  a.inputs.v = 0; a.inputs.n = a.inputs.cap = 0;
  a.input_types.v = 0; a.input_types.n = a.input_types.cap = 0;
  a.input_force = PM_X_AUTO;
  a.input = 0;
  a.output = 0;
  a.help = a.pre = a.tokens = a.compile_only = a.emit_asm = 0;
  a.emit_asm_bytes = a.run = 0;
  a.why = a.stats = a.bad = 0;
  a.bad_opt = "";
  a.map_path = 0;
  a.anchor = 0;
  a.inc_dirs.v = a.defs.v = a.undefs.v = a.libs.v = a.lib_dirs.v = a.forced_includes.v = 0;
  a.inc_dirs.n = a.inc_dirs.cap = a.defs.n = a.defs.cap = 0;
  a.undefs.n = a.undefs.cap = a.libs.n = a.libs.cap = 0;
  a.lib_dirs.n = a.lib_dirs.cap = a.forced_includes.n = a.forced_includes.cap = 0;
  a.pack_dir = 0;
  a.search_dirs = 0;
  a.resource_only = a.archive = a.dependency = a.warnings_as_error = 0;
  a.dep_file = 0;
  a.subsystem = 0;
  a.entry_name = 0;
  a.opt_level = 0;
  a.stdin_bytes.data = 0;
  a.stdin_bytes.len = a.stdin_bytes.cap = 0;
  a.stdin_loaded = a.stdin_failed = 0;
  pm_parse_args(&a);
  // `-anchor`: print where this image's entry point actually is, so a sampling
  // profiler can turn an instruction pointer into a map offset without knowing
  // the load address ASLR chose.
  if (a.anchor) {
    handle o = GetStdHandle(PM_STD_OUT);
    pm_write_u64(o, (u64)&_start);
    pm_ws(o, "\r\n");
    ExitProcess(0);
  }
  ExitProcess(pm_run(&a));
}
