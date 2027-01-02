// cprime - the token.
//
// A CprimeTok is a small tagged value: a kind, a location, and a contiguous slice of
// the source.  Because the spelling is a pointer and a length rather than a
// copy, capturing a token string for replay (mechanism M3) costs nothing
// (architecture.md, section 5).
//
// The keyword and punctuator tables below are the case tables the design calls
// for: a new keyword is a new row, and the loop that dispatches on it is a
// switch on one small integer, not a chain of comparisons.

typedef enum CprimeTokKind {
  CPRIME_TK_END = 0,
  CPRIME_TK_IDENT,      // an identifier or pp-identifier
  CPRIME_TK_KEYWORD,    // an identifier that is a keyword; `id` says which
  CPRIME_TK_NUMBER,     // a pp-number, kept whole
  CPRIME_TK_CHAR,
  CPRIME_TK_STRING,
  CPRIME_TK_PUNCT,      // `id` says which punctuator
  CPRIME_TK_HEADER,     // a header-name, produced only inside #include
  CPRIME_TK_OTHER,      // a character that starts no token ('@', '`', '\')
  CPRIME_TK_KIND_COUNT
} CprimeTokKind;

typedef enum CprimeTokFlags {
  CPRIME_TOK_BOL     = 1,   // first token on a logical line
  CPRIME_TOK_SPLICED = 2,   // the spelling was rebuilt because a splice crossed it
  CPRIME_TOK_RAW     = 4,   // a raw string literal
  CPRIME_TOK_PREFIX  = 8,   // the literal carried an encoding prefix
  CPRIME_TOK_SUFFIX  = 16,  // the literal carried a user-defined suffix
  CPRIME_TOK_SPACE   = 32,  // whitespace or a comment stood before this token
  CPRIME_TOK_SYSTEM  = 64   // came from a GCC system-header line marker
} CprimeTokFlags;

// The keywords.  Order here is the order of the table; the dispatcher in
// cprime_stmt() switches on these values.
typedef enum CprimeKw {
  CPRIME_KW_NONE = 0,
  CPRIME_KW_ALIGNAS, CPRIME_KW_ALIGNOF, CPRIME_KW_AND, CPRIME_KW_AND_EQ, CPRIME_KW_ASM,
  CPRIME_KW_AUTO, CPRIME_KW_BITAND, CPRIME_KW_BITOR, CPRIME_KW_BOOL, CPRIME_KW_BREAK,
  CPRIME_KW_CASE, CPRIME_KW_CATCH, CPRIME_KW_CHAR, CPRIME_KW_CHAR16_T, CPRIME_KW_CHAR32_T,
  CPRIME_KW_CLASS, CPRIME_KW_COMPL, CPRIME_KW_CONST, CPRIME_KW_CONSTEXPR, CPRIME_KW_CONST_CAST,
  CPRIME_KW_CONTINUE, CPRIME_KW_DECLTYPE, CPRIME_KW_DEFAULT, CPRIME_KW_DELETE, CPRIME_KW_DO,
  CPRIME_KW_DOUBLE, CPRIME_KW_DYNAMIC_CAST, CPRIME_KW_ELSE, CPRIME_KW_ENUM, CPRIME_KW_EXPLICIT,
  CPRIME_KW_EXPORT, CPRIME_KW_EXTERN, CPRIME_KW_FALSE, CPRIME_KW_FLOAT, CPRIME_KW_FOR,
  CPRIME_KW_FRIEND, CPRIME_KW_GOTO, CPRIME_KW_IF, CPRIME_KW_INLINE, CPRIME_KW_INT,
  CPRIME_KW_LONG, CPRIME_KW_MUTABLE, CPRIME_KW_NAMESPACE, CPRIME_KW_NEW, CPRIME_KW_NOEXCEPT,
  CPRIME_KW_NOT, CPRIME_KW_NOT_EQ, CPRIME_KW_NULLPTR, CPRIME_KW_OPERATOR, CPRIME_KW_OR,
  CPRIME_KW_OR_EQ, CPRIME_KW_PRIVATE, CPRIME_KW_PROTECTED, CPRIME_KW_PUBLIC, CPRIME_KW_REGISTER,
  CPRIME_KW_REINTERPRET_CAST, CPRIME_KW_RETURN, CPRIME_KW_SHORT, CPRIME_KW_SIGNED,
  CPRIME_KW_SIZEOF, CPRIME_KW_STATIC, CPRIME_KW_STATIC_ASSERT, CPRIME_KW_STATIC_CAST,
  CPRIME_KW_STRUCT, CPRIME_KW_SWITCH, CPRIME_KW_TEMPLATE, CPRIME_KW_THIS, CPRIME_KW_THREAD_LOCAL,
  CPRIME_KW_THROW, CPRIME_KW_TRUE, CPRIME_KW_TRY, CPRIME_KW_TYPEDEF, CPRIME_KW_TYPEID,
  CPRIME_KW_TYPENAME, CPRIME_KW_UNION, CPRIME_KW_UNSIGNED, CPRIME_KW_USING, CPRIME_KW_VIRTUAL,
  CPRIME_KW_VOID, CPRIME_KW_VOLATILE, CPRIME_KW_WCHAR_T, CPRIME_KW_WHILE, CPRIME_KW_XOR,
  CPRIME_KW_XOR_EQ
} CprimeKw;

struct CprimeKwRow {
  cstr  spelling;
  u32   id;
};

// Common first: this is a linear scan in Phase 1, and the profile will decide
// whether it becomes a switch or a perfect hash (G7.1).
static const CprimeKwRow k_keywords[] = {
  {"const", CPRIME_KW_CONST}, {"int", CPRIME_KW_INT}, {"void", CPRIME_KW_VOID},
  {"return", CPRIME_KW_RETURN}, {"if", CPRIME_KW_IF}, {"else", CPRIME_KW_ELSE},
  {"static", CPRIME_KW_STATIC}, {"struct", CPRIME_KW_STRUCT}, {"class", CPRIME_KW_CLASS},
  {"template", CPRIME_KW_TEMPLATE}, {"typename", CPRIME_KW_TYPENAME},
  {"namespace", CPRIME_KW_NAMESPACE}, {"public", CPRIME_KW_PUBLIC},
  {"private", CPRIME_KW_PRIVATE}, {"protected", CPRIME_KW_PROTECTED},
  {"for", CPRIME_KW_FOR}, {"while", CPRIME_KW_WHILE}, {"auto", CPRIME_KW_AUTO},
  {"char", CPRIME_KW_CHAR}, {"long", CPRIME_KW_LONG}, {"short", CPRIME_KW_SHORT},
  {"unsigned", CPRIME_KW_UNSIGNED}, {"signed", CPRIME_KW_SIGNED},
  {"float", CPRIME_KW_FLOAT}, {"double", CPRIME_KW_DOUBLE}, {"bool", CPRIME_KW_BOOL},
  {"using", CPRIME_KW_USING}, {"typedef", CPRIME_KW_TYPEDEF}, {"enum", CPRIME_KW_ENUM},
  {"virtual", CPRIME_KW_VIRTUAL}, {"inline", CPRIME_KW_INLINE}, {"extern", CPRIME_KW_EXTERN},
  // The GNU spellings the corpus writes: `__inline__` and `__inline` are
  // `inline`, and without the entry the declaration reader took `__inline__` for
  // the declarator's name and reported `expected ';' after a declaration`
  // (`build/s1.cpp`, `test_extern_c_static_linkage.cpp`).
  {"__inline__", CPRIME_KW_INLINE}, {"__inline", CPRIME_KW_INLINE},
  {"switch", CPRIME_KW_SWITCH}, {"case", CPRIME_KW_CASE}, {"default", CPRIME_KW_DEFAULT},
  {"break", CPRIME_KW_BREAK}, {"continue", CPRIME_KW_CONTINUE}, {"do", CPRIME_KW_DO},
  {"throw", CPRIME_KW_THROW}, {"try", CPRIME_KW_TRY}, {"catch", CPRIME_KW_CATCH},
  {"new", CPRIME_KW_NEW}, {"delete", CPRIME_KW_DELETE}, {"operator", CPRIME_KW_OPERATOR},
  {"this", CPRIME_KW_THIS}, {"nullptr", CPRIME_KW_NULLPTR}, {"true", CPRIME_KW_TRUE},
  {"false", CPRIME_KW_FALSE}, {"sizeof", CPRIME_KW_SIZEOF}, {"alignof", CPRIME_KW_ALIGNOF},
  // GCC's `__alignof__`/`__alignof` are the same operator, and spelling them as
  // the keyword is what makes `Size<__alignof__(Record)>` read at all - the row
  // asks for both spellings (test_alignof_template_argument.cpp), the way
  // `__typeof__` above is `decltype`.
  {"__alignof__", CPRIME_KW_ALIGNOF}, {"__alignof", CPRIME_KW_ALIGNOF},
  {"alignas", CPRIME_KW_ALIGNAS}, {"constexpr", CPRIME_KW_CONSTEXPR},
  {"decltype", CPRIME_KW_DECLTYPE}, {"noexcept", CPRIME_KW_NOEXCEPT},
  // GCC's `typeof`/`__typeof__` are the same *type* operator `decltype` is, and
  // spelling them as the keyword is what makes `template <class T =
  // __typeof__(1 == 1)>` and `Size<__typeof__(1.0)>` read at all - the corpus
  // asks for both spellings (`test_typeof_template_type_argument.cpp`).
  {"typeof", CPRIME_KW_DECLTYPE}, {"__typeof__", CPRIME_KW_DECLTYPE},
  {"__typeof", CPRIME_KW_DECLTYPE},
  {"static_assert", CPRIME_KW_STATIC_ASSERT}, {"static_cast", CPRIME_KW_STATIC_CAST},
  {"dynamic_cast", CPRIME_KW_DYNAMIC_CAST}, {"const_cast", CPRIME_KW_CONST_CAST},
  {"reinterpret_cast", CPRIME_KW_REINTERPRET_CAST}, {"typeid", CPRIME_KW_TYPEID},
  {"union", CPRIME_KW_UNION}, {"friend", CPRIME_KW_FRIEND}, {"mutable", CPRIME_KW_MUTABLE},
  {"register", CPRIME_KW_REGISTER}, {"volatile", CPRIME_KW_VOLATILE},
  {"explicit", CPRIME_KW_EXPLICIT}, {"export", CPRIME_KW_EXPORT},
  {"thread_local", CPRIME_KW_THREAD_LOCAL}, {"wchar_t", CPRIME_KW_WCHAR_T},
  {"char16_t", CPRIME_KW_CHAR16_T}, {"char32_t", CPRIME_KW_CHAR32_T},
  {"asm", CPRIME_KW_ASM}, {"goto", CPRIME_KW_GOTO}, {"and", CPRIME_KW_AND},
  {"and_eq", CPRIME_KW_AND_EQ}, {"or", CPRIME_KW_OR}, {"or_eq", CPRIME_KW_OR_EQ},
  {"not", CPRIME_KW_NOT}, {"not_eq", CPRIME_KW_NOT_EQ}, {"xor", CPRIME_KW_XOR},
  {"xor_eq", CPRIME_KW_XOR_EQ}, {"bitand", CPRIME_KW_BITAND}, {"bitor", CPRIME_KW_BITOR},
  {"compl", CPRIME_KW_COMPL},
  {0, 0}
};

// The punctuators, longest spelling first so that one forward walk is maximal
// munch.  The digraphs are here because the standard defines them as
// punctuators, not as a preprocessing convenience.
typedef enum CprimePunct {
  CPRIME_PP_NONE = 0,
  CPRIME_PP_LBRACE, CPRIME_PP_RBRACE, CPRIME_PP_LBRACKET, CPRIME_PP_RBRACKET, CPRIME_PP_LPAREN,
  CPRIME_PP_RPAREN, CPRIME_PP_SEMI, CPRIME_PP_COLON, CPRIME_PP_QUESTION, CPRIME_PP_SCOPE,
  CPRIME_PP_DOT, CPRIME_PP_DOTSTAR, CPRIME_PP_ARROW, CPRIME_PP_ARROWSTAR, CPRIME_PP_TILDE,
  CPRIME_PP_BANG, CPRIME_PP_PLUS, CPRIME_PP_MINUS, CPRIME_PP_STAR, CPRIME_PP_SLASH, CPRIME_PP_PERCENT,
  CPRIME_PP_CARET, CPRIME_PP_AMP, CPRIME_PP_PIPE, CPRIME_PP_ASSIGN, CPRIME_PP_PLUSEQ,
  CPRIME_PP_MINUSEQ, CPRIME_PP_STAREQ, CPRIME_PP_SLASHEQ, CPRIME_PP_PERCENTEQ, CPRIME_PP_CARETEQ,
  CPRIME_PP_AMPEQ, CPRIME_PP_PIPEEQ, CPRIME_PP_EQEQ, CPRIME_PP_NE, CPRIME_PP_LT, CPRIME_PP_GT,
  CPRIME_PP_LE, CPRIME_PP_GE, CPRIME_PP_SPACESHIP, CPRIME_PP_ANDAND, CPRIME_PP_OROR,
  CPRIME_PP_SHL, CPRIME_PP_SHR, CPRIME_PP_SHLEQ, CPRIME_PP_SHREQ, CPRIME_PP_INC, CPRIME_PP_DEC,
  CPRIME_PP_COMMA, CPRIME_PP_HASH, CPRIME_PP_HASHHASH, CPRIME_PP_ELLIPSIS,
  CPRIME_PP_LBRACE_DG, CPRIME_PP_RBRACE_DG, CPRIME_PP_LBRACKET_DG, CPRIME_PP_RBRACKET_DG,
  CPRIME_PP_HASH_DG, CPRIME_PP_HASHHASH_DG, CPRIME_PP_COUNT
} CprimePunct;

struct CprimePunctRow {
  cstr spelling;
  u32  id;
  cstr name;
};

static const CprimePunctRow k_punct[] = {
  {"%:%:", CPRIME_PP_HASHHASH_DG,  "hashhash-dg"},
  {".*",   CPRIME_PP_DOTSTAR,      "dotstar"},
  {"->*",  CPRIME_PP_ARROWSTAR,    "arrowstar"},
  {"<<=",  CPRIME_PP_SHLEQ,        "shleq"},
  {">>=",  CPRIME_PP_SHREQ,        "shreq"},
  {"...",  CPRIME_PP_ELLIPSIS,     "ellipsis"},
  {"<=>",  CPRIME_PP_SPACESHIP,    "spaceship"},
  {"::",   CPRIME_PP_SCOPE,        "scope"},
  {"->",   CPRIME_PP_ARROW,        "arrow"},
  {"++",   CPRIME_PP_INC,          "inc"},
  {"--",   CPRIME_PP_DEC,          "dec"},
  {"<<",   CPRIME_PP_SHL,          "shl"},
  {">>",   CPRIME_PP_SHR,          "shr"},
  {"<=",   CPRIME_PP_LE,           "le"},
  {">=",   CPRIME_PP_GE,           "ge"},
  {"==",   CPRIME_PP_EQEQ,         "eqeq"},
  {"!=",   CPRIME_PP_NE,           "ne"},
  {"&&",   CPRIME_PP_ANDAND,       "andand"},
  {"||",   CPRIME_PP_OROR,         "oror"},
  {"+=",   CPRIME_PP_PLUSEQ,       "pluseq"},
  {"-=",   CPRIME_PP_MINUSEQ,      "minuseq"},
  {"*=",   CPRIME_PP_STAREQ,       "stareq"},
  {"/=",   CPRIME_PP_SLASHEQ,      "slasheq"},
  {"%=",   CPRIME_PP_PERCENTEQ,    "percenteq"},
  {"^=",   CPRIME_PP_CARETEQ,      "careteq"},
  {"&=",   CPRIME_PP_AMPEQ,        "ampeq"},
  {"|=",   CPRIME_PP_PIPEEQ,       "pipee"},
  {"##",   CPRIME_PP_HASHHASH,     "hashhash"},
  {"<:",   CPRIME_PP_LBRACKET_DG,  "lbracket-dg"},
  {":>",   CPRIME_PP_RBRACKET_DG,  "rbracket-dg"},
  {"<%",   CPRIME_PP_LBRACE_DG,    "lbrace-dg"},
  {"%>",   CPRIME_PP_RBRACE_DG,    "rbrace-dg"},
  {"%:",   CPRIME_PP_HASH_DG,      "hash-dg"},
  {"{",    CPRIME_PP_LBRACE,       "lbrace"},
  {"}",    CPRIME_PP_RBRACE,       "rbrace"},
  {"[",    CPRIME_PP_LBRACKET,     "lbracket"},
  {"]",    CPRIME_PP_RBRACKET,     "rbracket"},
  {"(",    CPRIME_PP_LPAREN,       "lparen"},
  {")",    CPRIME_PP_RPAREN,       "rparen"},
  {";",    CPRIME_PP_SEMI,         "semi"},
  {":",    CPRIME_PP_COLON,        "colon"},
  {"?",    CPRIME_PP_QUESTION,     "question"},
  {".",    CPRIME_PP_DOT,          "dot"},
  {"~",    CPRIME_PP_TILDE,        "tilde"},
  {"!",    CPRIME_PP_BANG,         "bang"},
  {"+",    CPRIME_PP_PLUS,         "plus"},
  {"-",    CPRIME_PP_MINUS,        "minus"},
  {"*",    CPRIME_PP_STAR,         "star"},
  {"/",    CPRIME_PP_SLASH,        "slash"},
  {"%",    CPRIME_PP_PERCENT,      "percent"},
  {"^",    CPRIME_PP_CARET,        "caret"},
  {"&",    CPRIME_PP_AMP,          "amp"},
  {"|",    CPRIME_PP_PIPE,         "pipe"},
  {"=",    CPRIME_PP_ASSIGN,       "assign"},
  {"<",    CPRIME_PP_LT,           "lt"},
  {">",    CPRIME_PP_GT,           "gt"},
  {",",    CPRIME_PP_COMMA,        "comma"},
  {"#",    CPRIME_PP_HASH,         "hash"},
  {0, 0, 0}
};

struct CprimeTok {
  const char* text;
  u32         len;
  u32         kind;    // CprimeTokKind
  u32         id;      // CprimeKw or CprimePunct, by kind; 0 otherwise
  u32         flags;   // CprimeTokFlags
  u32         line;
  // 32 bytes, not 40.  Every token in the unit is one of these, and twice over
  // (the preprocessor's node block and its flat output array), so eight bytes
  // here is a fifth of the largest single cost the compiler pays: committed and
  // touched memory.  `col` is a column number and `file` an index into a table
  // of at most 256 files, so neither needs 32 bits; a column past 65535 wraps,
  // and a line that long is not a location anyone can use anyway.  The old
  // `hide` field was dead - the preprocessor's hide sets live on PpTok, and
  // this one was only ever written 0 - so it is gone.
  u16         col;
  u16         file;
};

static cstr cprime_tok_kind_name(u32 kind) {
  switch (kind) {
    case CPRIME_TK_END:     return "END";
    case CPRIME_TK_IDENT:   return "IDENT";
    case CPRIME_TK_KEYWORD: return "KEYWORD";
    case CPRIME_TK_NUMBER:  return "NUMBER";
    case CPRIME_TK_CHAR:    return "CHAR";
    case CPRIME_TK_STRING:  return "STRING";
    case CPRIME_TK_PUNCT:   return "PUNCT";
    case CPRIME_TK_HEADER:  return "HEADER";
    default:            return "OTHER";
  }
}

static cstr cprime_punct_name(u32 id) {
  for (u32 i = 0; k_punct[i].spelling; i++) {
    if (k_punct[i].id == id) return k_punct[i].name;
  }
  return "?";
}

static int cprime_tok_is(cstr text, u32 len, cstr s) {
  return cprime_eq_n(text, s, len) && s[len] == 0;
}

// The keyword case table: one walk, one row per keyword.
// The keyword table is asked about once per identifier, and a flat scan of it
// was **47% of the compiler's samples on the million-line preprocess unit**
// (G7.1's profile of the G1.3 workload): a million identifiers, each walking the
// whole table.  So the table is indexed by first byte once, lazily, with a
// counting sort into `kw_order`; a lookup then scans only the rows that could
// possibly match (`a` has four, not ninety).
static u16 kw_bucket[257];
static u16 kw_order[192];
static u8  kw_len[192];
static u32 kw_maxlen;
static int kw_indexed;
// Which first bytes any keyword has.  Every keyword is at least two bytes, so
// the lexer's fast path is "a one-byte name is not a keyword, and a name whose
// first byte no keyword starts with is not one either" - both answered with one
// load, before `cprime_keyword_id` is called at all.  The shipped compiler does not
// inline, so the call itself was the cost the profile named (G7.1: 124
// per-mille on the million-line preprocess unit, whose lines are single-letter
// identifiers that the call could never have matched).
static u8  kw_first[256];

static void cprime_kw_index(void) {
  if (kw_indexed) return;
  u32 n = 0;
  while (k_keywords[n].spelling) n++;
  u32 count[256];
  for (u32 c = 0; c < 256; c++) count[c] = 0;
  for (u32 c = 0; c < 256; c++) kw_first[c] = 0;
  for (u32 i = 0; i < n; i++) kw_first[(u8)k_keywords[i].spelling[0]] = 1;
  for (u32 i = 0; i < n; i++) count[(u8)k_keywords[i].spelling[0]]++;
  u32 at = 0;
  for (u32 c = 0; c < 256; c++) {
    kw_bucket[c] = (u16)at;
    at += count[c];
  }
  kw_bucket[256] = (u16)at;
  u32 fill[256];
  for (u32 c = 0; c < 256; c++) fill[c] = kw_bucket[c];
  // Stable, so two rows with one spelling keep the table's order.
  for (u32 i = 0; i < n && i < 192; i++) {
    u8 c = (u8)k_keywords[i].spelling[0];
    u32 k = fill[c]++;
    kw_order[k] = (u16)i;
    u32 l = (u32)cprime_len(k_keywords[i].spelling);
    kw_len[k] = (u8)l;
    if (l > kw_maxlen) kw_maxlen = l;
  }
  kw_indexed = 1;
}

static u32 cprime_keyword_id(cstr text, u32 len) {
  cprime_kw_index();
  // A name longer than every keyword is not one, and a candidate of a different
  // length cannot match either: the bucket scan compares no bytes at all unless
  // first byte *and* length agree.  On the million-line preprocess unit this
  // keeps the keyword lookup off the full-table comparison path.
  if (len > kw_maxlen) return CPRIME_KW_NONE;
  u8 c = (u8)text[0];
  for (u32 k = kw_bucket[c]; k < kw_bucket[c + 1]; k++) {
    if (kw_len[k] != len) continue;
    u32 i = kw_order[k];
    if (cprime_tok_is(text, len, k_keywords[i].spelling)) return k_keywords[i].id;
  }
  return CPRIME_KW_NONE;
}

// The eleven *alternative tokens* ([lex.digraph]/2): `and` is `&&`, `or` is
// `||`, `bitand` is `&`, `compl` is `~`, and the rest follow.  They are keywords
// to the lexer's table and the *punctuators* to every rule after it, so the
// substitution is made once, where the token is emitted, and no grammar rule has
// to know both spellings.  Zero means "not an alternative token".
static u32 cprime_alt_token_punct(u32 kw) {
  switch (kw) {
    case CPRIME_KW_AND:    return CPRIME_PP_ANDAND;
    case CPRIME_KW_OR:     return CPRIME_PP_OROR;
    case CPRIME_KW_NOT:    return CPRIME_PP_BANG;
    case CPRIME_KW_NOT_EQ: return CPRIME_PP_NE;
    case CPRIME_KW_BITAND: return CPRIME_PP_AMP;
    case CPRIME_KW_BITOR:  return CPRIME_PP_PIPE;
    case CPRIME_KW_XOR:    return CPRIME_PP_CARET;
    case CPRIME_KW_COMPL:  return CPRIME_PP_TILDE;
    case CPRIME_KW_AND_EQ: return CPRIME_PP_AMPEQ;
    case CPRIME_KW_OR_EQ:  return CPRIME_PP_PIPEEQ;
    case CPRIME_KW_XOR_EQ: return CPRIME_PP_CARETEQ;
    default: return 0;
  }
}

// The punctuator table, indexed by first byte for the same reason the keyword
// table is, and carrying each row's length so the scan never counts the bytes
// again.  Maximal munch used to ask every one of the fifty-six rows whether it
// matched, and to call cprime_len() on the row's spelling to find out how much to
// compare - two calls per row per punctuator token.  G7.1 on the flat corpus
// put that at cprime_len 148 per-mille and cprime_eq_n 68, both of them this loop.
// The table is ordered longest spelling first, and the counting sort is stable,
// so the first row that matches inside a bucket is still the longest one.
static u16 pp_bucket[257];
static u16 pp_order[64];
static u8  pp_len[64];
static int pp_indexed;

static void cprime_punct_index(void) {
  if (pp_indexed) return;
  u32 n = 0;
  while (k_punct[n].spelling) n++;
  u32 count[256];
  for (u32 c = 0; c < 256; c++) count[c] = 0;
  for (u32 i = 0; i < n; i++) count[(u8)k_punct[i].spelling[0]]++;
  u32 at = 0;
  for (u32 c = 0; c < 256; c++) {
    pp_bucket[c] = (u16)at;
    at += count[c];
  }
  pp_bucket[256] = (u16)at;
  u32 fill[256];
  for (u32 c = 0; c < 256; c++) fill[c] = pp_bucket[c];
  for (u32 i = 0; i < n && i < 64; i++) {
    u8 c = (u8)k_punct[i].spelling[0];
    u32 k = fill[c]++;
    pp_order[k] = (u16)i;
    pp_len[k] = (u8)cprime_len(k_punct[i].spelling);
  }
  pp_indexed = 1;
}
