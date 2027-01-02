// cprime - the preprocessor.
//
// The preprocessor is the first consumer of the token stream and the first
// producer of one: it reads files, runs directives, expands macros, and hands
// the loop a flat token array.  It allocates nothing outside the arena and it
// never recurses without a bound, because a runaway include or a macro that
// expands to itself must be a diagnostic, not a hang (architecture.md, 7).
//
// The expansion algorithm is the standard one: a token carries a hide set, the
// set of macros whose replacement is currently being rescanned, and a macro is
// expanded only when it is not already in that set (blue paint).  Substitution
// handles `#`, `##`, `__VA_ARGS__` and the GNU comma elision that real headers
// rely on.

enum {
  CPRIME_PP_MAX_FILES  = 65535,
  CPRIME_PP_MAX_DEPTH  = 64,      // nested includes
  CPRIME_PP_MAX_COND   = 128,     // nested #if groups
  CPRIME_PP_MAX_ARGS   = 64,
  CPRIME_PP_BUCKETS    = 1024,
  CPRIME_PP_STEP_LIMIT = 4000000  // expansion steps; runaway becomes a diagnostic
};

// A hide set is a persistent list: adding a member never mutates the set an
// existing token points at, which is exactly the property blue paint needs.
struct CprimeHide {
  u32     macro;
  CprimeHide* next;
};

// A token node in a working list.  The preprocessor moves nodes between lists
// and splices expansion results in place, so the list is intrusive.
struct PpTok {
  CprimeTok   t;
  PpTok*  next;
  CprimeHide* hide;
  u8      from_macro;   // produced by an expansion (stringize/paste/copy)
};

enum {
  CPRIME_PP_BI_NONE = 0, CPRIME_PP_BI_LINE, CPRIME_PP_BI_FILE, CPRIME_PP_BI_COUNTER,
  CPRIME_PP_BI_DATE, CPRIME_PP_BI_TIME, CPRIME_PP_BI_INCLUDE_LEVEL, CPRIME_PP_BI_TIMESTAMP,
  CPRIME_PP_BI_HAS_ATTRIBUTE, CPRIME_PP_BI_HAS_BUILTIN,
  CPRIME_PP_BI_HAS_FEATURE, CPRIME_PP_BI_HAS_EXTENSION
};

struct CprimeMacro {
  const char* name;
  u32         len;
  u32         id;
  u8          func;
  u8          variadic;
  u8          builtin;
  u32         nparams;
  const CprimeTok* params;
  const CprimeTok* body;
  u32         body_len;
  CprimeMacro*    next;
};

struct PpLinkLib {
  cstr       name;
  PpLinkLib* next;
};

struct PpFile {
  const char* name;    // the spelling used by __FILE__ and diagnostics
  const char* key;     // the resolved path, the identity `#pragma once` uses
  char*       text;
  u64         len;
  u32         id;
  u8          once;
  u8          in_use;
  i64         bias;    // #line's effect on the reported line number
  u32         name_file;  // #line's replacement name (a file-table id), or 0
};

struct PpCond {
  u8 parent_active;
  u8 active;
  u8 taken;
  u8 saw_else;
};

struct PpError {
  int  set;
  cstr code;
  cstr msg;
  cstr file;
  u32  line;
  u32  col;
};

struct PpOut {
  CprimeTok* v;
  u64    n;
  u64    cap;
};

struct Pp {
  CprimeArena* arena;
  CprimeMacro* buckets[CPRIME_PP_BUCKETS];
  // Which first bytes any macro name has.  Most identifiers (and all of a unit
  // that defines no macro at all) can be told "not a macro" by one test here
  // instead of hashing the whole name and walking a bucket; the bit is only
  // ever set, so a stale bit after `#undef` costs a bucket walk, never a
  // missed macro.
  u64      macro_first[4];

  PpFile*  files;
  u32      file_cap;
  u32      nfiles;
  u32      cur_file;               // the file the cursor is inside

  cstr*    inc_dirs;
  u32      ninc_dirs;
  u32      inc_cap;

  PpCond   cond[CPRIME_PP_MAX_COND];
  u32      ncond;

  PpOut    out;
  u64      steps;
  u64      counter;                // __COUNTER__
  u64      include_depth;
  u64      macro_serial;           // unique macro ids
  PpLinkLib* link_libs;            // #pragma comment(lib, ...)

  PpError  err;
  int      wants_tokens_only;      // reserved: the caller decides what to print
  int      builtins_prelude;       // compile mode: publish hosted typedefs
  int      asm_mode;               // `.S`: '$' is an immediate delimiter, not an identifier byte
  u8       system_mode;            // GCC line marker marks following tokens as system-header
  // A translation unit handed over as a *buffer* rather than a file, which is
  // what the runtime-code-generation library compiles (`cprime_compile_string`).
  // `pp_file` uses the buffer where it would have read `given_name` from disk,
  // so a string compile and a file compile run the same preprocessor.
  const u8* given;
  u64       given_len;
  cstr      given_name;
};

// --- hide sets -------------------------------------------------------------

static int cprime_hide_has(CprimeHide* h, u32 macro) {
  for (; h; h = h->next) if (h->macro == macro) return 1;
  return 0;
}

static CprimeHide* cprime_hide_add(Pp* pp, CprimeHide* h, u32 macro) {
  if (cprime_hide_has(h, macro)) return h;
  CprimeHide* n = (CprimeHide*)cprime_alloc(pp->arena, sizeof(CprimeHide), 8);
  if (!n) return h;
  n->macro = macro;
  n->next = h;
  return n;
}

static CprimeHide* cprime_hide_union(Pp* pp, CprimeHide* a, CprimeHide* b) {
  for (; b; b = b->next) a = cprime_hide_add(pp, a, b->macro);
  return a;
}

// --- token nodes -----------------------------------------------------------

static PpTok* pp_new(Pp* pp, const CprimeTok* src) {
  PpTok* n = (PpTok*)cprime_alloc(pp->arena, sizeof(PpTok), 8);
  n->t = *src;
  n->next = 0;
  n->hide = 0;
  n->from_macro = 0;
  return n;
}

static PpTok* pp_copy(Pp* pp, const PpTok* src) {
  PpTok* n = pp_new(pp, &src->t);
  n->hide = src->hide;
  n->from_macro = src->from_macro;
  return n;
}

static PpTok* pp_copy_list(Pp* pp, PpTok* src) {
  PpTok* head = 0;
  PpTok** tail = &head;
  for (PpTok* p = src; p; p = p->next) {
    PpTok* n = pp_copy(pp, p);
    *tail = n;
    tail = &n->next;
  }
  return head;
}

static PpTok* pp_append_node(PpTok** tail, PpTok* n) {
  *tail = n;
  return n;
}

static u64 pp_list_len(PpTok* l) {
  u64 n = 0;
  for (; l; l = l->next) n++;
  return n;
}

// --- the token sink --------------------------------------------------------

static void pp_grow_out(Pp* pp) {
  PpOut* o = &pp->out;
  u64 cap = o->cap ? o->cap * 2 : 4096;
  CprimeTok* v = (CprimeTok*)cprime_alloc(pp->arena, cap * sizeof(CprimeTok), 8);
  if (!v) { pp->err.set = 1; pp->err.code = "CPRIME0011"; pp->err.msg = "out of memory"; return; }
  for (u64 i = 0; i < o->n; i++) v[i] = o->v[i];
  o->v = v;
  o->cap = cap;
}

static void pp_push_tok(Pp* pp, const CprimeTok* t) {
  PpOut* o = &pp->out;
  if (o->n >= o->cap) {
    pp_grow_out(pp);
    if (o->n >= o->cap) return;
  }
  o->v[o->n++] = *t;
}

// A token is reported against the file and line the user wrote.  #line shifts
// both, and the shift is applied once, here, so every later stage sees the
// logical location rather than the physical one.
static void pp_push_from_file(Pp* pp, const CprimeTok* t, u32 file) {
  // The sink's growth test and the store are one function here, not two: this
  // ran once per surviving token, and it used to call `pp_push_tok` for the
  // copy after making the same test itself.
  PpOut* o = &pp->out;
  if (o->n >= o->cap) {
    pp_grow_out(pp);
    if (o->n >= o->cap) return;
  }
  CprimeTok* c = &o->v[o->n++];
  *c = *t;
  if (pp->system_mode) c->flags |= CPRIME_TOK_SYSTEM;
  c->file = (u16)file;
  if (file < CPRIME_PP_MAX_FILES) {
    PpFile* f = &pp->files[file];
    if (f->bias) c->line = (u32)((i64)c->line + f->bias);
    if (f->name_file) c->file = (u16)f->name_file;
  }
}

static void pp_error(Pp* pp, cstr code, cstr msg, u32 line, u32 col) {
  if (pp->err.set) return;
  pp->err.set = 1;
  pp->err.code = code;
  pp->err.msg = msg;
  pp->err.file = pp->cur_file < pp->nfiles ? pp->files[pp->cur_file].name : "";
  pp->err.line = line;
  pp->err.col = col;
}

// --- the macro table -------------------------------------------------------

static u32 pp_hash_name(const char* s, u32 n) {
  u32 h = 2166136261u;
  for (u32 i = 0; i < n; i++) { h ^= (u8)s[i]; h *= 16777619u; }
  return h;
}

static CprimeMacro* pp_lookup(Pp* pp, const char* s, u32 n) {
  if (!n) return 0;
  u8 fb = (u8)s[0];
  if (!(pp->macro_first[fb >> 6] & (1ull << (fb & 63)))) return 0;
  u32 b = pp_hash_name(s, n) & (CPRIME_PP_BUCKETS - 1);
  for (CprimeMacro* m = pp->buckets[b]; m; m = m->next) {
    if (m->len == n && cprime_eq_n(m->name, s, n)) return m;
  }
  return 0;
}

static void pp_install(Pp* pp, CprimeMacro* m) {
  u32 b = pp_hash_name(m->name, m->len) & (CPRIME_PP_BUCKETS - 1);
  m->next = pp->buckets[b];
  pp->buckets[b] = m;
  if (m->len) {
    u8 fb = (u8)m->name[0];
    pp->macro_first[fb >> 6] |= 1ull << (fb & 63);
  }
}

static void pp_undef(Pp* pp, const char* s, u32 n) {
  u32 b = pp_hash_name(s, n) & (CPRIME_PP_BUCKETS - 1);
  CprimeMacro** link = &pp->buckets[b];
  while (*link) {
    if ((*link)->len == n && cprime_eq_n((*link)->name, s, n)) {
      *link = (*link)->next;
      return;
    }
    link = &(*link)->next;
  }
}

// A macro whose body is a single token: the shape almost every predefined
// macro has, and the one the driver uses for -D.
static CprimeMacro* pp_macro_new(Pp* pp, const char* name, u32 len, int func) {
  CprimeMacro* m = (CprimeMacro*)cprime_alloc0(pp->arena, sizeof(CprimeMacro), 8);
  m->name = name;
  m->len = len;
  m->func = (u8)(func ? 1 : 0);
  m->id = (u32)(++pp->macro_serial);
  return m;
}

static void pp_define_type(Pp* pp, cstr name, cstr expansion);

static void pp_define_number(Pp* pp, cstr name, u64 value) {
  CprimeMacro* m = pp_macro_new(pp, name, (u32)cprime_len(name), 0);
  char* txt = (char*)cprime_alloc(pp->arena, 32, 1);
  u64 i = 32;
  if (!value) txt[--i] = '0';
  while (value) { txt[--i] = (char)('0' + (u32)(value % 10)); value /= 10; }
  CprimeTok t;
  t.text = txt + i;
  t.len = (u32)(32 - i);
  t.kind = CPRIME_TK_NUMBER;
  t.id = 0;
  t.flags = 0;
  t.line = 0;
  t.col = 0;
  t.file = 0;
  m->body = (const CprimeTok*)cprime_alloc(pp->arena, sizeof(CprimeTok), 8);
  ((CprimeTok*)m->body)[0] = t;
  m->body_len = 1;
  pp_undef(pp, name, (u32)cprime_len(name));
  pp_install(pp, m);
}

static void pp_define_string(Pp* pp, cstr name, cstr value) {
  // __DATE__ / __TIME__ / __FILE__-style string bodies are rebuilt per use, so
  // the string form exists only for the fixed ones; this helper builds a macro
  // whose body is one string literal token.
  u64 n = cprime_len(value);
  char* txt = (char*)cprime_alloc(pp->arena, n + 3, 1);
  txt[0] = '"';
  for (u64 i = 0; i < n; i++) txt[i + 1] = value[i];
  txt[n + 1] = '"';
  CprimeTok t;
  t.text = txt;
  t.len = (u32)(n + 2);
  t.kind = CPRIME_TK_STRING;
  t.id = 0;
  t.flags = 0;
  t.line = 0;
  t.col = 0;
  t.file = 0;
  CprimeMacro* m = pp_macro_new(pp, name, (u32)cprime_len(name), 0);
  m->body = (const CprimeTok*)cprime_alloc(pp->arena, sizeof(CprimeTok), 8);
  ((CprimeTok*)m->body)[0] = t;
  m->body_len = 1;
  pp_undef(pp, name, (u32)cprime_len(name));
  pp_install(pp, m);
}

static void pp_define_builtin(Pp* pp, cstr name, u32 kind) {
  CprimeMacro* m = pp_macro_new(pp, name, (u32)cprime_len(name), 0);
  m->builtin = (u8)kind;
  pp_undef(pp, name, (u32)cprime_len(name));
  pp_install(pp, m);
}

// A function-like compiler query such as `__has_attribute(packed)`.  The
// parameter exists so argument collection and rescanning follow the same path
// as every other function-like macro; `pp_try_expand` replaces the invocation
// with its answer.
static void pp_define_builtin_func(Pp* pp, cstr name, u32 kind) {
  CprimeMacro* m = pp_macro_new(pp, name, (u32)cprime_len(name), 1);
  CprimeTok* params = (CprimeTok*)cprime_alloc0(pp->arena, sizeof(CprimeTok), 8);
  params[0].text = "x";
  params[0].len = 1;
  params[0].kind = CPRIME_TK_IDENT;
  m->params = params;
  m->nparams = 1;
  m->builtin = (u8)kind;
  pp_undef(pp, name, (u32)cprime_len(name));
  pp_install(pp, m);
}

static int pp_is_ident(const PpTok* t, cstr s) {
  if (t->t.kind != CPRIME_TK_IDENT) return 0;
  return cprime_eq_n(t->t.text, s, t->t.len) && s[t->t.len] == 0;
}

static int pp_query_name_eq(const CprimeTok* t, cstr s, int strip_underscores) {
  if (!t || !s || (t->kind != CPRIME_TK_IDENT && t->kind != CPRIME_TK_KEYWORD))
    return 0;
  u32 lo = 0, hi = t->len;
  if (strip_underscores) {
    while (lo + 1 < hi && t->text[lo] == '_') lo++;
    while (hi > lo + 1 && t->text[hi - 1] == '_') hi--;
  }
  return hi - lo == cprime_len(s) && cprime_eq_n(t->text + lo, s, hi - lo);
}

static void pp_query_names(PpTok* arg, const CprimeTok** first,
                           const CprimeTok** last) {
  *first = 0;
  *last = 0;
  for (; arg; arg = arg->next) {
    const CprimeTok* t = &arg->t;
    if (t->kind != CPRIME_TK_IDENT && t->kind != CPRIME_TK_KEYWORD) continue;
    if (!*first) *first = t;
    *last = t;
  }
}

static int pp_has_attribute_query(PpTok* arg) {
  const CprimeTok* first = 0, *last = 0;
  pp_query_names(arg, &first, &last);
  if (!last) return 0;
  if (first != last
      && !pp_query_name_eq(first, "gnu", 1)
      && !pp_query_name_eq(first, "clang", 1))
    return 0;
  static const cstr supported[] = {
    "aligned", "alloc_size", "always_inline", "deprecated", "format",
    "malloc", "musttail", "noinline", "noreturn", "nothrow", "packed",
    "unused", "used", "warn_unused_result"
  };
  for (u32 i = 0; i < sizeof(supported) / sizeof(supported[0]); i++)
    if (pp_query_name_eq(last, supported[i], 1)) return 1;
  return 0;
}

static int pp_has_builtin_query(Pp* pp, PpTok* arg) {
  const CprimeTok* first = 0, *last = 0;
  pp_query_names(arg, &first, &last);
  if (!last || first != last) return 0;
  int cpp = pp_lookup(pp, "__cplusplus", 11) != 0;
  static const cstr common[] = {
    "__builtin_va_start", "__builtin_va_arg", "__builtin_va_end",
    "__builtin_expect", "__builtin_abs", "abs", "__builtin_object_size",
    "__sync_synchronize", "__builtin_trap", "__builtin_alloca",
    "__builtin_unreachable"
  };
  for (u32 i = 0; i < sizeof(common) / sizeof(common[0]); i++)
    if (pp_query_name_eq(last, common[i], 0)) return 1;
  if (pp_query_name_eq(last, "__builtin_types_compatible_p", 0)) return !cpp;
  if (!cpp) return 0;
  static const cstr cxx[] = {
    "__is_pod", "__is_same", "__is_same_as", "__has_trivial_assign",
    "__has_nothrow_assign", "__has_trivial_destructor", "__remove_cvref",
    "__underlying_type", "__builtin_addressof", "__builtin_launder",
    "__builtin_is_constant_evaluated"
  };
  for (u32 i = 0; i < sizeof(cxx) / sizeof(cxx[0]); i++)
    if (pp_query_name_eq(last, cxx[i], 0)) return 1;
  return 0;
}

static int pp_has_feature_query(Pp* pp, PpTok* arg, int extension) {
  const CprimeTok* first = 0, *last = 0;
  pp_query_names(arg, &first, &last);
  if (!last) return 0;
  int cpp = pp_lookup(pp, "__cplusplus", 11) != 0;
  if (pp_query_name_eq(last, "tls", 1)
      || pp_query_name_eq(last, "enumerator_attributes", 1)
      || pp_query_name_eq(last, "attribute_deprecated_with_message", 1))
    return 1;
  if (extension && (pp_query_name_eq(last, "attribute_unavailable_with_message", 1)
                    || pp_query_name_eq(last, "gnu_asm_goto_with_outputs", 1)))
    return 1;
  if (!cpp) return 0;
  if (pp_query_name_eq(last, "cxx_exceptions", 1))
    return pp_lookup(pp, "__cpp_exceptions", 16) != 0;
  if (pp_query_name_eq(last, "cxx_rtti", 1))
    return pp_lookup(pp, "__cpp_rtti", 10) != 0;
  if (pp_query_name_eq(last, "cxx_lambdas", 1)
      || pp_query_name_eq(last, "cxx_binary_literals", 1)
      || pp_query_name_eq(last, "cxx_variadic_templates", 1)
      || pp_query_name_eq(last, "cxx_generic_lambdas", 1)
      || pp_query_name_eq(last, "cxx_alias_templates", 1))
    return 1;
  return 0;
}

// --- the expansion core ----------------------------------------------------

static PpTok* pp_expand(Pp* pp, PpTok* list);

// Which parameter is this token, or -1.  `__VA_ARGS__` and a named variadic
// parameter are the same slot.
static int pp_param_index(CprimeMacro* m, const CprimeTok* t) {
  if (!m->func || t->kind != CPRIME_TK_IDENT) return -1;
  for (u32 k = 0; k < m->nparams; k++) {
    if (m->params[k].len == t->len
        && cprime_eq_n(m->params[k].text, t->text, t->len)) {
      return (int)k;
    }
  }
  if (m->variadic && m->nparams && t->len == 11
      && cprime_eq_n(t->text, "__VA_ARGS__", 11)) {
    return (int)(m->nparams - 1);
  }
  return -1;
}

// The list a parameter contributes: an argument is expanded before
// substitution unless a `#` or `##` protects it.
static PpTok* pp_arg_expanded(Pp* pp, PpTok* arg) {
  return pp_expand(pp, pp_copy_list(pp, arg));
}

// Does a boundary between two tokens need a space to keep them apart?  Either
// the source had one, or the two spellings would otherwise lex as one token.
static int pp_need_space(const CprimeTok* a, const CprimeTok* b) {
  if (!a || !b) return 0;
  if (b->flags & CPRIME_TOK_SPACE) return 1;
  if (a->file == b->file && a->text && b->text
      && b->text == a->text + a->len) {
    return 0;   // written adjacent in the same source
  }
  char x = a->len ? a->text[a->len - 1] : 0;
  char y = b->len ? b->text[0] : 0;
  int xw = cprime_lex_ident_body(x) || (x >= '0' && x <= '9') || x == '.';
  int yw = cprime_lex_ident_body(y) || (y >= '0' && y <= '9') || y == '.';
  if (xw && yw && x != '.') return 1;
  if (x == '.' && cprime_lex_ident_body(y)) return 1;
  if (cprime_lex_ident_body(x) && y == '.') return 1;
  if (a->kind == CPRIME_TK_STRING || a->kind == CPRIME_TK_CHAR) {
    // A literal and a following identifier would become a UDL; two literals
    // would become concatenation.  A punctuator after a literal is fine.
    if (b->kind == CPRIME_TK_STRING || b->kind == CPRIME_TK_CHAR) return 1;
    return cprime_lex_ident_body(y) ? 1 : 0;
  }
  if (b->kind == CPRIME_TK_STRING || b->kind == CPRIME_TK_CHAR) {
    return cprime_lex_ident_body(x) ? 1 : 0;   // an identifier would become a prefix
  }
  if (a->kind == CPRIME_TK_PUNCT && b->kind == CPRIME_TK_PUNCT) {
    // Two punctuators that would munch into one longer punctuator need a gap.
    char buf[8];
    u32 n = 0;
    for (u32 i = 0; i < a->len && n < 7; i++) buf[n++] = a->text[i];
    u32 an = n;
    for (u32 i = 0; i < b->len && n < 7; i++) buf[n++] = b->text[i];
    for (u32 r = 0; k_punct[r].spelling; r++) {
      u64 len = cprime_len(k_punct[r].spelling);
      if (len <= n && cprime_eq_n(buf, k_punct[r].spelling, len)) {
        return len > an;
      }
    }
  }
  return 0;
}

// Stringize: the raw tokens, each spelling, with a single space where the
// original had whitespace and the escaping the standard requires.
static CprimeTok pp_stringize(Pp* pp, PpTok* arg) {
  u64 cap = 16;
  for (PpTok* p = arg; p; p = p->next) cap += (u64)p->t.len * 2 + 2;
  char* s = (char*)cprime_alloc(pp->arena, cap + 4, 1);
  u64 n = 0;
  s[n++] = '"';
  PpTok* prev = 0;
  for (PpTok* p = arg; p; p = p->next) {
    if (prev && pp_need_space(&prev->t, &p->t) && n + 1 < cap) s[n++] = ' ';
    for (u32 i = 0; i < p->t.len; i++) {
      char c = p->t.text[i];
      u64 part_ucn = (p->t.kind == CPRIME_TK_IDENT
                      || p->t.kind == CPRIME_TK_NUMBER)
                     ? cprime_lex_ucn_len(p->t.text, p->t.len, i) : 0;
      if (c == '"' || (c == '\\' && !part_ucn)) {
        if (n + 2 < cap) s[n++] = '\\';
      }
      if (n + 1 < cap) s[n++] = c;
      if (part_ucn > 1) {
        for (u64 k = 1; k < part_ucn && n + 1 < cap; k++)
          s[n++] = p->t.text[i + (u32)k];
        i += (u32)part_ucn - 1;
      }
    }
    prev = p;
  }
  if (n + 1 < cap) s[n++] = '"';
  s[n] = 0;
  CprimeTok t;
  t.text = s;
  t.len = (u32)n;
  t.kind = CPRIME_TK_STRING;
  t.id = 0;
  t.flags = 0;
  t.line = arg ? arg->t.line : 0;
  t.col = arg ? arg->t.col : 0;
  t.file = arg ? arg->t.file : 0;
  return t;
}

// Paste: concatenate two spellings and re-lex.  One token is the normal
// result; a spelling that lexes as more than one token keeps the first and
// records the rest as separate tokens (what real headers produce with `##` on
// operators is almost always exactly one token).
static int pp_paste(Pp* pp, const CprimeTok* a, const CprimeTok* b, CprimeTok out[4]) {
  u64 n = (u64)a->len + b->len;
  char* s = (char*)cprime_alloc(pp->arena, n + 2, 1);
  for (u32 i = 0; i < a->len; i++) s[i] = a->text[i];
  for (u32 i = 0; i < b->len; i++) s[a->len + i] = b->text[i];
  s[n] = 0;

  CprimeTok tmp[16];
  CprimeLexError e;
  // The pasted text lives in the main arena, and so does the lexer's scratch:
  // a spelling the lexer rebuilds (a token a splice crossed) is handed back in
  // `tmp` and outlives this call, which is why the file path and the -D path
  // both lex in the run's arena.  A local arena here looked like it was
  // released when the call returned, but nothing in cprime_arena.h frees: every
  // chunk is a VirtualAlloc and the whole chain is dropped only by exit.  One
  // paste therefore cost a fresh 1 MiB chunk, and a unit with two hundred
  // thousand pastes (test_identifier_table_growth.c) committed gigabytes and
  // left the machine with no commit for anything else.
  CprimeLexSink sk; cprime_lex_flat(&sk, tmp, 16, sizeof(CprimeTok));
  u64 got = cprime_lex(s, n, &sk, pp->arena, &e, 0);
  u64 count = got ? got - 1 : 0;
  if (count == 0) { out[0] = *a; return 1; }
  if (count > 4) count = 4;
  for (u64 i = 0; i < count; i++) {
    out[i] = tmp[i];
    out[i].file = a->file;
    out[i].line = a->line;
    out[i].col = a->col;
  }
  return (int)count;
}

// Append a node to a list under construction.
static void pp_emit(PpTok** tail, PpTok* n) {
  *tail = n;
}

// Remove and return the last node of a list built under construction.  The
// caller hands in the address of its head and of its tail, because removing the
// only node moves both.  Used by pasting and by the comma elision it enables.
static PpTok* pp_pop_last(PpTok** head, PpTok*** tail_slot) {
  if (!*head) return 0;
  if (!(*head)->next) {
    PpTok* last = *head;
    *head = 0;
    *tail_slot = head;
    return last;
  }
  PpTok* p = *head;
  while (p->next->next) p = p->next;
  PpTok* last = p->next;
  p->next = 0;
  *tail_slot = &p->next;
  return last;
}

// The body of one macro with its parameters substituted.  `args` is an array of
// raw argument lists; `nargs` counts them.  Returns a fresh list.
static PpTok* pp_subst(Pp* pp, CprimeMacro* m, PpTok** args, u32 nargs,
                       const CprimeTok* name_tok) {
  PpTok* out = 0;
  PpTok** tail = &out;

  for (u32 i = 0; i < m->body_len; i++) {
    const CprimeTok* b = &m->body[i];

    // `#` parameter -> a string literal of the raw argument.
    if (m->func && b->kind == CPRIME_TK_PUNCT
        && (b->id == CPRIME_PP_HASH || b->id == CPRIME_PP_HASH_DG)
        && i + 1 < m->body_len) {
      int p = pp_param_index(m, &m->body[i + 1]);
      if (p >= 0) {
        PpTok* raw = ((u32)p < nargs) ? args[p] : 0;
        CprimeTok st = pp_stringize(pp, raw);
        PpTok* n = pp_new(pp, &st);
        n->from_macro = 1;
        pp_emit(tail, n);
        tail = &n->next;
        i++;
        continue;
      }
    }

    // `##`: paste the previous result token with the next body element.
    if (m->func && b->kind == CPRIME_TK_PUNCT
        && (b->id == CPRIME_PP_HASHHASH || b->id == CPRIME_PP_HASHHASH_DG)) {
      if (i + 1 >= m->body_len) continue;
      const CprimeTok* nx = &m->body[i + 1];
      int p = pp_param_index(m, nx);
      PpTok* rhs = 0;
      if (p >= 0) {
        if ((u32)p < nargs) rhs = pp_copy_list(pp, args[p]);
      } else {
        rhs = pp_new(pp, nx);
      }
      i++;   // consume the right operand

      if (!rhs) {
        // GNU comma elision: `, ## __VA_ARGS__` with an empty tail drops the
        // comma.  Real headers depend on this.
        PpTok* last = 0;
        if (out) { last = out; while (last->next) last = last->next; }
        if (last && last->t.kind == CPRIME_TK_PUNCT && last->t.id == CPRIME_PP_COMMA) {
          pp_pop_last(&out, &tail);
        }
        continue;
      }

      if (!out) {
        // Nothing to paste onto: the result is the right side alone.
        for (PpTok* q = rhs; q; q = q->next) {
          pp_emit(tail, q);
          tail = &q->next;
        }
        continue;
      }

      PpTok* lhs = pp_pop_last(&out, &tail);
      PpTok* rest = rhs->next;

      // GNU/standard comma elision: `, ## __VA_ARGS__` with a non-empty
      // argument keeps the comma and pastes nothing.  A `##` whose left
      // operand is a comma is always this idiom.
      if (lhs->t.kind == CPRIME_TK_PUNCT && lhs->t.id == CPRIME_PP_COMMA) {
        lhs->next = 0;
        pp_emit(tail, lhs);
        tail = &lhs->next;
        for (PpTok* q = rhs; q; q = q->next) {
          pp_emit(tail, q);
          tail = &q->next;
        }
        continue;
      }

      CprimeTok pasted[4];
      int np = pp_paste(pp, &lhs->t, &rhs->t, pasted);
      for (int k = 0; k < np; k++) {
        PpTok* n = pp_new(pp, &pasted[k]);
        n->hide = cprime_hide_union(pp, lhs->hide, rhs->hide);
        n->from_macro = 1;
        pp_emit(tail, n);
        tail = &n->next;
      }
      for (PpTok* q = rest; q; q = q->next) {
        pp_emit(tail, q);
        tail = &q->next;
      }
      continue;
    }

    // A parameter: expanded when it stands alone, raw when `##` looks at it.
    int p = pp_param_index(m, b);
    if (p >= 0) {
      int next_is_paste = (i + 1 < m->body_len)
        && m->body[i + 1].kind == CPRIME_TK_PUNCT
        && (m->body[i + 1].id == CPRIME_PP_HASHHASH
            || m->body[i + 1].id == CPRIME_PP_HASHHASH_DG);
      PpTok* use = 0;
      if ((u32)p < nargs) {
        use = next_is_paste ? pp_copy_list(pp, args[p])
                            : pp_arg_expanded(pp, args[p]);
      }
      int first = 1;
      for (PpTok* q = use; q; q = q->next) {
        PpTok* n = pp_copy(pp, q);
        n->from_macro = 1;
        // The space in front of a parameter belongs to the body, not to the
        // argument, so the argument's own leading space does not survive.
        if (first) n->t.flags = n->t.flags & ~(u32)CPRIME_TOK_SPACE;
        pp_emit(tail, n);
        tail = &n->next;
        first = 0;
      }
      continue;
    }

    PpTok* n = pp_new(pp, b);
    n->from_macro = 1;
    pp_emit(tail, n);
    tail = &n->next;
  }
  (void)name_tok;
  return out;
}

// Collect the arguments for a function-like macro call whose `(` is `open`.
// Sets *after to the node after the matching `)`.  Returns 0 on a missing `)`.
static int pp_collect_args(Pp* pp, CprimeMacro* m, PpTok* open, PpTok*** out_args,
                           u32* out_nargs, PpTok** after) {
  u64 slots = (u64)m->nparams + 1;
  PpTok** args = (PpTok**)cprime_alloc0(pp->arena, slots * sizeof(PpTok*), 8);
  u32 index = 0;
  PpTok* cur = 0;
  PpTok** cur_tail = &cur;

  PpTok* p = open->next;
  int depth = 1;
  for (;;) {
    if (!p) return 0;
    if (p->t.kind == CPRIME_TK_PUNCT && p->t.id == CPRIME_PP_LPAREN) depth++;
    if (p->t.kind == CPRIME_TK_PUNCT && p->t.id == CPRIME_PP_RPAREN) {
      depth--;
      if (depth == 0) {
        if (m->nparams == 0) { *out_args = args; *out_nargs = 0; *after = p->next; return 1; }
        if (index >= m->nparams) index = m->nparams - 1;
        if (index < m->nparams) args[index] = cur;
        *out_args = args;
        *out_nargs = index + 1;
        *after = p->next;
        return 1;
      }
    }
    int splits = m->nparams > 0
                 && !(m->variadic && index >= m->nparams - 1)
                 && p->t.kind == CPRIME_TK_PUNCT && p->t.id == CPRIME_PP_COMMA
                 && depth == 1;
    if (splits) {
      if (index < m->nparams) args[index] = cur;
      index++;
      cur = 0;
      cur_tail = &cur;
      p = p->next;
      continue;
    }
    PpTok* node = pp_copy(pp, p);
    *cur_tail = node;
    cur_tail = &node->next;
    p = p->next;
  }
}

// The one expansion step: replace a macro name at *link with its replacement.
// Returns 1 when something was spliced (the caller rescans from *link).
static int pp_try_expand(Pp* pp, PpTok** link) {
  PpTok* t = *link;
  if (t->t.kind != CPRIME_TK_IDENT) return 0;

  CprimeMacro* m = pp_lookup(pp, t->t.text, t->t.len);
  if (!m) return 0;
  if (cprime_hide_has(t->hide, m->id)) return 0;

  if (m->builtin) {
    if (m->func) {
      PpTok* open = t->next;
      if (!open || open->t.kind != CPRIME_TK_PUNCT
          || open->t.id != CPRIME_PP_LPAREN) return 0;
      PpTok** args = 0;
      u32 nargs = 0;
      PpTok* after = 0;
      if (!pp_collect_args(pp, m, open, &args, &nargs, &after)) {
        pp_error(pp, "CPRIME0012", "missing ')' in macro arguments",
                 t->t.line, t->t.col);
        return 0;
      }
      u64 value = 0;
      PpTok* arg = nargs ? pp_arg_expanded(pp, args[0]) : 0;
      if (m->builtin == CPRIME_PP_BI_HAS_ATTRIBUTE)
        value = pp_has_attribute_query(arg) ? 1 : 0;
      else if (m->builtin == CPRIME_PP_BI_HAS_BUILTIN)
        value = pp_has_builtin_query(pp, arg) ? 1 : 0;
      else if (m->builtin == CPRIME_PP_BI_HAS_FEATURE)
        value = pp_has_feature_query(pp, arg, 0) ? 1 : 0;
      else if (m->builtin == CPRIME_PP_BI_HAS_EXTENSION)
        value = pp_has_feature_query(pp, arg, 1) ? 1 : 0;
      CprimeTok gen;
      gen.id = 0;
      gen.flags = 0;
      gen.col = t->t.col;
      gen.line = t->t.line;
      gen.file = t->t.file;
      gen.kind = CPRIME_TK_NUMBER;
      gen.text = value ? "1" : "0";
      gen.len = 1;
      PpTok* n = pp_new(pp, &gen);
      n->hide = cprime_hide_add(pp, t->hide, m->id);
      n->next = after;
      *link = n;
      return 1;
    }
    CprimeTok gen;
    gen.id = 0;
    gen.flags = 0;
    gen.col = t->t.col;
    gen.line = t->t.line;
    gen.file = t->t.file;
    switch (m->builtin) {
      case CPRIME_PP_BI_LINE: gen.kind = CPRIME_TK_NUMBER; {
        char* s = (char*)cprime_alloc(pp->arena, 16, 1);
        u64 v = t->t.line;
        u32 fid = t->t.file;
        if (fid < pp->nfiles && pp->files[fid].bias) {
          i64 logical = (i64)v + pp->files[fid].bias;
          v = logical > 0 ? (u64)logical : 0;
        }
        u64 i = 16;
        if (!v) s[--i] = '0';
        while (v) { s[--i] = (char)('0' + (u32)(v % 10)); v /= 10; }
        gen.text = s + i; gen.len = (u32)(16 - i);
        break; }
      case CPRIME_PP_BI_COUNTER: gen.kind = CPRIME_TK_NUMBER; {
        char* s = (char*)cprime_alloc(pp->arena, 24, 1);
        u64 v = pp->counter++;
        u64 i = 24;
        if (!v) s[--i] = '0';
        while (v) { s[--i] = (char)('0' + (u32)(v % 10)); v /= 10; }
        gen.text = s + i; gen.len = (u32)(24 - i);
        break; }
      case CPRIME_PP_BI_INCLUDE_LEVEL: gen.kind = CPRIME_TK_NUMBER; {
        char* s = (char*)cprime_alloc(pp->arena, 24, 1);
        u64 v = pp->include_depth;
        u64 i = 24;
        if (!v) s[--i] = '0';
        while (v) { s[--i] = (char)('0' + (u32)(v % 10)); v /= 10; }
        gen.text = s + i; gen.len = (u32)(24 - i);
        break; }
      case CPRIME_PP_BI_FILE: {
        // __FILE__ reports the logical name, so a #line override wins.
        u32 fid = t->t.file;
        if (fid < pp->nfiles && pp->files[fid].name_file) {
          fid = pp->files[fid].name_file;
        }
        cstr name = fid < pp->nfiles ? pp->files[fid].name : "";
        u64 n = cprime_len(name);
        char* s = (char*)cprime_alloc(pp->arena, n + 3, 1);
        s[0] = '"';
        for (u64 i = 0; i < n; i++) s[i + 1] = name[i];
        s[n + 1] = '"';
        gen.kind = CPRIME_TK_STRING; gen.text = s; gen.len = (u32)(n + 2);
        break; }
      case CPRIME_PP_BI_DATE:
      case CPRIME_PP_BI_TIME:
      case CPRIME_PP_BI_TIMESTAMP: {
        CprimeSystemTime st;
        GetLocalTime(&st);
        char* s = (char*)cprime_alloc(pp->arena, 32, 1);
        // "MMM DD YYYY" for the date, "HH:MM:SS" for the time.
        const cstr months[12] = {"Jan","Feb","Mar","Apr","May","Jun",
                                 "Jul","Aug","Sep","Oct","Nov","Dec"};
        u32 mo = st.month ? st.month - 1 : 0;
        if (mo > 11) mo = 0;
        u64 n = 0;
        if (m->builtin == CPRIME_PP_BI_TIME || m->builtin == CPRIME_PP_BI_TIMESTAMP) {
          s[n++] = '"';
          s[n++] = (char)('0' + (st.hour / 10)); s[n++] = (char)('0' + (st.hour % 10));
          s[n++] = ':';
          s[n++] = (char)('0' + (st.minute / 10)); s[n++] = (char)('0' + (st.minute % 10));
          s[n++] = ':';
          s[n++] = (char)('0' + (st.second / 10)); s[n++] = (char)('0' + (st.second % 10));
          s[n++] = '"';
          gen.kind = CPRIME_TK_STRING;
        } else {
          s[n++] = '"';
          for (u32 i = 0; i < 3; i++) s[n++] = months[mo][i];
          s[n++] = ' ';
          s[n++] = (char)(st.day < 10 ? ' ' : ('0' + st.day / 10));
          s[n++] = (char)('0' + st.day % 10);
          s[n++] = ' ';
          u32 y = st.year;
          s[n++] = (char)('0' + (y / 1000) % 10);
          s[n++] = (char)('0' + (y / 100) % 10);
          s[n++] = (char)('0' + (y / 10) % 10);
          s[n++] = (char)('0' + y % 10);
          s[n++] = '"';
          gen.kind = CPRIME_TK_STRING;
        }
        gen.text = s;
        gen.len = (u32)n;
        break; }
      default:
        return 0;
    }
    PpTok* n = pp_new(pp, &gen);
    n->hide = cprime_hide_add(pp, t->hide, m->id);
    n->next = t->next;
    *link = n;
    return 1;
  }

  if (!m->func) {
    // Object-like: substitute the body and rescan in place.
    PpTok* res = pp_subst(pp, m, 0, 0, &t->t);
    CprimeHide* hs = cprime_hide_add(pp, t->hide, m->id);
    for (PpTok* q = res; q; q = q->next) {
      q->hide = cprime_hide_union(pp, q->hide, hs);
      // The replacement carries the location of the use, which is what __LINE__
      // must report and what a diagnostic should point at.
      q->t.line = t->t.line;
      q->t.file = t->t.file;
    }
    // and it starts where the name stood, including whether a space preceded it
    if (res) {
      res->t.flags = (res->t.flags & ~(u32)CPRIME_TOK_SPACE)
                     | (t->t.flags & (u32)CPRIME_TOK_SPACE);
    }
    // Append the rest of the list after the replacement.
    PpTok** end = &res;
    while (*end) end = &(*end)->next;
    *end = t->next;
    *link = res;
    return 1;
  }

  // Function-like: only when a `(` follows immediately in the token stream.
  PpTok* open = t->next;
  if (!open || open->t.kind != CPRIME_TK_PUNCT || open->t.id != CPRIME_PP_LPAREN) {
    return 0;
  }

  PpTok** args = 0;
  u32 nargs = 0;
  PpTok* after = 0;
  if (!pp_collect_args(pp, m, open, &args, &nargs, &after)) {
    pp_error(pp, "CPRIME0012", "missing ')' in macro arguments",
             t->t.line, t->t.col);
    return 0;
  }
  // A macro with one parameter accepts an empty argument list as itself empty.
  if (m->nparams == 1 && nargs == 0) { nargs = 1; args[0] = 0; }
  if (nargs < m->nparams && !(m->variadic && nargs == m->nparams - 1)) {
    // Missing trailing arguments are empty ones.
    for (u32 k = nargs; k < m->nparams; k++) args[k] = 0;
    nargs = m->nparams;
  }

  PpTok* res = pp_subst(pp, m, args, nargs, &t->t);
  CprimeHide* hs = cprime_hide_add(pp, t->hide, m->id);
  for (PpTok* q = res; q; q = q->next) {
    q->hide = cprime_hide_union(pp, q->hide, hs);
    q->t.line = t->t.line;
    q->t.file = t->t.file;
  }
  if (res) {
    res->t.flags = (res->t.flags & ~(u32)CPRIME_TOK_SPACE)
                   | (t->t.flags & (u32)CPRIME_TOK_SPACE);
  }
  PpTok** end = &res;
  while (*end) end = &(*end)->next;
  *end = after;
  *link = res;
  return 1;
}

// Fully expand a list: walk it, and every time a macro name is replaced rescan
// from the replacement's first token.
static PpTok* pp_expand(Pp* pp, PpTok* list) {
  PpTok* head = list;
  PpTok** link = &head;
  while (*link) {
    if (pp->err.set) break;
    if (++pp->steps > CPRIME_PP_STEP_LIMIT) {
      pp_error(pp, "CPRIME0013", "macro expansion did not terminate",
               (*link)->t.line, (*link)->t.col);
      break;
    }
    // Most tokens are not macro names, and the first-byte mask says so with two
    // loads.  `pp_try_expand` and the `pp_lookup` inside it were two calls per
    // token of the whole unit - the read+pp phase is half of a flat compile and
    // the list is walked once here.  The step counter still advances for every
    // token, so the runaway budget means what it meant.
    PpTok* q = *link;
    u8 fb = (u8)q->t.text[0];
    int may = q->t.kind == CPRIME_TK_IDENT && q->t.len &&
              (pp->macro_first[fb >> 6] & (1ull << (fb & 63)));
    if (may && pp_try_expand(pp, link)) continue;
    link = &(*link)->next;
  }
  return head;
}

// --- the integer constant evaluator behind #if -----------------------------
//
// A #if line is expanded first and then read as an integer constant expression
// with the usual precedence.  Anything that is not a number after expansion is
// zero, which is what the standard says an undefined identifier means here.

struct PpEval {
  Pp*    pp;
  PpTok* p;
  int    failed;
};

static int pe_at_end(PpEval* e) { return e->p == 0 || e->p->t.kind == CPRIME_TK_END; }

static int pe_is(PpEval* e, u32 punct) {
  return e->p && e->p->t.kind == CPRIME_TK_PUNCT && e->p->t.id == punct;
}

static void pe_next(PpEval* e) { if (e->p) e->p = e->p->next; }

static void pe_fail(PpEval* e, cstr msg) {
  if (!e->failed) {
    e->failed = 1;
    pp_error(e->pp, "CPRIME0014", msg,
             e->p ? e->p->t.line : 0, e->p ? e->p->t.col : 0);
  }
}

// A pp-number as an integer.  Floats are a diagnostic here: #if has no
// floating arithmetic.
static int pe_number(cstr s, u32 n, u64* out) {
  u32 i = 0;
  u64 v = 0;
  int base = 10;
  if (n >= 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) { base = 16; i = 2; }
  else if (n >= 2 && s[0] == '0' && (s[1] == 'b' || s[1] == 'B')) { base = 2; i = 2; }
  else if (n >= 1 && s[0] == '0') { base = 8; i = 1; }
  u32 digits = 0;
  for (; i < n; i++) {
    char c = s[i];
    if (c == '\'') continue;             // digit separator
    if (c == '.' || c == 'e' || c == 'E' || c == 'p' || c == 'P') return 0;
    int d = -1;
    if (c >= '0' && c <= '9') d = c - '0';
    else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
    else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
    if (d < 0) break;                    // a suffix
    if (d >= base) return 0;
    v = v * (u64)base + (u64)d;
    digits++;
  }
  if (!digits && base != 8) return 0;
  // The suffix must be one of u/U/l/L combinations; anything else is not an
  // integer literal and the caller reports it.
  for (; i < n; i++) {
    char c = s[i];
    if (c == 'u' || c == 'U' || c == 'l' || c == 'L') continue;
    return 0;
  }
  *out = v;
  return 1;
}

// A character literal, with the escapes the standard defines.
static int pe_char(cstr s, u32 n, u64* out) {
  if (n < 2 || s[0] != '\'') return 0;
  u32 i = 1;
  u64 v = 0;
  int count = 0;
  while (i < n && s[i] != '\'') {
    u64 c = 0;
    if (s[i] == '\\' && i + 1 < n) {
      i++;
      char e = s[i++];
      switch (e) {
        case 'n': c = 10; break;
        case 't': c = 9; break;
        case 'r': c = 13; break;
        case '0': c = 0; break;
        case '\\': c = '\\'; break;
        case '\'': c = '\''; break;
        case '"': c = '"'; break;
        case 'a': c = 7; break;
        case 'b': c = 8; break;
        case 'f': c = 12; break;
        case 'v': c = 11; break;
        case 'x': {
          u64 h = 0;
          while (i < n && s[i] != '\'') {
            char d = s[i];
            int dv = -1;
            if (d >= '0' && d <= '9') dv = d - '0';
            else if (d >= 'a' && d <= 'f') dv = d - 'a' + 10;
            else if (d >= 'A' && d <= 'F') dv = d - 'A' + 10;
            if (dv < 0) break;
            h = h * 16 + (u64)dv;
            i++;
          }
          c = h;
          break; }
        default: c = (u64)(u8)e; break;
      }
    } else {
      c = (u64)(u8)s[i++];
    }
    v = (v << 8) | (c & 0xffu);
    count++;
  }
  if (i >= n || s[i] != '\'') return 0;
  if (count == 0) return 0;
  *out = v;
  return 1;
}

static u64 pe_cond(PpEval* e);   // the full grammar, entered for parentheses

static u64 pe_primary(PpEval* e) {
  if (pe_is(e, CPRIME_PP_LPAREN)) {
    pe_next(e);
    u64 v = pe_cond(e);
    if (pe_is(e, CPRIME_PP_RPAREN)) pe_next(e);
    else pe_fail(e, "missing ')' in #if expression");
    return v;
  }
  if (!e->p) { pe_fail(e, "unexpected end of #if expression"); return 0; }
  if (e->p->t.kind == CPRIME_TK_NUMBER) {
    u64 v = 0;
    if (!pe_number(e->p->t.text, e->p->t.len, &v)) {
      pe_fail(e, "floating or malformed number in #if expression");
    }
    pe_next(e);
    return v;
  }
  if (e->p->t.kind == CPRIME_TK_CHAR) {
    u64 v = 0;
    if (!pe_char(e->p->t.text, e->p->t.len, &v)) {
      pe_fail(e, "malformed character literal in #if expression");
    }
    pe_next(e);
    return v;
  }
  if (e->p->t.kind == CPRIME_TK_IDENT || e->p->t.kind == CPRIME_TK_KEYWORD) {
    // An identifier that survived expansion is zero, except the C++ keywords
    // true and false.
    if (e->p->t.kind == CPRIME_TK_KEYWORD && e->p->t.id == CPRIME_KW_TRUE) { pe_next(e); return 1; }
    if (e->p->t.kind == CPRIME_TK_KEYWORD && e->p->t.id == CPRIME_KW_FALSE) { pe_next(e); return 0; }
    pe_next(e);
    return 0;
  }
  pe_fail(e, "unexpected token in #if expression");
  pe_next(e);
  return 0;
}

static u64 pe_unary(PpEval* e) {
  if (pe_is(e, CPRIME_PP_PLUS)) { pe_next(e); return pe_unary(e); }
  if (pe_is(e, CPRIME_PP_MINUS)) { pe_next(e); return (u64)(-(i64)pe_unary(e)); }
  if (pe_is(e, CPRIME_PP_BANG)) { pe_next(e); return pe_unary(e) ? 0 : 1; }
  if (pe_is(e, CPRIME_PP_TILDE)) { pe_next(e); return ~pe_unary(e); }
  return pe_primary(e);
}

static u64 pe_mul(PpEval* e) {
  u64 v = pe_unary(e);
  for (;;) {
    if (pe_is(e, CPRIME_PP_STAR)) { pe_next(e); v = v * pe_unary(e); }
    else if (pe_is(e, CPRIME_PP_SLASH)) {
      pe_next(e);
      u64 r = pe_unary(e);
      if (!r) { pe_fail(e, "division by zero in #if expression"); v = 0; }
      else v = (u64)((i64)v / (i64)r);
    } else if (pe_is(e, CPRIME_PP_PERCENT)) {
      pe_next(e);
      u64 r = pe_unary(e);
      if (!r) { pe_fail(e, "division by zero in #if expression"); v = 0; }
      else v = (u64)((i64)v % (i64)r);
    } else return v;
  }
}

static u64 pe_add(PpEval* e) {
  u64 v = pe_mul(e);
  for (;;) {
    if (pe_is(e, CPRIME_PP_PLUS)) { pe_next(e); v = v + pe_mul(e); }
    else if (pe_is(e, CPRIME_PP_MINUS)) { pe_next(e); v = v - pe_mul(e); }
    else return v;
  }
}

static u64 pe_shift(PpEval* e) {
  u64 v = pe_add(e);
  for (;;) {
    if (pe_is(e, CPRIME_PP_SHL)) { pe_next(e); v = v << (pe_add(e) & 63); }
    else if (pe_is(e, CPRIME_PP_SHR)) { pe_next(e); v = (u64)((i64)v >> (pe_add(e) & 63)); }
    else return v;
  }
}

static u64 pe_rel(PpEval* e) {
  u64 v = pe_shift(e);
  for (;;) {
    if (pe_is(e, CPRIME_PP_LT)) { pe_next(e); v = ((i64)v < (i64)pe_shift(e)) ? 1 : 0; }
    else if (pe_is(e, CPRIME_PP_GT)) { pe_next(e); v = ((i64)v > (i64)pe_shift(e)) ? 1 : 0; }
    else if (pe_is(e, CPRIME_PP_LE)) { pe_next(e); v = ((i64)v <= (i64)pe_shift(e)) ? 1 : 0; }
    else if (pe_is(e, CPRIME_PP_GE)) { pe_next(e); v = ((i64)v >= (i64)pe_shift(e)) ? 1 : 0; }
    else return v;
  }
}

static u64 pe_eq(PpEval* e) {
  u64 v = pe_rel(e);
  for (;;) {
    if (pe_is(e, CPRIME_PP_EQEQ)) { pe_next(e); v = (v == pe_rel(e)) ? 1 : 0; }
    else if (pe_is(e, CPRIME_PP_NE)) { pe_next(e); v = (v != pe_rel(e)) ? 1 : 0; }
    else return v;
  }
}

static u64 pe_band(PpEval* e) {
  u64 v = pe_eq(e);
  while (pe_is(e, CPRIME_PP_AMP)) { pe_next(e); v = v & pe_eq(e); }
  return v;
}

static u64 pe_bxor(PpEval* e) {
  u64 v = pe_band(e);
  while (pe_is(e, CPRIME_PP_CARET)) { pe_next(e); v = v ^ pe_band(e); }
  return v;
}

static u64 pe_bor(PpEval* e) {
  u64 v = pe_bxor(e);
  while (pe_is(e, CPRIME_PP_PIPE)) { pe_next(e); v = v | pe_bxor(e); }
  return v;
}

static u64 pe_land(PpEval* e) {
  u64 v = pe_bor(e);
  while (pe_is(e, CPRIME_PP_ANDAND)) {
    pe_next(e);
    // The RHS must still be consumed when the LHS is false.  Relying on C's
    // `&&` short circuit here left every token after `0 &&` in the input.
    u64 rhs = pe_bor(e);
    v = (v && rhs) ? 1 : 0;
  }
  return v;
}

static u64 pe_lor(PpEval* e) {
  u64 v = pe_land(e);
  while (pe_is(e, CPRIME_PP_OROR)) {
    pe_next(e);
    u64 rhs = pe_land(e);
    v = (v || rhs) ? 1 : 0;
  }
  return v;
}

static u64 pe_cond_impl(PpEval* e) {
  u64 c = pe_lor(e);
  if (pe_is(e, CPRIME_PP_QUESTION)) {
    pe_next(e);
    u64 a = pe_cond_impl(e);
    if (pe_is(e, CPRIME_PP_COLON)) pe_next(e);
    else pe_fail(e, "missing ':' in #if expression");
    u64 b = pe_cond_impl(e);
    return c ? a : b;
  }
  return c;
}

static u64 pe_cond(PpEval* e) { return pe_cond_impl(e); }

// `defined X` and `defined(X)` are resolved before expansion, so a macro named
// `defined` never sees them.
static PpTok* pp_resolve_defined(Pp* pp, PpTok* line) {
  PpTok* out = 0;
  PpTok** tail = &out;
  for (PpTok* p = line; p;) {
    if (pp_is_ident(p, "defined")) {
      PpTok* q = p->next;
      int paren = 0;
      if (q && q->t.kind == CPRIME_TK_PUNCT && q->t.id == CPRIME_PP_LPAREN) {
        paren = 1;
        q = q->next;
      }
      int value = 0;
      if (q && (q->t.kind == CPRIME_TK_IDENT || q->t.kind == CPRIME_TK_KEYWORD)) {
        value = pp_lookup(pp, q->t.text, q->t.len) != 0;
        q = q->next;
      }
      if (paren) {
        if (q && q->t.kind == CPRIME_TK_PUNCT && q->t.id == CPRIME_PP_RPAREN) q = q->next;
        else { q = p->next; value = 0; }
      }
      CprimeTok t;
      t.text = value ? "1" : "0";
      t.len = 1;
      t.kind = CPRIME_TK_NUMBER;
      t.id = 0;
      t.flags = 0;
      t.line = p->t.line;
      t.col = p->t.col;
      t.file = p->t.file;
      PpTok* n = pp_new(pp, &t);
      *tail = n;
      tail = &n->next;
      p = q;
      // `q` is the first token after the whole `defined` expression.  Continue
      // there so a line such as `defined(A) || defined(B)` resolves both
      // occurrences instead of leaving the second as a bare identifier.
      continue;
    }
    PpTok* n = pp_copy(pp, p);
    *tail = n;
    tail = &n->next;
    p = p->next;
  }
  return out;
}

// The value of a #if/#elif expression: resolve defined, expand, then read.
static u64 pp_eval_condition(Pp* pp, PpTok* line, int* ok) {
  PpTok* d = pp_resolve_defined(pp, line);
  d = pp_expand(pp, d);
  PpEval e;
  e.pp = pp;
  e.p = d;
  e.failed = 0;
  u64 v = pe_cond(&e);
  if (e.p && e.p->t.kind != CPRIME_TK_END && !e.failed) {
    pe_fail(&e, "trailing tokens in #if expression");
  }
  *ok = !e.failed;
  return v;
}

// --- files and directives --------------------------------------------------

static int pp_is_hash_at_bol(const PpTok* t) {
  if (!(t->t.flags & CPRIME_TOK_BOL)) return 0;
  return t->t.kind == CPRIME_TK_PUNCT
         && (t->t.id == CPRIME_PP_HASH || t->t.id == CPRIME_PP_HASH_DG);
}

// Splits the list after the end of the logical line that starts at `first`.
static PpTok* pp_cut_line(PpTok* first) {
  PpTok* p = first;
  while (p->next && !(p->next->t.flags & CPRIME_TOK_BOL)) p = p->next;
  PpTok* rest = p->next;
  p->next = 0;
  return rest;
}

static int pp_active(Pp* pp) {
  return pp->ncond == 0 || pp->cond[pp->ncond - 1].active;
}

static u32 pp_add_file(Pp* pp, cstr name) {
  if (pp->nfiles == pp->file_cap) {
    u32 cap = pp->file_cap ? pp->file_cap * 2 : 64;
    if (cap > CPRIME_PP_MAX_FILES) cap = CPRIME_PP_MAX_FILES;
    if (cap <= pp->nfiles) {
      pp_error(pp, "CPRIME0028", "too many files in one translation unit", 0, 0);
      return 0;
    }
    PpFile* grown = (PpFile*)cprime_alloc0(pp->arena, (u64)cap * sizeof(PpFile), 8);
    if (!grown) {
      pp_error(pp, "CPRIME0011", "the file table could not grow", 0, 0);
      return 0;
    }
    for (u32 i = 0; i < pp->nfiles; i++) grown[i] = pp->files[i];
    pp->files = grown;
    pp->file_cap = cap;
  }
  u32 id = pp->nfiles++;
  u64 n = cprime_len(name);
  char* copy = (char*)cprime_alloc(pp->arena, n + 1, 1);
  for (u64 i = 0; i <= n; i++) copy[i] = name[i];
  pp->files[id].name = copy;
  pp->files[id].key = 0;
  pp->files[id].text = 0;
  pp->files[id].len = 0;
  pp->files[id].id = id;
  pp->files[id].once = 0;
  pp->files[id].in_use = 0;
  pp->files[id].bias = 0;
  pp->files[id].name_file = 0;
  return id;
}

static void pp_file(Pp* pp, cstr key, cstr display, CprimeBytes* loaded);

// The spelling of a header name: a string literal, or the tokens between < >.
static int pp_header_name(Pp* pp, PpTok* line, char* out, u64 cap, int* angled) {
  PpTok* p = line;
  if (!p) return 0;
  if (p->t.kind == CPRIME_TK_STRING && p->t.len >= 2) {
    u64 n = p->t.len - 2;
    if (n + 1 > cap) n = cap - 1;
    for (u64 i = 0; i < n; i++) out[i] = p->t.text[i + 1];
    out[n] = 0;
    *angled = 0;
    return 1;
  }
  if (p->t.kind == CPRIME_TK_PUNCT && p->t.id == CPRIME_PP_LT) {
    u64 n = 0;
    for (PpTok* q = p->next; q; q = q->next) {
      if (q->t.kind == CPRIME_TK_PUNCT && q->t.id == CPRIME_PP_GT) { out[n] = 0; *angled = 1; return n > 0; }
      for (u32 i = 0; i < q->t.len && n + 1 < cap; i++) out[n++] = q->t.text[i];
    }
    return 0;
  }
  return 0;
}

enum { CPRIME_FILE_CACHE_BUCKETS = 16384 };
enum { CPRIME_INCLUDE_CACHE_BUCKETS = 4096 };

struct CprimeCachedFile {
  cstr path;
  u8* data;
  u64 len, cap;
  CprimeCachedFile* next;
};

struct CprimeFileCache {
  int ready;
  CprimeArena arena;
  CprimeCachedFile* buckets[CPRIME_FILE_CACHE_BUCKETS];
  struct PpIncludeMemo* includes[CPRIME_INCLUDE_CACHE_BUCKETS];
};

static CprimeFileCache cprime_file_cache;
static int cprime_source_cache_on = 0;

static int pp_read_file_direct(Pp* pp, cstr path, CprimeBytes* out) {
  out->data = 0;
  out->len = 0;
  out->cap = 0;
  handle h = CreateFileA(path, CPRIME_ACCESS_READ, CPRIME_SHARE_READ, 0,
                         CPRIME_OPEN_EXISTING, CPRIME_ATTR_NORMAL, 0);
  if ((u64)h == CPRIME_INVALID_HANDLE) return 0;
  i64 size = 0;
  if (!GetFileSizeEx(h, &size) || size < 0) { CloseHandle(h); return 0; }
  u64 cap = (u64)size + 1;
  u8* mem = (u8*)cprime_alloc(pp->arena, cap, 1);
  if (!mem) { CloseHandle(h); return 0; }
  u64 done = 0;
  while (done < (u64)size) {
    u32 got = 0;
    u32 want = (u32)(((u64)size - done) > 0x40000000ull
                       ? 0x40000000ull : ((u64)size - done));
    if (!ReadFile(h, mem + done, want, &got, 0) || got == 0) break;
    done += got;
  }
  CloseHandle(h);
  mem[done] = 0;
  out->data = mem;
  out->len = done;
  out->cap = cap;
  return 1;
}

static u32 cprime_file_path_hash(cstr path) {
  u32 h = 2166136261u;
  for (u64 i = 0; path[i]; i++) {
    h ^= (u8)path[i];
    h *= 16777619u;
  }
  return h | 1u;
}

// A batch compiles hundreds of TUs against the same immutable headers.  Cache
// the source bytes for the lifetime of this process.  This is an I/O cache for
// one invocation of the compiler, not a persisted or cross-run compile cache;
// every unique path is still opened and read afresh in the process.
static int pp_read_file(Pp* pp, cstr path, CprimeBytes* out) {
  if (!cprime_source_cache_on) return pp_read_file_direct(pp, path, out);
  out->data = 0;
  out->len = 0;
  out->cap = 0;
  if (!cprime_file_cache.ready) {
    cprime_arena_init(&cprime_file_cache.arena, 64 * 1024);
    cprime_file_cache.ready = 1;
  }
  u32 bucket = cprime_file_path_hash(path) & (CPRIME_FILE_CACHE_BUCKETS - 1);
  CprimeCachedFile* cache = cprime_file_cache.buckets[bucket];
  while (cache) {
    if (cprime_eq(cache->path, path)) {
      if (!cache->data) {
        return 0;
      }
      out->data = cache->data;
      out->len = cache->len;
      out->cap = cache->cap;
      return 1;
    }
    cache = cache->next;
  }
  handle h = CreateFileA(path, CPRIME_ACCESS_READ, CPRIME_SHARE_READ, 0,
                         CPRIME_OPEN_EXISTING, CPRIME_ATTR_NORMAL, 0);
  if ((u64)h == CPRIME_INVALID_HANDLE) {
    if (!cache) {
      cache = (CprimeCachedFile*)cprime_alloc0(
          &cprime_file_cache.arena, sizeof(CprimeCachedFile), 8);
      u64 pn = cprime_len(path);
      char* keep = (char*)cprime_alloc(&cprime_file_cache.arena, pn + 1, 1);
      if (cache && keep) {
        for (u64 i = 0; i <= pn; i++) keep[i] = path[i];
        cache->path = keep;
        cache->next = cprime_file_cache.buckets[bucket];
        cprime_file_cache.buckets[bucket] = cache;
      }
    }
    return 0;
  }
  i64 size = 0;
  if (!GetFileSizeEx(h, &size) || size < 0) { CloseHandle(h); return 0; }
  u64 cap = (u64)size + 1;
  CprimeArena* store = cprime_file_cache.ready ? &cprime_file_cache.arena : pp->arena;
  u8* mem = (u8*)cprime_alloc(store, cap, 1);
  if (!mem && store != pp->arena) mem = (u8*)cprime_alloc(pp->arena, cap, 1);
  if (!mem) { CloseHandle(h); return 0; }
  u64 done = 0;
  while (done < (u64)size) {
    u32 got = 0;
    u32 want = (u32)(((u64)size - done) > 0x40000000ull
                       ? 0x40000000ull : ((u64)size - done));
    if (!ReadFile(h, mem + done, want, &got, 0) || got == 0) break;
    done += got;
  }
  CloseHandle(h);
  mem[done] = 0;
  out->data = mem;
  out->len = done;
  out->cap = cap;
  if (store == &cprime_file_cache.arena) {
    if (!cache) {
      cache = (CprimeCachedFile*)cprime_alloc0(
          &cprime_file_cache.arena, sizeof(CprimeCachedFile), 8);
      u64 pn = cprime_len(path);
      char* keep = (char*)cprime_alloc(&cprime_file_cache.arena, pn + 1, 1);
      if (cache && keep) {
        for (u64 i = 0; i <= pn; i++) keep[i] = path[i];
        cache->path = keep;
        cache->next = cprime_file_cache.buckets[bucket];
        cprime_file_cache.buckets[bucket] = cache;
      } else {
        cache = 0;
      }
    }
    if (cache) {
      cache->data = mem;
      cache->len = done;
      cache->cap = cap;
    }
  }
  return 1;
}

struct PpIncludeMemo {
  cstr name, source_dir, path;
  u32 hash;
  u8 angled, found;
  PpIncludeMemo* next;
};

static u32 pp_include_memo_hash(cstr name, cstr source_dir, int angled) {
  u32 h = 2166136261u;
  for (u64 i = 0; name[i]; i++) { h ^= (u8)name[i]; h *= 16777619u; }
  h ^= (u32)(angled ? 1 : 0);
  h *= 16777619u;
  for (u64 i = 0; source_dir[i]; i++) {
    h ^= (u8)source_dir[i];
    h *= 16777619u;
  }
  return h | 1u;
}

static PpIncludeMemo* pp_include_memo_find(cstr name, cstr source_dir, int angled) {
  if (!cprime_file_cache.ready) return 0;
  u32 h = pp_include_memo_hash(name, source_dir, angled);
  for (PpIncludeMemo* e = cprime_file_cache.includes[
           h & (CPRIME_INCLUDE_CACHE_BUCKETS - 1)];
       e; e = e->next) {
    if (e->hash != h || e->angled != (u8)(angled ? 1 : 0)) continue;
    if (cprime_eq(e->name, name) && cprime_eq(e->source_dir, source_dir)) return e;
  }
  return 0;
}

static PpIncludeMemo* pp_include_memo_save(cstr name, cstr source_dir,
                                           int angled, cstr path, int found) {
  if (!cprime_file_cache.ready) return 0;
  PpIncludeMemo* e = pp_include_memo_find(name, source_dir, angled);
  if (!e) {
    e = (PpIncludeMemo*)cprime_alloc0(
        &cprime_file_cache.arena, sizeof(PpIncludeMemo), 8);
    if (!e) return 0;
    u64 nn = cprime_len(name), dn = cprime_len(source_dir);
    char* name_copy = (char*)cprime_alloc(&cprime_file_cache.arena, nn + 1, 1);
    char* dir_copy = (char*)cprime_alloc(&cprime_file_cache.arena, dn + 1, 1);
    if (!name_copy || !dir_copy) return 0;
    for (u64 i = 0; i <= nn; i++) name_copy[i] = name[i];
    for (u64 i = 0; i <= dn; i++) dir_copy[i] = source_dir[i];
    e->name = name_copy;
    e->source_dir = dir_copy;
    e->angled = (u8)(angled ? 1 : 0);
    e->hash = pp_include_memo_hash(name, source_dir, angled);
    u32 bucket = e->hash & (CPRIME_INCLUDE_CACHE_BUCKETS - 1);
    e->next = cprime_file_cache.includes[bucket];
    cprime_file_cache.includes[bucket] = e;
  }
  e->found = (u8)(found ? 1 : 0);
  if (!e->path || found) {
    u64 pn = cprime_len(path);
    char* path_copy = (char*)cprime_alloc(
        &cprime_file_cache.arena, pn + 1, 1);
    if (!path_copy) return 0;
    for (u64 i = 0; i <= pn; i++) path_copy[i] = path[i];
    e->path = path_copy;
  }
  return e;
}

static int pp_find_include(Pp* pp, cstr name, int angled, char* out, u64 cap,
                           CprimeBytes* loaded) {
  loaded->data = 0;
  loaded->len = 0;
  loaded->cap = 0;
  if (!angled) {
    char dir[512];
    cstr cur = pp->cur_file < pp->nfiles ? pp->files[pp->cur_file].key : "";
    if (!cur) cur = pp->cur_file < pp->nfiles ? pp->files[pp->cur_file].name : "";
    cprime_path_dir(cur, dir, sizeof(dir));
    cprime_path_join(dir, name, out, cap);
    if (pp_read_file(pp, out, loaded)) return 1;
  }
  for (u32 i = 0; i < pp->ninc_dirs; i++) {
    cprime_path_join(pp->inc_dirs[i], name, out, cap);
    if (pp_read_file(pp, out, loaded)) return 1;
  }
  cprime_path_join(".", name, out, cap);
  if (pp_read_file(pp, out, loaded)) return 1;
  return 0;
}

static int pp_once_already(Pp* pp, cstr key) {
  for (u32 i = 0; i < pp->nfiles; i++) {
    if (pp->files[i].once && pp->files[i].key && cprime_eq(pp->files[i].key, key)) return 1;
  }
  return 0;
}

// A `#define`: name, optional function-like parameter list (only when the `(`
// is adjacent), and a replacement list.
static void pp_do_define(Pp* pp, PpTok* rest) {
  if (!rest || (rest->t.kind != CPRIME_TK_IDENT && rest->t.kind != CPRIME_TK_KEYWORD)) {
    pp_error(pp, "CPRIME0015", "#define needs a name",
             rest ? rest->t.line : 0, rest ? rest->t.col : 0);
    return;
  }
  const CprimeTok* name = &rest->t;
  PpTok* after = rest->next;
  int func = 0;
  if (after && after->t.kind == CPRIME_TK_PUNCT && after->t.id == CPRIME_PP_LPAREN
      && after->t.text == name->text + name->len) {
    func = 1;
  }

  CprimeMacro* m = pp_macro_new(pp, name->text, name->len, func);

  if (func) {
    PpTok* p = after->next;
    PpTok* params = 0;
    PpTok** ptail = &params;
    u32 n = 0;
    int variadic = 0;
    if (p && p->t.kind == CPRIME_TK_PUNCT && p->t.id == CPRIME_PP_RPAREN) {
      p = p->next;
    } else {
      int at_param_start = 1;
      for (;;) {
        if (!p) { pp_error(pp, "CPRIME0016", "unterminated macro parameter list", name->line, name->col); return; }
        if (p->t.kind == CPRIME_TK_PUNCT && p->t.id == CPRIME_PP_ELLIPSIS) {
          variadic = 1;
          // A bare `...` is the parameter `__VA_ARGS__`; a named `args...` is
          // that name.  Either way the slot exists so substitution can find it.
          if (at_param_start) {
            CprimeTok syn;
            syn.text = "__VA_ARGS__";
            syn.len = 11;
            syn.kind = CPRIME_TK_IDENT;
            syn.id = 0;
            syn.flags = 0;
            syn.line = p->t.line;
            syn.col = p->t.col;
            syn.file = p->t.file;
            PpTok* node = pp_new(pp, &syn);
            *ptail = node;
            ptail = &node->next;
            n++;
          }
          p = p->next;
          if (p && p->t.kind == CPRIME_TK_PUNCT && p->t.id == CPRIME_PP_RPAREN) { p = p->next; break; }
          pp_error(pp, "CPRIME0016", "variadic parameter must end the list", name->line, name->col);
          return;
        }
        if (p->t.kind != CPRIME_TK_IDENT) {
          pp_error(pp, "CPRIME0016", "macro parameter is not an identifier", p->t.line, p->t.col);
          return;
        }
        PpTok* node = pp_new(pp, &p->t);
        *ptail = node;
        ptail = &node->next;
        n++;
        at_param_start = 0;
        p = p->next;
        if (p && p->t.kind == CPRIME_TK_PUNCT && p->t.id == CPRIME_PP_ELLIPSIS) {
          // GNU named variadic form (`args...`): the identifier already in
          // this slot receives the entire remaining argument list.
          variadic = 1;
          p = p->next;
          if (p && p->t.kind == CPRIME_TK_PUNCT && p->t.id == CPRIME_PP_RPAREN) {
            p = p->next;
            break;
          }
          pp_error(pp, "CPRIME0016", "variadic parameter must end the list",
                   name->line, name->col);
          return;
        }
        if (p && p->t.kind == CPRIME_TK_PUNCT && p->t.id == CPRIME_PP_COMMA) {
          p = p->next;
          at_param_start = 1;
          continue;
        }
        if (p && p->t.kind == CPRIME_TK_PUNCT && p->t.id == CPRIME_PP_RPAREN) { p = p->next; break; }
        pp_error(pp, "CPRIME0016", "malformed macro parameter list", name->line, name->col);
        return;
      }
    }
    m->nparams = n;
    m->variadic = (u8)(variadic ? 1 : 0);
    m->params = (const CprimeTok*)cprime_alloc(pp->arena,
                                       (u64)(n ? n : 1) * sizeof(CprimeTok), 8);
    {
      CprimeTok* dst = (CprimeTok*)m->params;
      u32 k = 0;
      for (PpTok* q = params; q; q = q->next) { dst[k++] = q->t; }
    }
    after = p;
  }

  // The replacement list: everything left on the line.
  u32 count = 0;
  for (PpTok* q = after; q; q = q->next) count++;
  CprimeTok* body = (CprimeTok*)cprime_alloc(pp->arena, (u64)(count ? count : 1) * sizeof(CprimeTok), 8);
  u32 k = 0;
  for (PpTok* q = after; q; q = q->next) body[k++] = q->t;
  m->body = body;
  m->body_len = count;

  pp_undef(pp, name->text, name->len);
  pp_install(pp, m);
}

// `#include` and `#include_next`: resolve the name, then read and process the
// file in place, so its tokens land where the directive stood.
static void pp_do_include(Pp* pp, PpTok* rest) {
  char name[512];
  int angled = 0;
  if (!pp_header_name(pp, rest, name, sizeof(name), &angled)) {
    // A computed include: expand the line, then look again.
    PpTok* ex = pp_expand(pp, pp_copy_list(pp, rest));
    if (!pp_header_name(pp, ex, name, sizeof(name), &angled)) {
      pp_error(pp, "CPRIME0017", "#include needs a header name",
               rest ? rest->t.line : 0, rest ? rest->t.col : 0);
      return;
    }
  }
  char source_dir[512];
  source_dir[0] = 0;
  if (!angled && pp->cur_file < pp->nfiles) {
    cstr cur = pp->files[pp->cur_file].key;
    if (!cur) cur = pp->files[pp->cur_file].name;
    cprime_path_dir(cur, source_dir, sizeof(source_dir));
  }
  PpIncludeMemo* memo = pp_include_memo_find(name, source_dir, angled);
  char path[512];
  CprimeBytes loaded;
  loaded.data = 0;
  loaded.len = 0;
  loaded.cap = 0;
  int found = 0;
  if (memo && memo->found) {
    u64 pn = cprime_len(memo->path);
    if (pn < sizeof(path)) {
      for (u64 i = 0; i <= pn; i++) path[i] = memo->path[i];
      found = pp_read_file(pp, path, &loaded);
    }
  }
  if (!found && !(memo && !memo->found)) {
    found = pp_find_include(pp, name, angled, path, sizeof(path), &loaded);
    pp_include_memo_save(name, source_dir, angled, path, found);
  }
  if (!found) {
    // Name the header.  An angled include used to report `<...>`, which told a
    // reader nothing; the census over CPrime's tree needs to say *which* headers
    // are missing, because that list is the difference between "cprime lacks a
    // header" and "cprime lacks the mechanism the header would need".
    static char ibuf[256];
    u32 k = 0;
    cstr pre = angled ? "cannot find include file <" : "cannot find include file \"";
    for (u32 q = 0; pre[q] && k + 2 < sizeof(ibuf); q++) ibuf[k++] = pre[q];
    for (u32 q = 0; name[q] && k + 3 < sizeof(ibuf); q++) ibuf[k++] = name[q];
    ibuf[k++] = angled ? '>' : '"';
    ibuf[k] = 0;
    pp_error(pp, "CPRIME0018", ibuf, rest ? rest->t.line : 0, rest ? rest->t.col : 0);
    return;
  }
  pp_file(pp, path, name, &loaded);
}

// `#pragma comment(lib, path)` is the MSVC spelling of a default library in
// COFF.  Expand the pragma first: CL's third-party paths are written as a macro
// followed by a literal, which becomes two adjacent strings here.
static void pp_pragma_comment(Pp* pp, PpTok* rest) {
  PpTok* p = pp_expand(pp, pp_copy_list(pp, rest));
  if (!pp_is_ident(p, "comment")) return;
  p = p->next;
  if (!p || p->t.kind != CPRIME_TK_PUNCT || p->t.id != CPRIME_PP_LPAREN) return;
  p = p->next;
  if (!pp_is_ident(p, "lib")) return;
  p = p->next;
  if (!p || p->t.kind != CPRIME_TK_PUNCT || p->t.id != CPRIME_PP_COMMA) return;
  p = p->next;
  char buf[768];
  u32 n = 0;
  while (p && !(p->t.kind == CPRIME_TK_PUNCT && p->t.id == CPRIME_PP_RPAREN)) {
    if (p->t.kind != CPRIME_TK_STRING) return;
    const char* s = p->t.text;
    u32 m = p->t.len;
    u32 open = 0;
    while (open < m && s[open] != '"') open++;
    if (open >= m) return;
    u32 i = open + 1;
    while (i < m && s[i] != '"') {
      char c = s[i++];
      if (c == '\\' && i < m && s[i] != '"') c = s[i++];
      if (n + 1 < sizeof(buf)) buf[n++] = c;
    }
    p = p->next;
  }
  if (!p || !n) return;
  buf[n] = 0;
  char* keep = (char*)cprime_alloc(pp->arena, n + 1, 1);
  if (!keep) return;
  for (u32 i = 0; i <= n; i++) keep[i] = buf[i];
  PpLinkLib* d = (PpLinkLib*)cprime_alloc0(pp->arena, sizeof(PpLinkLib), 8);
  if (!d) return;
  d->name = keep;
  d->next = pp->link_libs;
  pp->link_libs = d;
}

// The whole of one directive.  `line` starts at the `#`.
static void pp_directive(Pp* pp, PpTok* line) {
  PpTok* d = line->next;
  if (!d) return;                       // a null directive
  // GCC's preprocessed line marker: `# 123 "file" flags`.  The token stream is
  // already in source order, so the marker supplies no tokens; its trailing
  // system-header flag is handled by the declaration layer where needed.
  if (d->t.kind == CPRIME_TK_NUMBER) {
    // GCC preprocessed line marker: `# 3 "file" flags`.  The final flag word
    // controls whether subsequent tokens are in a system header (3 enters one,
    // 2 returns to user code).
    PpTok* q = d->next;
    PpTok* flags = 0;
    while (q) {
      if (q->t.kind == CPRIME_TK_NUMBER) flags = q;
      q = q->next;
    }
    if (flags) {
      u32 v = 0;
      for (u32 i = 0; i < flags->t.len; i++) {
        if (flags->t.text[i] < '0' || flags->t.text[i] > '9') break;
        v = v * 10 + (u32)(flags->t.text[i] - '0');
      }
      if (v == 3) pp->system_mode = 1;
      else if (v & 2) pp->system_mode = 0;
    }
    return;
  }
  if (d->t.kind != CPRIME_TK_IDENT && d->t.kind != CPRIME_TK_KEYWORD) {
    // In GAS assembly, `#` begins a comment (and preprocessed line markers use
    // `# 1 "file"`).  C keeps rejecting malformed directives.
    if (pp->asm_mode) return;
    pp_error(pp, "CPRIME0019", "unknown preprocessing directive", d->t.line, d->t.col);
    return;
  }
  cstr n = d->t.text;
  u32 nl = d->t.len;
  PpTok* rest = d->next;

  int is = 0;
  // --- conditionals: these are processed even while skipping, because the
  // skipping has to nest.
  if (cprime_eq_n(n, "ifdef", nl) && nl == 5) { is = 1; }
  else if (cprime_eq_n(n, "ifndef", nl) && nl == 6) { is = 2; }
  else if (cprime_eq_n(n, "if", nl) && nl == 2) { is = 3; }
  else if (cprime_eq_n(n, "elif", nl) && nl == 4) { is = 4; }
  else if (cprime_eq_n(n, "else", nl) && nl == 4) { is = 5; }
  else if (cprime_eq_n(n, "endif", nl) && nl == 5) { is = 6; }
  if (is) {
    int parent = pp_active(pp);
    if (is <= 3) {
      if (pp->ncond >= CPRIME_PP_MAX_COND) {
        pp_error(pp, "CPRIME0020", "#if nesting too deep", d->t.line, d->t.col);
        return;
      }
      PpCond* c = &pp->cond[pp->ncond++];
      c->parent_active = (u8)(parent ? 1 : 0);
      c->saw_else = 0;
      if (!parent) { c->active = 0; c->taken = 1; return; }
      int value = 0;
      if (is == 1 || is == 2) {
        int defined = 0;
        if (rest && (rest->t.kind == CPRIME_TK_IDENT || rest->t.kind == CPRIME_TK_KEYWORD)) {
          defined = pp_lookup(pp, rest->t.text, rest->t.len) != 0;
        } else {
          pp_error(pp, "CPRIME0021", "#ifdef needs a name", d->t.line, d->t.col);
        }
        value = (is == 1) ? defined : !defined;
      } else {
        int ok = 0;
        value = (int)(pp_eval_condition(pp, rest, &ok) != 0);
        if (!ok) return;
      }
      c->active = (u8)(value ? 1 : 0);
      c->taken = (u8)(value ? 1 : 0);
      return;
    }
    if (pp->ncond == 0) {
      pp_error(pp, "CPRIME0022", "#endif without #if", d->t.line, d->t.col);
      return;
    }
    PpCond* c = &pp->cond[pp->ncond - 1];
    if (is == 4) {
      if (c->saw_else) { pp_error(pp, "CPRIME0023", "#elif after #else", d->t.line, d->t.col); return; }
      if (!c->parent_active || c->taken) { c->active = 0; return; }
      int ok = 0;
      int value = (int)(pp_eval_condition(pp, rest, &ok) != 0);
      if (!ok) { c->active = 0; return; }
      c->active = (u8)(value ? 1 : 0);
      if (value) c->taken = 1;
      return;
    }
    if (is == 5) {
      if (c->saw_else) { pp_error(pp, "CPRIME0023", "#else after #else", d->t.line, d->t.col); return; }
      c->saw_else = 1;
      c->active = (u8)((c->parent_active && !c->taken) ? 1 : 0);
      c->taken = 1;
      return;
    }
    pp->ncond--;
    return;
  }

  if (!pp_active(pp)) return;

  if (cprime_eq_n(n, "define", nl) && nl == 6) { pp_do_define(pp, rest); return; }
  if (cprime_eq_n(n, "undef", nl) && nl == 5) {
    if (rest && (rest->t.kind == CPRIME_TK_IDENT || rest->t.kind == CPRIME_TK_KEYWORD)) {
      pp_undef(pp, rest->t.text, rest->t.len);
    } else {
      pp_error(pp, "CPRIME0024", "#undef needs a name", d->t.line, d->t.col);
    }
    return;
  }
  if ((cprime_eq_n(n, "include", nl) && nl == 7)
      || (cprime_eq_n(n, "include_next", nl) && nl == 12)) {
    pp_do_include(pp, rest);
    return;
  }
  if (cprime_eq_n(n, "line", nl) && nl == 4) {
    PpTok* args = rest ? pp_expand(pp, pp_copy_list(pp, rest)) : 0;
    if (args && args->t.kind == CPRIME_TK_NUMBER) {
      u64 v = 0;
      if (pe_number(args->t.text, args->t.len, &v)) {
        PpFile* f = &pp->files[pp->cur_file];
        u32 phys = 0;
        PpTok* q = line;
        while (q) { phys = q->t.line; q = q->next; }
        f->bias = (i64)v - (i64)(phys + 1);
      }
      PpTok* nf = args->next;
      if (nf && nf->t.kind == CPRIME_TK_STRING && nf->t.len >= 2) {
        char tmp[512];
        u64 m = nf->t.len - 2;
        if (m > 510) m = 510;
        for (u64 i = 0; i < m; i++) tmp[i] = nf->t.text[i + 1];
        tmp[m] = 0;
        pp->files[pp->cur_file].name_file = pp_add_file(pp, tmp);
      }
    } else {
      pp_error(pp, "CPRIME0025", "#line needs a line number", d->t.line, d->t.col);
    }
    return;
  }
  if (cprime_eq_n(n, "error", nl) && nl == 5) {
    pp_error(pp, "CPRIME0026", "user #error", d->t.line, d->t.col);
    return;
  }
  if (cprime_eq_n(n, "warning", nl) && nl == 7) {
    return;   // recorded by the caller if it asks; never fatal
  }
  if (cprime_eq_n(n, "pragma", nl) && nl == 6) {
    if (rest && pp_is_ident(rest, "once")) {
      pp->files[pp->cur_file].once = 1;
    } else if (rest && pp_is_ident(rest, "comment")) {
      pp_pragma_comment(pp, rest);
    }
    return;   // unknown pragmas are ignored, as the standard allows
  }
  // Unknown directives are ignored; GCC and MSVC do the same so that vendor
  // pragmas in system headers do not stop the build.
}

// --- processing one file ---------------------------------------------------

static void pp_file(Pp* pp, cstr key, cstr display, CprimeBytes* loaded) {
  CprimeBytes src;
  src.data = 0;
  src.len = 0;
  src.cap = 0;
  if (loaded && loaded->data) {
    src = *loaded;
    loaded->data = 0;
    loaded->len = 0;
    loaded->cap = 0;
  }
  if (pp->err.set) return;
  if (pp->include_depth >= CPRIME_PP_MAX_DEPTH) {
    pp_error(pp, "CPRIME0027", "#include nested too deeply", 0, 0);
    return;
  }
  if (pp_once_already(pp, key)) return;

  u32 id = pp_add_file(pp, display);
  if (pp->err.set) return;
  // `key` is usually the include resolver's frame buffer, reused by the next
  // include.  A `#pragma once` file must keep its own resolved path, or a later
  // header compares equal to the earlier file's mutated buffer and is skipped.
  u64 key_len = cprime_len(key);
  char* key_copy = (char*)cprime_alloc(pp->arena, key_len + 1, 1);
  if (!key_copy) {
    pp_error(pp, "CPRIME0011", "the include key could not be preserved", 0, 0);
    return;
  }
  for (u64 i = 0; i <= key_len; i++) key_copy[i] = key[i];
  pp->files[id].key = key_copy;

  if (pp->given && pp->given_name && key == pp->given_name) {
    src.data = (u8*)pp->given;              // a string compile: the buffer *is* the file
    src.len = pp->given_len;
    src.cap = pp->given_len;
  } else if (!src.data && !pp_read_file(pp, key, &src)) {
    pp_error(pp, "CPRIME0018", "cannot read file", 0, 0);
    return;
  }

  if (pp->asm_mode && src.len) {
    // C treats `$` as an identifier-start byte in this lexer, while GAS uses it
    // as the immediate prefix.  In assembly mode separate `$name` into two
    // tokens in every source and include so macro lookup sees `name`.
    u8* separated = (u8*)cprime_alloc(pp->arena, src.len * 2 + 1, 1);
    if (!separated) { pp_error(pp, "CPRIME0011", "out of memory", 0, 0); return; }
    u64 n = 0;
    char quote = 0;
    for (u64 i = 0; i < src.len; i++) {
      u8 c = src.data[i];
      separated[n++] = c;
      // A quote in a GAS `#` comment does not escape the line.  Leave a
      // backslash-newline splice intact for a real continued literal, but end
      // all other line-local quote state before the next `$name` is split.
      if (c == '\n' || c == '\r') {
        if (i == 0 || src.data[i - 1] != '\\') quote = 0;
        continue;
      }
      if (quote) {
        if (c == '\\' && i + 1 < src.len) separated[n++] = src.data[++i];
        else if (c == quote) quote = 0;
        continue;
      }
      if (c == '"' || c == '\'') { quote = (char)c; continue; }
      if (c == '$' && i + 1 < src.len) {
        char x = (char)src.data[i + 1];
        if ((x >= 'a' && x <= 'z') || (x >= 'A' && x <= 'Z')
            || x == '_' || x == '$') separated[n++] = ' ';
      }
    }
    src.data = separated;
    src.len = n;
    src.cap = n;
  }

  // The main input's own length bounds its token count - one token per byte is
  // the worst case - so the output array is sized once, here, instead of being
  // doubled and copied from 4 KiB as the unit fills.  An include that pushes
  // past the estimate still grows the sink by doubling; it just does not pay
  // for the main unit's growth, which is the whole of the cost on a large flat
  // file.  The token sink's own growth path stays as the fallback.
  if (!pp->out.v) {
    // A source byte yields a token in the worst case (a file of punctuators),
    // but real code averages two or three bytes per token, and sizing the whole
    // sink by the worst case commits memory the unit never uses - on the flat
    // shape it was the largest single allocation in the run.  The estimate is
    // half the input; a denser file still grows by doubling below.
    u64 cap0 = src.len / 2 + 1024;
    CprimeTok* v = (CprimeTok*)cprime_alloc(pp->arena, cap0 * sizeof(CprimeTok), 8);
    if (!v) { pp_error(pp, "CPRIME0011", "out of memory", 0, 0); return; }
    pp->out.v = v;
    pp->out.cap = cap0;
    pp->out.n = 0;
  }

  // The lexer writes each token *into the node that will hold it*, one array
  // instead of two, and the array is a chain of blocks rather than one
  // one-node-per-source-byte allocation.  PpTok begins with its CprimeTok, so a
  // block of nodes is a perfectly good strided token sink; sizing it by the
  // input's worst case charged a comment-heavy header 56 bytes of node per byte
  // of prose, and `src` committed 31 MB of node for 11 MB of tokens.
  CprimeLexSink sink;
  if (!cprime_lex_chained(&sink, pp->arena, sizeof(PpTok), CPRIME_LEX_BLOCK_SLOTS)) {
    pp_error(pp, "CPRIME0011", "out of memory", 0, 0);
    return;
  }
  CprimeLexError le;
  u64 ntoks = cprime_lex((const char*)src.data, src.len, &sink, pp->arena, &le,
                     pp->asm_mode);
  if (le.set) {
    pp->err.set = 1;
    pp->err.code = le.code;
    pp->err.msg = le.msg;
    pp->err.file = pp->files[id].name;
    pp->err.line = le.line;
    pp->err.col = le.col;
    return;
  }
  if (sink.failed) { pp_error(pp, "CPRIME0011", "out of memory", 0, 0); return; }

  // Link every token into one list, in order, across the blocks; the END token
  // closes the list and is not part of it (it only carries the file, for a
  // diagnostic that runs off the end).
  PpTok* list = 0;
  PpTok** tail = &list;
  int done = 0;
  for (CprimeLexBlk* b = sink.head; b && !done; b = b->next) {
    PpTok* base = (PpTok*)((u8*)b + sizeof(CprimeLexBlk));
    for (u64 i = 0; i < b->used; i++) {
      PpTok* node = &base[i];
      node->t.file = id;
      if (node->t.kind == CPRIME_TK_END) { done = 1; break; }
      node->hide = 0;
      node->from_macro = 0;
      *tail = node;
      tail = &node->next;
    }
  }
  *tail = 0;

  u32 saved = pp->cur_file;
  pp->cur_file = id;
  pp->include_depth++;

  PpTok* cur = list;
  while (cur && !pp->err.set) {
    if (pp_is_hash_at_bol(cur)) {
      PpTok* line = cur;
      cur = pp_cut_line(cur);
      pp_directive(pp, line);
      continue;
    }
    // A *run* of ordinary lines, up to the next directive.  Expansion is not
    // per line: a function-like macro invocation may span lines, and cutting the
    // list at every newline handed `pp_collect_args` a list with no closing `)`
    // in it - a `cprime_lex_emit(` call split over two lines came back as
    // `missing ')' in macro arguments`, and that is valid C++.  The run is the
    // longest span with no directive inside it, so the conditional state
    // (`pp_active`) is the same at every token in it.  It also means one
    // expansion and one output walk per run instead of per line.
    PpTok* run = cur;
    PpTok* q = cur;
    while (q->next && !pp_is_hash_at_bol(q->next)) q = q->next;
    cur = q->next;
    q->next = 0;
    if (pp_active(pp)) {
      PpTok* ex = pp_expand(pp, run);
      // The push, in place: this loop runs once per surviving token of the whole
      // unit and the copy it makes is the only work in it, so the sink's growth
      // test, the store and the #line adjustment are written out rather than
      // called.  G7.1 named `pp_push_from_file` and `pp_push_tok` together at 59
      // per-mille of the flat unit.
      for (PpTok* e = ex; e; e = e->next) {
        u32 f = e->t.file;
        if (pp->out.n >= pp->out.cap) {
          pp_grow_out(pp);
          if (pp->out.n >= pp->out.cap) break;
        }
        CprimeTok* d = &pp->out.v[pp->out.n++];
        *d = e->t;
        if (pp->system_mode) d->flags |= CPRIME_TOK_SYSTEM;
        d->file = (u16)f;
        if (f < CPRIME_PP_MAX_FILES) {
          PpFile* pf = &pp->files[f];
          if (pf->bias) d->line = (u32)((i64)d->line + pf->bias);
          if (pf->name_file) d->file = (u16)pf->name_file;
        }
      }
    }
  }

  pp->include_depth--;
  pp->cur_file = saved;
}

// --- the public surface ----------------------------------------------------

static void pp_define_empty(Pp* pp, cstr name) {
  u32 n = (u32)cprime_len(name);
  CprimeMacro* m = pp_macro_new(pp, name, n, 0);
  if (!m) return;
  m->body = 0;
  m->body_len = 0;
  pp_undef(pp, name, n);
  pp_install(pp, m);
}

static void pp_init(Pp* pp, CprimeArena* arena) {
  pp->arena = arena;
  for (u32 i = 0; i < CPRIME_PP_BUCKETS; i++) pp->buckets[i] = 0;
  for (u32 i = 0; i < 4; i++) pp->macro_first[i] = 0;
  pp->files = 0;
  pp->file_cap = 0;
  pp->nfiles = 0;
  pp->cur_file = 0;
  pp->inc_dirs = 0;
  pp->ninc_dirs = 0;
  pp->inc_cap = 0;
  pp->ncond = 0;
  pp->out.v = 0;
  pp->out.n = 0;
  pp->out.cap = 0;
  pp->steps = 0;
  pp->counter = 0;
  pp->include_depth = 0;
  pp->macro_serial = 0;
  pp->link_libs = 0;
  pp->err.set = 0;
  pp->err.code = "";
  pp->err.msg = "";
  pp->err.file = "";
  pp->err.line = 0;
  pp->err.col = 0;
  pp->builtins_prelude = 0;
  pp->system_mode = 0;

  // x64 Windows has one calling convention.  cpc spells that as `__stdcall`,
  // which is a token its front end accepts; cprime's declaration parser does
  // not need another declarator spelling for the same ABI.
  pp_define_empty(pp, "WINAPI");
  pp_define_empty(pp, "__stdcall");
  pp_define_empty(pp, "__cdecl");
  pp_define_empty(pp, "__fastcall");

  // The predefined set.  It is deliberately short: the language is C++17, the
  // target is the host, and nothing else is promised.  CPrime announces the
  // TCC-family marker rather than a GCC/MSVC identity; CL's compiler switch is
  // written against that contract, so sharing it keeps the unmodified headers
  // on the same clCPC path the build expects.
  pp_define_number(pp, "__cplusplus", 201703L);
  pp_define_number(pp, "__STDC_HOSTED__", 0);
  pp_define_number(pp, "__STDC__", 1);
  pp_define_number(pp, "__STDC_VERSION__", 201112L);
  pp_define_number(pp, "__TINYC__", 928);
  pp_define_number(pp, "__cprime__", 1);
  pp_define_number(pp, "__CPRIME__", 1);
  pp_define_number(pp, "__CPRIME_HAS_BUILTIN_SIZE_T", 1);
  pp_define_number(pp, "_M_X64", 100);
  pp_define_number(pp, "_M_AMD64", 100);
  pp_define_number(pp, "__x86_64__", 1);
  pp_define_number(pp, "__x86_64", 1);
  pp_define_number(pp, "__amd64__", 1);
  pp_define_number(pp, "__amd64", 1);
  pp_define_number(pp, "_WIN32", 1);
  pp_define_number(pp, "_WIN64", 1);
  pp_define_number(pp, "__windows__", 1);
  pp_define_number(pp, "__LP64__", 0);
  pp_define_number(pp, "__LLP64__", 1);
  pp_define_number(pp, "__CHAR_BIT__", 8);
  pp_define_number(pp, "__SIZEOF_POINTER__", 8);
  pp_define_number(pp, "__SIZEOF_LONG__", 4);
  pp_define_number(pp, "__SIZEOF_INT__", 4);
  pp_define_number(pp, "__SIZEOF_SHORT__", 2);
  pp_define_number(pp, "__SIZEOF_LONG_LONG__", 8);
  pp_define_number(pp, "__SIZEOF_FLOAT__", 4);
  pp_define_number(pp, "__SIZEOF_DOUBLE__", 8);
  pp_define_number(pp, "__BYTE_ORDER__", 1234);
  pp_define_number(pp, "__ORDER_LITTLE_ENDIAN__", 1234);
  pp_define_builtin(pp, "__LINE__", CPRIME_PP_BI_LINE);
  pp_define_builtin(pp, "__FILE__", CPRIME_PP_BI_FILE);
  pp_define_builtin(pp, "__COUNTER__", CPRIME_PP_BI_COUNTER);
  pp_define_builtin(pp, "__DATE__", CPRIME_PP_BI_DATE);
  pp_define_builtin(pp, "__TIME__", CPRIME_PP_BI_TIME);
  pp_define_builtin(pp, "__INCLUDE_LEVEL__", CPRIME_PP_BI_INCLUDE_LEVEL);
  pp_define_builtin_func(pp, "__has_attribute", CPRIME_PP_BI_HAS_ATTRIBUTE);
  pp_define_builtin_func(pp, "__has_cpp_attribute", CPRIME_PP_BI_HAS_ATTRIBUTE);
  pp_define_builtin_func(pp, "__has_c_attribute", CPRIME_PP_BI_HAS_ATTRIBUTE);
  pp_define_builtin_func(pp, "__has_builtin", CPRIME_PP_BI_HAS_BUILTIN);
  pp_define_builtin_func(pp, "__has_feature", CPRIME_PP_BI_HAS_FEATURE);
  pp_define_builtin_func(pp, "__has_extension", CPRIME_PP_BI_HAS_EXTENSION);
  // The eight predefined *type* macros, with the exact expansions read off
  // cpc's own `-E` (probes `build/mgr-pp.cpp`, `build/mgr-pp2.cpp`).  cpc does
  // **not** define `__INTMAX_TYPE__`, `__UINTMAX_TYPE__`, `__INT8_TYPE__`,
  // `__INT16_TYPE__`, `__CHAR16_TYPE__`, `__CHAR32_TYPE__` or
  // `__SIG_ATOMIC_TYPE__` - they pass through unexpanded - so exactly these
  // eight are defined and no others: the oracle is cpc, not GCC.  A macro whose
  // body is a *type* needs more than one token, which `pp_define_number` and
  // `pp_define_string` cannot write, so the re-lexing path `-D` already uses
  // does the work.  `static __SIZE_TYPE__ allocated, released;` read the name as
  // a declarator and answered `expected ';' after a declaration`
  // (`test_implicit_global_deallocation.cpp`).
  pp_define_type(pp, "__SIZE_TYPE__", "unsigned long long");
  pp_define_type(pp, "__PTRDIFF_TYPE__", "long long");
  pp_define_type(pp, "__WCHAR_TYPE__", "unsigned short");
  pp_define_type(pp, "__WINT_TYPE__", "unsigned short");
  pp_define_type(pp, "__INTPTR_TYPE__", "long long");
  pp_define_type(pp, "__UINTPTR_TYPE__", "unsigned long long");
  pp_define_type(pp, "__INT32_TYPE__", "int");
  pp_define_type(pp, "__INT64_TYPE__", "long long");
  pp_define_type(pp, "__int64", "long long");
}

static int pp_add_include_dir(Pp* pp, cstr dir) {
  if (pp->ninc_dirs == pp->inc_cap) {
    u32 cap = pp->inc_cap ? pp->inc_cap * 2 : 16;
    cstr* grown = (cstr*)cprime_alloc(pp->arena, (u64)cap * sizeof(cstr), 8);
    if (!grown) {
      pp->err.set = 1;
      pp->err.code = "CPRIME0011";
      pp->err.msg = "the include-directory list could not grow";
      return 0;
    }
    for (u32 i = 0; i < pp->ninc_dirs; i++) grown[i] = pp->inc_dirs[i];
    pp->inc_dirs = grown;
    pp->inc_cap = cap;
  }
  pp->inc_dirs[pp->ninc_dirs++] = dir;
  return 1;
}

// A -D definition: NAME or NAME=VALUE.
static void pp_define_cmdline(Pp* pp, cstr spec) {
  u64 n = cprime_len(spec);
  u64 eq = n;
  for (u64 i = 0; i < n; i++) if (spec[i] == '=') { eq = i; break; }
  if (eq == n) {
    pp_define_number(pp, spec, 1);   // -DNAME means NAME=1
    return;
  }
  u64 name_len = eq;
  char* name = (char*)cprime_alloc(pp->arena, name_len + 1, 1);
  for (u64 i = 0; i < name_len; i++) name[i] = spec[i];
  name[name_len] = 0;
  cstr value = spec + eq + 1;
  // A numeric value stays a number; anything else is captured as tokens by
  // re-lexing the replacement text.
  u64 v = 0;
  u64 vl = cprime_len(value);
  if (pe_number(value, (u32)vl, &v)) { pp_define_number(pp, name, v); return; }
  if (vl == 0) { pp_define_number(pp, name, 1); return; }
  CprimeTok* bt = (CprimeTok*)cprime_alloc(pp->arena, (vl + 2) * sizeof(CprimeTok), 8);
  if (!bt) {
    pp->err.set = 1;
    pp->err.code = "CPRIME0011";
    pp->err.msg = "a command-line macro body could not be allocated";
    return;
  }
  CprimeLexError le;
  CprimeLexSink sk; cprime_lex_flat(&sk, bt, vl + 2, sizeof(CprimeTok));
  u64 got = cprime_lex(value, vl, &sk, pp->arena, &le, 0);
  if (le.set) {
    pp->err.set = 1;
    pp->err.code = le.code;
    pp->err.msg = le.msg;
    return;
  }
  CprimeMacro* m = pp_macro_new(pp, name, (u32)name_len, 0);
  u64 cnt = got ? got - 1 : 0;
  for (u64 i = 0; i < cnt; i++) bt[i].file = 0;
  m->body = bt;
  m->body_len = (u32)cnt;
  pp_undef(pp, name, (u32)name_len);
  pp_install(pp, m);
}

// A predefined macro whose body is a *type*: the re-lexing path above, named
// for what the predefined block uses it for.  `pp_define_number` writes one
// number token and `pp_define_string` one string literal, so a multi-token type
// (`unsigned long long`) needs this.
static void pp_define_type(Pp* pp, cstr name, cstr expansion) {
  // The spec must outlive this call: the re-lexing path gives every body token
  // a `.text` pointing *into* it, so a stack buffer left the macro's tokens
  // pointing at dead stack (`build/mgr-pp.cpp` expanded to garbage).
  char* spec = (char*)cprime_alloc(pp->arena, 64, 1);
  if (!spec) return;
  u64 k = 0;
  for (u64 i = 0; name[i] && k + 1 < 64; i++) spec[k++] = name[i];
  if (k + 1 < 64) spec[k++] = '=';
  for (u64 i = 0; expansion[i] && k + 1 < 64; i++) spec[k++] = expansion[i];
  spec[k] = 0;
  pp_define_cmdline(pp, spec);
}

// Runs the whole translation unit: read `path`, expand, and leave the flat
// token array in pp->out with an END terminator.
static int pp_run_with_forced(Pp* pp, cstr path, cstr* forced, u32 nforced) {
  // Match CPrime's hosted environment: the pointer-sized spellings are
  // available before a platform header can name them.  A temporary virtual
  // file keeps this on the same include/directive path as every other header.
  if (pp->builtins_prelude) {
    static const u8 prelude[] =
      "#include <stddef.h>\n#include <stdint.h>\n#include <assert.h>\n";
    cstr prelude_name = "<cprime-builtins>";
    const u8* saved_given = pp->given;
    u64 saved_len = pp->given_len;
    cstr saved_name = pp->given_name;
    pp->given = prelude;
    pp->given_len = sizeof(prelude) - 1;
    pp->given_name = prelude_name;
    pp_file(pp, prelude_name, prelude_name, 0);
    pp->given = saved_given;
    pp->given_len = saved_len;
    pp->given_name = saved_name;
    if (pp->err.set) return 0;
  }
  for (u32 i = 0; i < nforced; i++) {
    pp_file(pp, forced[i], forced[i], 0);
    if (pp->err.set) return 0;
  }
  pp_file(pp, path, path, 0);
  if (pp->err.set) return 0;
  CprimeTok end;
  end.text = "";
  end.len = 0;
  end.kind = CPRIME_TK_END;
  end.id = 0;
  end.flags = 0;
  end.line = 0;
  end.col = 0;
  end.file = 0;
  pp_push_tok(pp, &end);
  return 1;
}

static int pp_run(Pp* pp, cstr path) {
  return pp_run_with_forced(pp, path, 0, 0);
}
