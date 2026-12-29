// cprime - the loop.
//
// pm_stmt() is the one very fast function: every construct in the language
// flows through it, and it decides - on one switch over the token kind - whether
// it is looking at a declaration, a statement or an expression, and emits as it
// goes (architecture.md, section 1).
//
// Phase 1 is still the shape rather than the language: the loop classifies and
// recurses, and the counters prove it visited every construct exactly once.  The
// dispatch is already the shape it keeps - one switch on the token kind, then
// one switch on the keyword id - because those are the two tables every later
// phase adds rows to rather than branches through.

struct PmUnit {
  const PmTok* toks;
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
static int pm_is_decl_kw(u32 id) {
  switch (id) {
    case PM_KW_ALIGNAS:  case PM_KW_AUTO:     case PM_KW_BOOL:
    case PM_KW_CHAR:     case PM_KW_CHAR16_T: case PM_KW_CHAR32_T:
    case PM_KW_CLASS:    case PM_KW_CONST:    case PM_KW_CONSTEXPR:
    case PM_KW_DECLTYPE: case PM_KW_DOUBLE:   case PM_KW_ENUM:
    case PM_KW_EXTERN:   case PM_KW_FLOAT:    case PM_KW_FRIEND:
    case PM_KW_INLINE:   case PM_KW_INT:      case PM_KW_LONG:
    case PM_KW_MUTABLE:  case PM_KW_NAMESPACE: case PM_KW_REGISTER:
    case PM_KW_SHORT:    case PM_KW_SIGNED:   case PM_KW_STATIC:
    case PM_KW_STRUCT:   case PM_KW_TEMPLATE: case PM_KW_TYPEDEF:
    case PM_KW_TYPENAME: case PM_KW_UNION:    case PM_KW_UNSIGNED:
    case PM_KW_USING:    case PM_KW_VIRTUAL:  case PM_KW_VOID:
    case PM_KW_VOLATILE: case PM_KW_WCHAR_T:
      return 1;
    default:
      return 0;
  }
}

static int pm_is_stmt_kw(u32 id) {
  switch (id) {
    case PM_KW_IF:       case PM_KW_ELSE:     case PM_KW_FOR:
    case PM_KW_WHILE:    case PM_KW_DO:       case PM_KW_SWITCH:
    case PM_KW_CASE:     case PM_KW_DEFAULT:  case PM_KW_BREAK:
    case PM_KW_CONTINUE: case PM_KW_RETURN:   case PM_KW_GOTO:
    case PM_KW_TRY:      case PM_KW_CATCH:    case PM_KW_THROW:
      return 1;
    default:
      return 0;
  }
}

static int pm_tok_open(u32 id) {
  return id == PM_PP_LPAREN || id == PM_PP_LBRACKET || id == PM_PP_LBRACE;
}

static int pm_tok_close(u32 id) {
  return id == PM_PP_RPAREN || id == PM_PP_RBRACKET || id == PM_PP_RBRACE;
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
static void pm_expr(PmUnit* u) {
  u->exprs++;
  int depth = 0;
  int first = 1;
  while (u->at < u->ntoks) {
    const PmTok* t = &u->toks[u->at];
    if (t->kind == PM_TK_END) return;
    if (t->kind == PM_TK_PUNCT) {
      if (pm_tok_open(t->id)) { depth++; u->at++; first = 0; continue; }
      if (pm_tok_close(t->id)) {
        if (depth == 0) {
          if (first) u->at++;
          return;
        }
        depth--;
        u->at++;
        first = 0;
        continue;
      }
      if (depth == 0 && (t->id == PM_PP_SEMI || t->id == PM_PP_COMMA)) {
        if (first) u->at++;
        return;
      }
    }
    u->at++;
    first = 0;
  }
}

// Consume a balanced brace group, counting it as one block.
static void pm_block(PmUnit* u) {
  int depth = 0;
  u->blocks++;
  while (u->at < u->ntoks) {
    const PmTok* t = &u->toks[u->at];
    if (t->kind == PM_TK_END) return;
    if (t->kind == PM_TK_PUNCT && t->id == PM_PP_LBRACE) depth++;
    if (t->kind == PM_TK_PUNCT && t->id == PM_PP_RBRACE) {
      depth--;
      u->at++;
      if (depth <= 0) return;
      continue;
    }
    u->at++;
  }
}

// Consume a construct up to its terminating ';' or balanced block.
static void pm_skip_construct(PmUnit* u) {
  while (u->at < u->ntoks) {
    const PmTok* t = &u->toks[u->at];
    if (t->kind == PM_TK_END) return;
    if (t->kind == PM_TK_PUNCT) {
      if (t->id == PM_PP_LBRACE) { pm_block(u); continue; }
      if (t->id == PM_PP_SEMI) { u->at++; return; }
      if (t->id == PM_PP_RBRACE) return;
    }
    u->at++;
  }
}

// The loop.  One pass, no AST: what the parser sees once, it classifies once.
static void pm_stmt(PmUnit* u) {
  while (u->at < u->ntoks) {
    const PmTok* t = &u->toks[u->at];
    switch (t->kind) {
      case PM_TK_END:
        return;

      case PM_TK_KEYWORD:
        if (pm_is_decl_kw(t->id)) {
          u->decls++;
          pm_skip_construct(u);
          continue;
        }
        if (pm_is_stmt_kw(t->id)) {
          u->stmts++;
          u->at++;
          continue;
        }
        pm_expr(u);
        u->stmts++;
        continue;

      case PM_TK_PUNCT:
        if (t->id == PM_PP_HASH && (t->flags & PM_TOK_BOL)) {
          // Phase 1 hands these to the preprocessor, which consumes the whole
          // directive; here the loop only counts them.
          u->directives++;
          u->at++;
          continue;
        }
        if (t->id == PM_PP_SEMI) { u->stmts++; u->at++; continue; }
        if (t->id == PM_PP_LBRACE) { pm_block(u); continue; }
        if (t->id == PM_PP_RBRACE) { u->at++; continue; }
        pm_expr(u);
        u->stmts++;
        continue;

      default:
        pm_expr(u);
        u->stmts++;
        continue;
    }
  }
}
