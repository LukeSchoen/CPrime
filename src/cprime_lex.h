// cprime - the lexer.
//
// This is the leaf of the hot path (architecture.md, section 1): it turns bytes
// into tokens, and it is the only place translation phases 1 to 3 live.  Phase 1
// carries the whole C++17 token set - punctuators with maximal munch, the
// keyword case table, pp-numbers, raw strings, encoding prefixes, user-defined
// suffixes, and line splicing.
//
// Two decisions are worth naming, because the rest of the compiler depends on
// them:
//
//   - Splices are handled while scanning rather than by rewriting the file
//     first.  A token whose spelling a splice crossed is rebuilt once, into the
//     arena, and marked CPRIME_TOK_SPLICED; a token that no splice touched stays a
//     slice of the source and costs nothing.
//   - A header-name is not part of the token stream.  Only the preprocessor can
//     ask for one, at the point where it has just seen #include, so the scanner
//     for it is a function the preprocessor calls rather than a lexer mode.

struct CprimeLexError {
  int  set;
  cstr code;
  u32  line;
  u32  col;
  cstr msg;
};

// The lexer's token sink.  A *flat* sink is one caller-provided array - the
// paste and `-D` paths, which want a handful of tokens.  A *chained* sink takes
// 256 KiB blocks from the arena as it fills, and the preprocessor uses it to
// build its node list: the node block used to be sized at one node per source
// *byte*, so `src` (556 KB) committed 31 MB of node for the 11 MB of tokens it
// actually produced, and a comment-heavy header pays 56 bytes of node per byte
// of prose.  The nodes are linked anyway (`PpTok.next`), so a chain of blocks
// costs nothing the one array did not already cost - it just stops the
// commitment at what was used instead of what the worst case would need.
enum { CPRIME_LEX_BLOCK_SLOTS = 4096 };

struct CprimeLexBlk {
  CprimeLexBlk* next;
  u64       used;      // slots filled in this block
};

struct CprimeLexSink {
  u64        stride;       // bytes between slots
  u8*        slots;        // the block being filled
  u64        cap;          // slots in it
  u64        used;         // slots filled in it
  CprimeTok*     wr;           // the next slot: the fast path writes through this,
                           // so a token is one load and the stores, not a call
                           // with eight arguments
  int        chained;      // 0: one flat array; 1: take a block when full
  u64        block_slots;
  CprimeArena*   arena;
  CprimeLexBlk*  head;
  CprimeLexBlk*  tail;
  int        failed;
};

static void cprime_lex_flat(CprimeLexSink* k, CprimeTok* out, u64 cap, u64 stride) {
  k->stride = stride ? stride : sizeof(CprimeTok);
  k->slots = (u8*)out;
  k->cap = cap;
  k->used = 0;
  k->wr = out;
  k->chained = 0;
  k->block_slots = 0;
  k->arena = 0;
  k->head = 0;
  k->tail = 0;
  k->failed = 0;
}

static int cprime_lex_block(CprimeLexSink* k) {
  u64 bytes = sizeof(CprimeLexBlk) + k->block_slots * k->stride;
  u8* mem = (u8*)cprime_alloc(k->arena, bytes, 8);
  if (!mem) return 0;
  CprimeLexBlk* b = (CprimeLexBlk*)mem;
  b->next = 0;
  b->used = 0;
  if (k->tail) k->tail->next = b; else k->head = b;
  k->tail = b;
  k->slots = mem + sizeof(CprimeLexBlk);
  k->cap = k->block_slots;
  k->used = 0;
  k->wr = (CprimeTok*)k->slots;
  return 1;
}

static int cprime_lex_chained(CprimeLexSink* k, CprimeArena* arena, u64 stride, u64 slots) {
  k->stride = stride ? stride : sizeof(CprimeTok);
  k->slots = 0;
  k->cap = 0;
  k->used = 0;
  k->wr = 0;
  k->chained = 1;
  k->block_slots = slots ? slots : CPRIME_LEX_BLOCK_SLOTS;
  k->arena = arena;
  k->head = 0;
  k->tail = 0;
  k->failed = 0;
  return cprime_lex_block(k);
}

// The one call a token makes is avoided: `cprime_lex_emit` takes the fast path
// (a bounds test and an index) in place and only a full block reaches this.
// The block being left is frozen here, so the per-token path never has to write
// through `tail`; the last block is frozen by the caller when the lex ends.
static int cprime_lex_grow(CprimeLexSink* k) {
  if (!k->chained) return 0;
  if (k->tail) k->tail->used = k->used;
  return cprime_lex_block(k);
}

static void cprime_lex_finish(CprimeLexSink* k) {
  if (k->tail) k->tail->used = k->used;
}

struct CprimeLexer {
  const char* s;
  u64         n;
  u64         i;
  u32         line;
  u64         line_start; // the byte that begins the current line: the column of
                          // a token is `start - line_start + 1`, so advancing over
                          // a byte costs nothing but the byte.  A per-byte column
                          // counter was an add per byte of every whitespace run,
                          // comment and token in the unit.
  int         bol;        // the next token begins a logical line
  u64         last_end;   // the byte just past the previous token
  CprimeArena*    arena;
  CprimeLexSink*  sink;       // where a token goes: a flat array, or the chained
                          // node blocks the preprocessor links into its list
  u64         count;
  int         overflow;
  int         spliced;    // a backslash-newline was removed while scanning this
                          // token, so its spelling is not the bytes as written
  int         asm_mode;   // GAS `#` comments, except on directive lines
  int         asm_directive_line;
  CprimeLexError* err;
};

static void cprime_lex_init(CprimeLexer* L, const char* s, u64 n, CprimeLexSink* sink,
                        CprimeArena* arena, CprimeLexError* err) {
  L->s = s;
  L->n = n;
  L->i = 0;
  // A UTF-8 byte-order mark is an encoding signature, not a source character.
  // Leaving it as an OTHER token made the first `#` non-BOL and hid the first
  // include guard from the directive pass.
  if (n >= 3 && (u8)s[0] == 0xEF && (u8)s[1] == 0xBB && (u8)s[2] == 0xBF) {
    L->i = 3;
  }
  L->line = 1;
  L->line_start = L->i;
  L->bol = 1;
  L->last_end = L->i;
  L->arena = arena;
  L->sink = sink;
  L->count = 0;
  L->overflow = 0;
  L->spliced = 0;
  L->asm_mode = 0;
  L->asm_directive_line = 0;
  L->err = err;
  err->set = 0;
  err->code = "";
  err->line = 0;
  err->col = 0;
  err->msg = "";
}

static void cprime_lex_fail(CprimeLexer* L, cstr code, cstr msg, u32 line, u32 col) {
  if (L->err->set) return;
  L->err->set = 1;
  L->err->code = code;
  L->err->msg = msg;
  L->err->line = line;
  L->err->col = col;
}

static void cprime_lex_adv_slow(CprimeLexer* L) {
  char c = L->s[L->i++];
  if (c == '\r') {
    if (L->i < L->n && L->s[L->i] == '\n') L->i++;
    L->line++;
    L->line_start = L->i;
    L->bol = 1;
    L->asm_directive_line = 0;
  } else if (c == '\n') {
    L->line++;
    L->line_start = L->i;
    L->bol = 1;
    L->asm_directive_line = 0;
  }
}

// The common step is one byte that is not a line end, so it is taken in place:
// a call, a prologue and an epilogue per character of every literal, comment and
// punctuator is what the shipped compiler pays for a helper this small (it does
// not inline).  Only '\r' and '\n' reach the function.
#define cprime_lex_adv(L) \
  ((void)(((L)->i < (L)->n && (L)->s[(L)->i] != '\r' \
           && (L)->s[(L)->i] != '\n') \
          ? (void)((L)->i++) : cprime_lex_adv_slow(L)))

// Translation phase 2.  A backslash-newline is deleted before the line is
// tokenised, so it is invisible to every scan below; only the end-of-line rule
// for `bol` needs the line to survive, and that is what the saved flag is for.
// A backslash is rare, so the test is an expression and the work is a function.
static void cprime_lex_splice_slow(CprimeLexer* L) {
  while (L->i + 1 < L->n && L->s[L->i] == '\\'
         && (L->s[L->i + 1] == '\n' || L->s[L->i + 1] == '\r')) {
    L->spliced = 1;
    int bol = L->bol;
    cprime_lex_adv(L);
    cprime_lex_adv(L);
    L->bol = bol;
  }
}

#define cprime_lex_splice(L) \
  ((void)(((L)->i + 1 < (L)->n && (L)->s[(L)->i] == '\\' \
           && ((L)->s[(L)->i + 1] == '\n' || (L)->s[(L)->i + 1] == '\r')) \
          ? (cprime_lex_splice_slow(L), 0) : 0))

static char cprime_lex_cur(CprimeLexer* L) {
  // A backslash is the only reason to look for a splice, and it is rare: asking
  // first keeps a call out of the scan of every ordinary character.
  if (L->i < L->n && L->s[L->i] == '\\') cprime_lex_splice(L);
  return L->i < L->n ? L->s[L->i] : 0;
}

static void cprime_lex_take(CprimeLexer* L) {
  if (L->i < L->n && L->s[L->i] == '\\') cprime_lex_splice(L);
  if (L->i < L->n) cprime_lex_adv(L);
}

// The byte after the current one, with splices skipped on both sides and the
// position restored: looking ahead must not consume.
static char cprime_lex_peek_next(CprimeLexer* L) {
  u64 i = L->i;
  u32 line = L->line;
  u64 line_start = L->line_start;
  int bol = L->bol;
  if (L->i < L->n && L->s[L->i] == '\\') cprime_lex_splice(L);
  if (L->i < L->n) cprime_lex_adv(L);
  if (L->i < L->n && L->s[L->i] == '\\') cprime_lex_splice(L);
  char c = L->i < L->n ? L->s[L->i] : 0;
  L->i = i;
  L->line = line;
  L->line_start = line_start;
  L->bol = bol;
  return c;
}

static int cprime_lex_hex_digit(char c) {
  return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')
         || (c >= 'A' && c <= 'F');
}

// Length of a universal-character-name at `i`, or 0.  Identifier and
// preprocessing-number scanning both consume these in phase 3; treating the
// backslash as an ordinary punctuator split `\u03B1` from its surrounding
// spelling and made a numeric pp-number expose `.R"` as a raw string prefix.
static u64 cprime_lex_ucn_len(const char* s, u64 n, u64 i) {
  if (i + 6 > n || s[i] != '\\' || s[i + 1] != 'u') {
    if (i + 10 > n || s[i] != '\\' || s[i + 1] != 'U') return 0;
    for (u64 k = 2; k < 10; k++) if (!cprime_lex_hex_digit(s[i + k])) return 0;
    return 10;
  }
  for (u64 k = 2; k < 6; k++) if (!cprime_lex_hex_digit(s[i + k])) return 0;
  return 6;
}

// The character predicates are asked once per byte of every identifier and
// number, so they are expressions, not calls.  Every call site passes a char
// expression with no side effect (a local, or a byte of the input), so
// evaluating the argument more than once is free.
#define cprime_lex_digit(c) ((c) >= '0' && (c) <= '9')
#define cprime_lex_ident_start(c) \
  (((c) >= 'a' && (c) <= 'z') || ((c) >= 'A' && (c) <= 'Z') \
   || (c) == '_' || (c) == '$')
#define cprime_lex_ident_body(c) (cprime_lex_ident_start(c) || cprime_lex_digit(c))

static int cprime_slice_has_splice(const char* s, u64 n) {
  for (u64 i = 0; i + 1 < n; i++) {
    if (s[i] == '\\' && (s[i + 1] == '\n' || s[i + 1] == '\r')) return 1;
  }
  return 0;
}

static void cprime_lex_emit_slow(CprimeLexer* L, u32 kind, u32 id, u64 start, u64 len,
                             u32 line, u32 col, u32 flags) {
  const char* text = L->s + start;

  // A spelling a splice crossed is rebuilt once, here, and never again.  The
  // scanner already knows whether one was: it sets `spliced` when it removes a
  // backslash-newline, so there is no second pass over the token's bytes to look
  // for one.  A backslash that is not a splice cannot be inside a token at all,
  // because the scanners stop there.
  if (L->spliced) {
    L->spliced = 0;
    char* copy = (char*)cprime_alloc(L->arena, len + 1, 1);
    if (copy) {
      u64 k = 0;
      u64 prefix_end = 0;
      if (kind == CPRIME_TK_STRING && (flags & CPRIME_TOK_RAW)) {
        // Splices in an encoding/raw prefix are removed, but a raw string's
        // contents preserve every byte.  The first quote ends the prefix.
        while (prefix_end < len && text[prefix_end] != '"') prefix_end++;
        if (prefix_end < len) prefix_end++;
      }
      for (u64 j = 0; j < len; j++) {
        if ((!prefix_end || j < prefix_end) && text[j] == '\\' && j + 1 < len
            && (text[j + 1] == '\n' || text[j + 1] == '\r')) {
          j++;
          if (text[j] == '\r' && j + 1 < len && text[j + 1] == '\n') j++;
          continue;
        }
        copy[k++] = text[j];
      }
      copy[k] = 0;
      text = copy;
      len = k;
      flags |= CPRIME_TOK_SPLICED;
    }
  }

  CprimeLexSink* k = L->sink;
  if (k->used >= k->cap && !cprime_lex_grow(k)) { L->overflow = 1; return; }
  CprimeTok* t = k->wr;
  k->used++;
  k->wr = (CprimeTok*)((u8*)t + k->stride);
  L->count++;
  t->text = text;
  t->len = (u32)len;
  t->kind = kind;
  t->id = id;
  t->flags = flags;
  t->line = line;
  t->col = col;
  t->file = 0;
  L->last_end = L->i;
}

// The common token - no splice crossed it, the sink has room - goes down in
// place, and the eight stores go through one local copy of the write pointer.
// A first attempt wrote `(L)->sink->wr->field` for each field, which is three
// loads apiece and made the flat unit 2% *slower*; the function it replaces was
// the most-called one in the compiler (G7.1: 86 per-mille of the flat unit)
// with eight arguments, a prologue and an epilogue.  A splice, a full block or
// a failed sink still takes the function.  The parameters are named to avoid the
// fields they write - a parameter named `id` would rewrite the `.id` it writes.
//
// The sink itself is a local (`cprime_lex_sink_`) rather than `(L)->sink`: the
// shipped compiler does not keep a loaded pointer across a macro's statements,
// so every `(L)->sink->field` was two loads.  A local makes it one, and the
// emit path is the one piece of the lexer that runs for every token there is.
#define cprime_lex_emit(L, k, i2, st, ln, li, co, fl) do { \
    if (!(L)->spliced && cprime_lex_sink_->used < cprime_lex_sink_->cap) { \
      CprimeTok* wr_ = cprime_lex_sink_->wr; \
      wr_->text = (L)->s + (st); \
      wr_->len = (u32)(ln); \
      wr_->kind = (k); \
      wr_->id = (i2); \
      wr_->flags = (fl); \
      wr_->line = (li); \
      wr_->col = (u16)(co); \
      wr_->file = 0; \
      cprime_lex_sink_->used++; \
      (L)->count++; \
      cprime_lex_sink_->wr = (CprimeTok*)((u8*)wr_ + cprime_lex_sink_->stride); \
      (L)->last_end = (L)->i; \
    } else { \
      cprime_lex_emit_slow((L), (k), (i2), (st), (ln), (li), (co), (fl)); \
    } \
  } while (0)

// --- literals --------------------------------------------------------------

// A literal may carry an encoding prefix (L, u, U, u8), a raw marker (R), or
// both.  *pre is the prefix length; *raw says how the closing quote is found.
static void cprime_lex_prefix_splice(const char* s, u64* at, u64 n) {
  while (*at + 1 < n && s[*at] == '\\'
         && (s[*at + 1] == '\n' || s[*at + 1] == '\r')) {
    if (s[*at + 1] == '\r' && *at + 2 < n && s[*at + 2] == '\n') *at += 3;
    else *at += 2;
  }
}

static int cprime_lex_literal_at(const char* s, u64 i, u64 n, u64* pre, int* raw) {
  u64 j = i;
  *raw = 0;
  cprime_lex_prefix_splice(s, &j, n);
  if (j < n && (s[j] == 'L' || s[j] == 'u' || s[j] == 'U')) {
    int is_u = s[j] == 'u';
    j++;
    cprime_lex_prefix_splice(s, &j, n);
    if (is_u && j < n && s[j] == '8') {
      j++;
      cprime_lex_prefix_splice(s, &j, n);
    }
  }
  if (j < n && s[j] == 'R') {
    j++;
    *raw = 1;
    cprime_lex_prefix_splice(s, &j, n);
  }
  if (j < n && s[j] == '"') { *pre = j - i; return 1; }
  if (j < n && s[j] == '\'' && !*raw) { *pre = j - i; return 1; }
  return 0;
}

// A raw string's body is the one place the lexer does not splice: the contents
// are the bytes as written, from after the opening delimiter to the matching
// close.  Returns the offset just past the closing quote, or 0 if there is none
// - an unterminated raw string is a diagnostic, not a token that runs to EOF.
static u64 cprime_lex_raw_end(CprimeLexer* L, u64 after_quote) {
  u64 d0 = after_quote;
  u64 d1 = d0;
  while (d1 < L->n && L->s[d1] != '(' && L->s[d1] != '"') d1++;
  if (d1 >= L->n || L->s[d1] != '(') return 0;
  u64 dlen = d1 - d0;
  u64 k = d1 + 1;
  while (k < L->n) {
    if (L->s[k] == ')' && k + 1 + dlen < L->n
        && cprime_eq_n(L->s + k + 1, L->s + d0, dlen)
        && L->s[k + 1 + dlen] == '"') {
      return k + 1 + dlen + 1;
    }
    k++;
  }
  return 0;
}

// A user-defined suffix (P0611R1's token shape): an identifier immediately
// after the literal, with no intervening space.
static void cprime_lex_take_suffix(CprimeLexer* L, u32* flags) {
  char c = cprime_lex_cur(L);
  if (!cprime_lex_ident_start(c)) return;
  *flags |= CPRIME_TOK_SUFFIX;
  while (cprime_lex_ident_body(c)) { cprime_lex_take(L); c = cprime_lex_cur(L); }
}

static void cprime_lex_literal(CprimeLexer* L, u64 start, u32 line, u32 col,
                           u32 in_flags) {
  CprimeLexSink* cprime_lex_sink_ = L->sink;
  u64 pre = 0;
  int raw = 0;
  cprime_lex_literal_at(L->s, L->i, L->n, &pre, &raw);
  if (pre && cprime_slice_has_splice(L->s + L->i, pre + 1)) L->spliced = 1;
  u32 flags = in_flags | (pre ? CPRIME_TOK_PREFIX : 0);
  char quote = L->s[L->i + pre];

  if (raw) {
    flags |= CPRIME_TOK_RAW;
    u64 after_prefix_quote = start + pre + 1;
    while (L->i < after_prefix_quote) cprime_lex_adv(L);
    u64 end = cprime_lex_raw_end(L, L->i);
    if (!end) {
      cprime_lex_fail(L, "CPRIME0005", "unterminated raw string literal", line, col);
      return;
    }
    while (L->i < end) cprime_lex_adv(L);
    cprime_lex_take_suffix(L, &flags);
    cprime_lex_emit(L, CPRIME_TK_STRING, 0, start, L->i - start, line, col, flags);
    return;
  }

  u64 quote_at = start + pre;
  while (L->i < quote_at) cprime_lex_adv(L);
  cprime_lex_adv(L);   // the opening quote
  int closed = 0;
  for (;;) {
    char c = cprime_lex_cur(L);
    if (!c) break;
    if (c == quote) { cprime_lex_take(L); closed = 1; break; }
    if (c == '\n' || c == '\r') break;
    if (c == '\\') { cprime_lex_take(L); cprime_lex_take(L); continue; }
    cprime_lex_take(L);
  }
  if (!closed) {
    cprime_lex_fail(L, "CPRIME0006", quote == '"'
                 ? "unterminated string literal" : "unterminated character literal",
                 line, col);
    return;
  }
  cprime_lex_take_suffix(L, &flags);
  cprime_lex_emit(L, quote == '"' ? CPRIME_TK_STRING : CPRIME_TK_CHAR, 0,
              start, L->i - start, line, col, flags);
}

// --- header-names ----------------------------------------------------------

// Header-names exist only where the preprocessor asks for one, so this is a
// function the preprocessor calls, not a lexer mode: if the text at `i` is a
// quoted or angled header-name, it returns its length, else 0.
static u32 cprime_scan_header_name(const char* s, u64 n, u64 i) {
  if (i >= n) return 0;
  char open = s[i];
  char close = open == '"' ? '"' : (open == '<' ? '>' : 0);
  if (!close) return 0;
  u64 j = i + 1;
  while (j < n && s[j] != close && s[j] != '\n') j++;
  if (j >= n || s[j] != close) return 0;
  return (u32)(j - i + 1);
}

// --- the leaf --------------------------------------------------------------

// In GAS assembly, `#` starts a line comment unless the line is a real
// preprocessing directive.  Keep `#`/`##` available on directive lines (for
// stringification and paste), and skip every other `#...` run before C token
// rules can reject an apostrophe or quote inside an assembly comment.
static int cprime_lex_asm_hash(CprimeLexer* L) {
  if (L->asm_directive_line) return 1;
  u64 skip = L->i + 1;
  if (!L->bol) {
    while (skip < L->n && L->s[skip] != '\n' && L->s[skip] != '\r') skip++;
    L->i = skip;
    return 0;
  }
  while (skip < L->n && (L->s[skip] == ' ' || L->s[skip] == '\t')) skip++;
  u64 start = skip;
  while (skip < L->n &&
         ((L->s[skip] >= 'a' && L->s[skip] <= 'z') ||
          (L->s[skip] >= 'A' && L->s[skip] <= 'Z') ||
          (L->s[skip] >= '0' && L->s[skip] <= '9') ||
          L->s[skip] == '_')) skip++;
  u64 len = skip - start;
  static const cstr directives[] = {
    "define", "undef", "include", "include_next", "if", "ifdef", "ifndef",
    "elif", "else", "endif", "line", "pragma", "error", "warning"
  };
  for (u32 i = 0; i < sizeof(directives) / sizeof(directives[0]); i++) {
    u64 dl = cprime_len(directives[i]);
    if (dl == len && cprime_eq_n(L->s + start, directives[i], dl)) {
      L->asm_directive_line = 1;
      return 1;
    }
  }
  while (skip < L->n && L->s[skip] != '\n' && L->s[skip] != '\r') skip++;
  L->i = skip;
  return 0;
}

// Whitespace, comments and splices.  Returns 0 at end of input.
static int cprime_lex_skip(CprimeLexer* L) {
  for (;;) {
    cprime_lex_splice(L);
    if (L->i >= L->n) return 0;
    char c = L->s[L->i];

    if (L->asm_mode && c == '#') {
      if (!cprime_lex_asm_hash(L)) continue;
      return 1;
    }
    if (c == ' ' || c == '\t' || c == '\v' || c == '\f') {
      // A run of blanks, advanced in one loop with no call per byte.  A splice
      // cannot start with a blank, so the run is safe to take whole and the top
      // of the loop still looks for a backslash before the next token.
      u64 i = L->i;
      while (i < L->n && (L->s[i] == ' ' || L->s[i] == '\t'
                          || L->s[i] == '\v' || L->s[i] == '\f')) i++;
      L->i = i;
      continue;
    }
    if (c == '\r' || c == '\n') {
      cprime_lex_adv(L);
      continue;
    }

    if (c == '/' && L->i + 1 < L->n && L->s[L->i + 1] == '/') {
      cprime_lex_adv(L);
      cprime_lex_adv(L);
      for (;;) {
        // A run of ordinary characters is taken whole: a comment is the one
        // place the lexer crosses many bytes that are not a token, and a step
        // per byte is a call per byte.  Only a line end and a backslash (a
        // splice) stop the run.
        u64 i = L->i;
        while (i < L->n) {
          char d = L->s[i];
          if (d == '\r' || d == '\n' || d == '\\') break;
          i++;
        }
        L->i = i;
        if (L->i >= L->n) break;
        char d = L->s[L->i];
        if (d == '\\') { cprime_lex_splice(L); if (L->i >= L->n) break; d = L->s[L->i]; }
        if (d == '\n' || d == '\r') break;
        cprime_lex_adv(L);
      }
      continue;
    }

    if (c == '/' && L->i + 1 < L->n && L->s[L->i + 1] == '*') {
      u32 line = L->line;
      u64 at = L->i;
      cprime_lex_adv(L);
      cprime_lex_adv(L);
      int closed = 0;
      for (;;) {
        // The same batching as the line comment: take the run of ordinary
        // bytes, then look at the one byte that stopped it.
        u64 i = L->i;
        while (i < L->n) {
          char d = L->s[i];
          if (d == '*' || d == '\r' || d == '\n' || d == '\\') break;
          i++;
        }
        L->i = i;
        cprime_lex_splice(L);
        if (L->i >= L->n) break;
        char d = L->s[L->i];
        if (d == '*') {
          cprime_lex_adv(L);
          cprime_lex_splice(L);
          if (L->i < L->n && L->s[L->i] == '/') { cprime_lex_adv(L); closed = 1; break; }
          continue;
        }
        cprime_lex_adv(L);
      }
      if (!closed) {
        cprime_lex_fail(L, "CPRIME0007", "unterminated comment", line,
                    (u32)(at - L->line_start + 1));
      }
      continue;
    }

    return 1;
  }
}

// The main scan.  Returns the token count; the last token is always END, so the
// loop that consumes the stream never needs a bounds check of its own.
static u64 cprime_lex(const char* s, u64 n, CprimeLexSink* sink, CprimeArena* arena,
                  CprimeLexError* err, int asm_mode) {
  CprimeLexer L;
  cprime_lex_init(&L, s, n, sink, arena, err);
  L.asm_mode = asm_mode;
  CprimeLexSink* cprime_lex_sink_ = sink;
  // The keyword and punctuator tables are indexed once per process; asking for
  // that once here keeps a flag test out of the per-token path.
  cprime_kw_index();
  cprime_punct_index();

  for (;;) {
    // The skip, in place.  Blanks and line ends are what stands between tokens
    // in real code, and `cprime_lex_skip` was a call per token (G7.1: 73 per-mille
    // of the flat unit); only a comment (a '/') or a splice (a '\') needs the
    // function, because those need the splice rule and the line counter.
    {
      u64 i = L.i;
      while (i < L.n) {
        char d = L.s[i];
        if (d == ' ' || d == '\t' || d == '\v' || d == '\f') { i++; continue; }
        if (d == '\n') {
          i++; L.line++; L.line_start = i; L.bol = 1;
          L.asm_directive_line = 0;
          continue;
        }
        if (d == '\r') {
          i++;
          if (i < L.n && L.s[i] == '\n') i++;
          L.line++; L.line_start = i; L.bol = 1;
          L.asm_directive_line = 0;
          continue;
        }
        break;
      }
      L.i = i;
    }
    if (L.i >= L.n) break;
    {
      char d0 = L.s[L.i];
      if (d0 == '#' && L.asm_mode && !cprime_lex_asm_hash(&L)) continue;
      if (d0 == '/' || d0 == '\\') {
        // The function takes splices, comments and whatever whitespace follows
        // them.  If it stops on a '/' that is a division operator it has
        // consumed nothing, so control falls through to the scan below rather
        // than looping back to this test.
        if (!cprime_lex_skip(&L)) break;
        if (L.i >= L.n) break;
      }
    }
    u64 start = L.i;
    L.spliced = 0;      // a splice before this token is not part of it
    u32 line = L.line;
    u32 col = (u32)(start - L.line_start + 1);
    char c = L.s[L.i];
    u32 flags = L.bol ? CPRIME_TOK_BOL : 0;
    // Whitespace and comments are replaced by a space, so a token that a gap
    // preceded remembers it: the preprocessed output and # stringizing both
    // need to know whether the source had a space here.
    if (start != L.last_end) flags |= CPRIME_TOK_SPACE;
    L.bol = 0;

    u64 pre = 0;
    int raw = 0;
    // A literal can only start with a quote or one of the four encoding
    // prefixes, so the call is made for those and not for every token in the
    // file.
    if ((c == '"' || c == '\'' || c == 'L' || c == 'u' || c == 'U' || c == 'R')
        && cprime_lex_literal_at(L.s, L.i, L.n, &pre, &raw)) {
      cprime_lex_literal(&L, start, line, col, flags);
      if (L.err->set) break;
      continue;
    }

    if (cprime_lex_ident_start(c)
        || (c == '\\' && cprime_lex_ucn_len(L.s, L.n, L.i))) {
      // The identifier's body, scanned in place: the predicate is spelled out
      // and the cursor moves directly, so the common token costs one pass and
      // no calls.  A backslash is the only case that needs one, because a
      // splice can join two spellings into one identifier.
      for (;;) {
        u64 i = L.i;
        while (i < L.n) {
          char d = L.s[i];
          if (!((d >= 'a' && d <= 'z') || (d >= 'A' && d <= 'Z')
                || (d >= '0' && d <= '9') || d == '_' || d == '$')) {
            u64 ul = d == '\\' ? cprime_lex_ucn_len(L.s, L.n, i) : 0;
            if (!ul) break;
            i += ul;
            continue;
          }
          i++;
        }
        L.i = i;
        if (L.i < L.n && L.s[L.i] == '\\') {
          cprime_lex_splice(&L);
          if (L.i < L.n && cprime_lex_ident_body(L.s[L.i])) continue;
        }
        break;
      }
      // The keyword table is asked only about names that could be keywords: one
      // load of `kw_first` and one length test, both in place, replace a call to
      // `cprime_keyword_id` for every identifier whose first byte no keyword starts
      // with (and every one-byte name, since the shortest keyword is two bytes).
      u32 id = 0;
      {
        u32 likey = (u32)(L.i - start);
        if (likey >= 2 && likey <= kw_maxlen && kw_first[(u8)L.s[start]])
          id = cprime_keyword_id(L.s + start, likey);
      }
      // An alternative token is a keyword to this table and a punctuator to
      // everything after it, so it is emitted as the punctuator it stands for.
      if (id) {
        u32 alt = cprime_alt_token_punct(id);
        if (alt) {
          cprime_lex_emit(&L, CPRIME_TK_PUNCT, alt, start, L.i - start, line, col, flags);
          continue;
        }
      }
      cprime_lex_emit(&L, id ? CPRIME_TK_KEYWORD : CPRIME_TK_IDENT, id, start,
                  L.i - start, line, col, flags);
      continue;
    }

    if (cprime_lex_digit(c) || (c == '.' && L.i + 1 < L.n && cprime_lex_digit(L.s[L.i + 1]))) {
      // A pp-number: digits, letters, '.', an exponent sign, and - since C++14 -
      // a digit separator.  The separator only joins the number when a digit or
      // a nondigit follows it, which is what keeps `1'000` one token and leaves
      // `a'x'` as an identifier and a character literal.
      int hex_number = start + 1 < L.n && L.s[start] == '0'
                       && (L.s[start + 1] == 'x' || L.s[start + 1] == 'X');
      int hex_exponent = 0;
      for (;;) {
        // The body is scanned in place, like the identifier's: a run of
        // pp-number characters is taken whole, and only a splice, an exponent
        // sign or a digit separator needs a step of its own.
        u64 i = L.i;
        while (i < L.n) {
          char d = L.s[i];
          if (d == '\\') {
            u64 ul = cprime_lex_ucn_len(L.s, L.n, i);
            if (ul) { i += ul; continue; }
          }
          // A user-defined literal's suffix ends before member access:
          // `5s.count()` is the literal `5s` followed by `.count`, not one
          // pp-number spanning the member name.
          if (d == '.' && i > start && !(hex_number && !hex_exponent)) {
            char prev = L.s[i - 1];
            if ((prev >= 'a' && prev <= 'z') || (prev >= 'A' && prev <= 'Z')
                || prev == '_') break;
          }
          if (!((d >= '0' && d <= '9') || (d >= 'a' && d <= 'z')
                || (d >= 'A' && d <= 'Z') || d == '_' || d == '$' || d == '.')) break;
          if (hex_number && (d == 'p' || d == 'P')) hex_exponent = 1;
          i++;
        }
        L.i = i;
        // Only a *splice* is stepped over and rescanned.  A backslash that is
        // not a splice (a universal-character-name spelling, `\u03B1`, is the
        // real case) ends the pp-number: looping on it would spin forever.
        if (L.i + 1 < L.n && L.s[L.i] == '\\'
            && (L.s[L.i + 1] == '\n' || L.s[L.i + 1] == '\r')) {
          cprime_lex_splice(&L);
          continue;
        }
        char d = L.i < L.n ? L.s[L.i] : 0;
        if (!d) break;
        if ((d == '+' || d == '-') && L.i > start) {
          char prev = L.s[L.i - 1];
          if (prev == 'e' || prev == 'E' || prev == 'p' || prev == 'P') {
            cprime_lex_take(&L);
            continue;
          }
        } else if (d == 39) {   // the digit separator, spelled by value
          char next = cprime_lex_peek_next(&L);
          int ucn_next = L.i + 1 < L.n
                         && cprime_lex_ucn_len(L.s, L.n, L.i + 1) != 0;
          if (cprime_lex_digit(next) || cprime_lex_ident_body(next) || ucn_next) {
            cprime_lex_take(&L);
            continue;
          }
        }
        break;
      }
      cprime_lex_emit(&L, CPRIME_TK_NUMBER, 0, start, L.i - start, line, col, flags);
      continue;
    }

    // Maximal munch over the punctuator table, longest spelling first, asking
    // only the rows that can start with this byte (cprime_token.h's punct index).
    u32 matched = 0;
    u64 mlen = 0;
    {
      u8 c0 = (u8)L.s[start];
      for (u32 k = pp_bucket[c0]; k < pp_bucket[c0 + 1]; k++) {
        u32 r = pp_order[k];
        u64 len = pp_len[k];
        // Every row in this bucket already starts with the byte at `start`, so a
        // one-character row *is* the match: no bytes to compare at all.  That is
        // most punctuators in real code (`=`, `+`, `;`, `(`, ...), and the byte
        // compare it used to run was a function call per token - G7.1 put
        // `cprime_lex_emit` and this scan at the top of the flat unit's profile.
        if (len == 1) {
          matched = k_punct[r].id;
          mlen = 1;
          break;
        }
        if (start + len > L.n) continue;
        int eq = 1;
        for (u64 j = 1; j < len; j++) {
          if (L.s[start + j] != k_punct[r].spelling[j]) { eq = 0; break; }
        }
        if (eq) { matched = k_punct[r].id; mlen = len; break; }
      }
    }
    // [lex.pptoken]/3: `<::` is `<` followed by `::` unless it is the
    // beginning of `<:::` or `<::>`; longest-punctuator matching must not
    // consume the `<:` digraph inside `Template<::Global>`.
    if (matched == CPRIME_PP_LBRACKET_DG && mlen == 2
        && start + 2 < L.n && L.s[start + 2] == ':'
        && (start + 3 >= L.n
            || (L.s[start + 3] != ':' && L.s[start + 3] != '>'))) {
      matched = CPRIME_PP_LT;
      mlen = 1;
    }
    if (matched) {
      // No splice can be inside a punctuator (the scan matches the table's
      // spelling byte for byte), so the cursor and the column move directly -
      // one step per character was a call per character.
      L.i += mlen;
      cprime_lex_emit(&L, CPRIME_TK_PUNCT, matched, start, mlen, line, col, flags);
      continue;
    }

    cprime_lex_adv(&L);
    cprime_lex_emit(&L, CPRIME_TK_OTHER, 0, start, 1, line, col, flags);
  }

  cprime_lex_emit(&L, CPRIME_TK_END, 0, L.n, 0, L.line,
              (u32)(L.n - L.line_start + 1), 0);
  cprime_lex_finish(L.sink);
  if (L.overflow) {
    cprime_lex_fail(&L, "CPRIME0004", "token buffer exhausted", 1, 1);
  }
  return L.count;
}
