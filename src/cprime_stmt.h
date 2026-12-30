// cprime - the loop.
//
// cprime_stmt() is the one very fast function: every construct in the language
// flows through it, and it decides - on one switch over the token kind - whether
// it is looking at a declaration, a statement or an expression, and emits as it
// goes (architecture.md, section 1).
//
// Phase 1 is still the shape rather than the language: the loop classifies and
// recurses, and the counters prove it visited every construct exactly once.  The
// dispatch is already the shape it keeps - one switch on the token kind, then
// one switch on the keyword id - because those are the two tables every later
// phase adds rows to rather than branches through.

struct CprimeUnit {
  const CprimeTok* toks;
  u64          ntoks;
  u64          at;
  u64          decls;
  u64          stmts;
  u64          exprs;
  u64          directives;
  u64          blocks;
};

// The decl-specifier heads.  Phase 3 replaces this with the real specifier
// table; here it only has to be honest about what it is looking at.
static int cprime_is_decl_kw(u32 id) {
  switch (id) {
    case CPRIME_KW_ALIGNAS:  case CPRIME_KW_AUTO:     case CPRIME_KW_BOOL:
    case CPRIME_KW_CHAR:     case CPRIME_KW_CHAR16_T: case CPRIME_KW_CHAR32_T:
    case CPRIME_KW_CLASS:    case CPRIME_KW_CONST:    case CPRIME_KW_CONSTEXPR:
    case CPRIME_KW_DECLTYPE: case CPRIME_KW_DOUBLE:   case CPRIME_KW_ENUM:
    case CPRIME_KW_EXTERN:   case CPRIME_KW_FLOAT:    case CPRIME_KW_FRIEND:
    case CPRIME_KW_INLINE:   case CPRIME_KW_INT:      case CPRIME_KW_LONG:
    case CPRIME_KW_MUTABLE:  case CPRIME_KW_NAMESPACE: case CPRIME_KW_REGISTER:
    case CPRIME_KW_SHORT:    case CPRIME_KW_SIGNED:   case CPRIME_KW_STATIC:
    case CPRIME_KW_STRUCT:   case CPRIME_KW_TEMPLATE: case CPRIME_KW_TYPEDEF:
    case CPRIME_KW_TYPENAME: case CPRIME_KW_UNION:    case CPRIME_KW_UNSIGNED:
    case CPRIME_KW_USING:    case CPRIME_KW_VIRTUAL:  case CPRIME_KW_VOID:
    case CPRIME_KW_VOLATILE: case CPRIME_KW_WCHAR_T:
      return 1;
    default:
      return 0;
  }
}

static int cprime_is_stmt_kw(u32 id) {
  switch (id) {
    case CPRIME_KW_IF:       case CPRIME_KW_ELSE:     case CPRIME_KW_FOR:
    case CPRIME_KW_WHILE:    case CPRIME_KW_DO:       case CPRIME_KW_SWITCH:
    case CPRIME_KW_CASE:     case CPRIME_KW_DEFAULT:  case CPRIME_KW_BREAK:
    case CPRIME_KW_CONTINUE: case CPRIME_KW_RETURN:   case CPRIME_KW_GOTO:
    case CPRIME_KW_TRY:      case CPRIME_KW_CATCH:    case CPRIME_KW_THROW:
      return 1;
    default:
      return 0;
  }
}

static int cprime_tok_open(u32 id) {
  return id == CPRIME_PP_LPAREN || id == CPRIME_PP_LBRACKET || id == CPRIME_PP_LBRACE;
}

static int cprime_tok_close(u32 id) {
  return id == CPRIME_PP_RPAREN || id == CPRIME_PP_RBRACKET || id == CPRIME_PP_RBRACE;
}

// An expression: consume to the end of the expression at this nesting depth.
// Phase 2 emits as it parses, at this same point.
//
// The walk always consumes at least one token.  It did not, and that was a
// *hang*: `Arr<int, 3> g_arr = {1,2,3};` starts with an identifier, so this is
// reached at `Arr`, and the comma inside the template-argument list is a
// top-level comma here (this walk does not treat `<...>` as nesting), so the
// walk returned with the cursor still on the comma - and the statement loop
// called it again, and again.  A construct the phase-0 loop does not understand
// may be counted wrongly; it may not stop time.
static void cprime_expr(CprimeUnit* u) {
  u->exprs++;
  int depth = 0;
  int first = 1;
  while (u->at < u->ntoks) {
    const CprimeTok* t = &u->toks[u->at];
    if (t->kind == CPRIME_TK_END) return;
    if (t->kind == CPRIME_TK_PUNCT) {
      if (cprime_tok_open(t->id)) { depth++; u->at++; first = 0; continue; }
      if (cprime_tok_close(t->id)) {
        if (depth == 0) {
          if (first) u->at++;
          return;
        }
        depth--;
        u->at++;
        first = 0;
        continue;
      }
      if (depth == 0 && (t->id == CPRIME_PP_SEMI || t->id == CPRIME_PP_COMMA)) {
        if (first) u->at++;
        return;
      }
    }
    u->at++;
    first = 0;
  }
}

// Consume a balanced brace group, counting it as one block.
static void cprime_block(CprimeUnit* u) {
  int depth = 0;
  u->blocks++;
  while (u->at < u->ntoks) {
    const CprimeTok* t = &u->toks[u->at];
    if (t->kind == CPRIME_TK_END) return;
    if (t->kind == CPRIME_TK_PUNCT && t->id == CPRIME_PP_LBRACE) depth++;
    if (t->kind == CPRIME_TK_PUNCT && t->id == CPRIME_PP_RBRACE) {
      depth--;
      u->at++;
      if (depth <= 0) return;
      continue;
    }
    u->at++;
  }
}

// Consume a construct up to its terminating ';' or balanced block.
static void cprime_skip_construct(CprimeUnit* u) {
  while (u->at < u->ntoks) {
    const CprimeTok* t = &u->toks[u->at];
    if (t->kind == CPRIME_TK_END) return;
    if (t->kind == CPRIME_TK_PUNCT) {
      if (t->id == CPRIME_PP_LBRACE) { cprime_block(u); continue; }
      if (t->id == CPRIME_PP_SEMI) { u->at++; return; }
      if (t->id == CPRIME_PP_RBRACE) return;
    }
    u->at++;
  }
}

// The loop.  One pass, no AST: what the parser sees once, it classifies once.
static void cprime_stmt(CprimeUnit* u) {
  while (u->at < u->ntoks) {
    const CprimeTok* t = &u->toks[u->at];
    switch (t->kind) {
      case CPRIME_TK_END:
        return;

      case CPRIME_TK_KEYWORD:
        if (cprime_is_decl_kw(t->id)) {
          u->decls++;
          cprime_skip_construct(u);
          continue;
        }
        if (cprime_is_stmt_kw(t->id)) {
          u->stmts++;
          u->at++;
          continue;
        }
        cprime_expr(u);
        u->stmts++;
        continue;

      case CPRIME_TK_PUNCT:
        if (t->id == CPRIME_PP_HASH && (t->flags & CPRIME_TOK_BOL)) {
          // Phase 1 hands these to the preprocessor, which consumes the whole
          // directive; here the loop only counts them.
          u->directives++;
          u->at++;
          continue;
        }
        if (t->id == CPRIME_PP_SEMI) { u->stmts++; u->at++; continue; }
        if (t->id == CPRIME_PP_LBRACE) { cprime_block(u); continue; }
        if (t->id == CPRIME_PP_RBRACE) { u->at++; continue; }
        cprime_expr(u);
        u->stmts++;
        continue;

      default:
        cprime_expr(u);
        u->stmts++;
        continue;
    }
  }
}
