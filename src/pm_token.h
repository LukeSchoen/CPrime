// cprime - the token.
//
// A PmTok is a small tagged value: a kind, a location, and a contiguous slice of
// the source.  Because the spelling is a pointer and a length rather than a
// copy, capturing a token string for replay (mechanism M3) costs nothing
// (architecture.md, section 5).
//
// The keyword and punctuator tables below are the case tables the design calls
// for: a new keyword is a new row, and the loop that dispatches on it is a
// switch on one small integer, not a chain of comparisons.

typedef enum PmTokKind {
  PM_TK_END = 0,
  PM_TK_IDENT,      // an identifier or pp-identifier
  PM_TK_KEYWORD,    // an identifier that is a keyword; `id` says which
  PM_TK_NUMBER,     // a pp-number, kept whole
  PM_TK_CHAR,
  PM_TK_STRING,
  PM_TK_PUNCT,      // `id` says which punctuator
  PM_TK_HEADER,     // a header-name, produced only inside #include
  PM_TK_OTHER,      // a character that starts no token ('@', '`', '\')
  PM_TK_KIND_COUNT
} PmTokKind;

typedef enum PmTokFlags {
  PM_TOK_BOL     = 1,   // first token on a logical line
  PM_TOK_SPLICED = 2,   // the spelling was rebuilt because a splice crossed it
  PM_TOK_RAW     = 4,   // a raw string literal
  PM_TOK_PREFIX  = 8,   // the literal carried an encoding prefix
  PM_TOK_SUFFIX  = 16,  // the literal carried a user-defined suffix
  PM_TOK_SPACE   = 32   // whitespace or a comment stood before this token
} PmTokFlags;

// The keywords.  Order here is the order of the table; the dispatcher in
// pm_stmt() switches on these values.
typedef enum PmKw {
  PM_KW_NONE = 0,
  PM_KW_ALIGNAS, PM_KW_ALIGNOF, PM_KW_AND, PM_KW_AND_EQ, PM_KW_ASM,
  PM_KW_AUTO, PM_KW_BITAND, PM_KW_BITOR, PM_KW_BOOL, PM_KW_BREAK,
  PM_KW_CASE, PM_KW_CATCH, PM_KW_CHAR, PM_KW_CHAR16_T, PM_KW_CHAR32_T,
  PM_KW_CLASS, PM_KW_COMPL, PM_KW_CONST, PM_KW_CONSTEXPR, PM_KW_CONST_CAST,
  PM_KW_CONTINUE, PM_KW_DECLTYPE, PM_KW_DEFAULT, PM_KW_DELETE, PM_KW_DO,
  PM_KW_DOUBLE, PM_KW_DYNAMIC_CAST, PM_KW_ELSE, PM_KW_ENUM, PM_KW_EXPLICIT,
  PM_KW_EXPORT, PM_KW_EXTERN, PM_KW_FALSE, PM_KW_FLOAT, PM_KW_FOR,
  PM_KW_FRIEND, PM_KW_GOTO, PM_KW_IF, PM_KW_INLINE, PM_KW_INT,
  PM_KW_LONG, PM_KW_MUTABLE, PM_KW_NAMESPACE, PM_KW_NEW, PM_KW_NOEXCEPT,
  PM_KW_NOT, PM_KW_NOT_EQ, PM_KW_NULLPTR, PM_KW_OPERATOR, PM_KW_OR,
  PM_KW_OR_EQ, PM_KW_PRIVATE, PM_KW_PROTECTED, PM_KW_PUBLIC, PM_KW_REGISTER,
  PM_KW_REINTERPRET_CAST, PM_KW_RETURN, PM_KW_SHORT, PM_KW_SIGNED,
  PM_KW_SIZEOF, PM_KW_STATIC, PM_KW_STATIC_ASSERT, PM_KW_STATIC_CAST,
  PM_KW_STRUCT, PM_KW_SWITCH, PM_KW_TEMPLATE, PM_KW_THIS, PM_KW_THREAD_LOCAL,
  PM_KW_THROW, PM_KW_TRUE, PM_KW_TRY, PM_KW_TYPEDEF, PM_KW_TYPEID,
  PM_KW_TYPENAME, PM_KW_UNION, PM_KW_UNSIGNED, PM_KW_USING, PM_KW_VIRTUAL,
  PM_KW_VOID, PM_KW_VOLATILE, PM_KW_WCHAR_T, PM_KW_WHILE, PM_KW_XOR,
  PM_KW_XOR_EQ
} PmKw;

struct PmKwRow {
  cstr  spelling;
  u32   id;
};

// Common first: this is a linear scan in Phase 1, and the profile will decide
// whether it becomes a switch or a perfect hash (G7.1).
static const PmKwRow k_keywords[] = {
  {"const", PM_KW_CONST}, {"int", PM_KW_INT}, {"void", PM_KW_VOID},
  {"return", PM_KW_RETURN}, {"if", PM_KW_IF}, {"else", PM_KW_ELSE},
  {"static", PM_KW_STATIC}, {"struct", PM_KW_STRUCT}, {"class", PM_KW_CLASS},
  {"template", PM_KW_TEMPLATE}, {"typename", PM_KW_TYPENAME},
  {"namespace", PM_KW_NAMESPACE}, {"public", PM_KW_PUBLIC},
  {"private", PM_KW_PRIVATE}, {"protected", PM_KW_PROTECTED},
  {"for", PM_KW_FOR}, {"while", PM_KW_WHILE}, {"auto", PM_KW_AUTO},
  {"char", PM_KW_CHAR}, {"long", PM_KW_LONG}, {"short", PM_KW_SHORT},
  {"unsigned", PM_KW_UNSIGNED}, {"signed", PM_KW_SIGNED},
  {"float", PM_KW_FLOAT}, {"double", PM_KW_DOUBLE}, {"bool", PM_KW_BOOL},
  {"using", PM_KW_USING}, {"typedef", PM_KW_TYPEDEF}, {"enum", PM_KW_ENUM},
  {"virtual", PM_KW_VIRTUAL}, {"inline", PM_KW_INLINE}, {"extern", PM_KW_EXTERN},
  // The GNU spellings the corpus writes: `__inline__` and `__inline` are
  // `inline`, and without the entry the declaration reader took `__inline__` for
  // the declarator's name and reported `expected ';' after a declaration`
  // (`build/s1.cpp`, `test_extern_c_static_linkage.cpp`).
  {"__inline__", PM_KW_INLINE}, {"__inline", PM_KW_INLINE},
  {"switch", PM_KW_SWITCH}, {"case", PM_KW_CASE}, {"default", PM_KW_DEFAULT},
  {"break", PM_KW_BREAK}, {"continue", PM_KW_CONTINUE}, {"do", PM_KW_DO},
  {"throw", PM_KW_THROW}, {"try", PM_KW_TRY}, {"catch", PM_KW_CATCH},
  {"new", PM_KW_NEW}, {"delete", PM_KW_DELETE}, {"operator", PM_KW_OPERATOR},
  {"this", PM_KW_THIS}, {"nullptr", PM_KW_NULLPTR}, {"true", PM_KW_TRUE},
  {"false", PM_KW_FALSE}, {"sizeof", PM_KW_SIZEOF}, {"alignof", PM_KW_ALIGNOF},
  // GCC's `__alignof__`/`__alignof` are the same operator, and spelling them as
  // the keyword is what makes `Size<__alignof__(Record)>` read at all - the row
  // asks for both spellings (test_alignof_template_argument.cpp), the way
  // `__typeof__` above is `decltype`.
  {"__alignof__", PM_KW_ALIGNOF}, {"__alignof", PM_KW_ALIGNOF},
  {"alignas", PM_KW_ALIGNAS}, {"constexpr", PM_KW_CONSTEXPR},
  {"decltype", PM_KW_DECLTYPE}, {"noexcept", PM_KW_NOEXCEPT},
  // GCC's `typeof`/`__typeof__` are the same *type* operator `decltype` is, and
  // spelling them as the keyword is what makes `template <class T =
  // __typeof__(1 == 1)>` and `Size<__typeof__(1.0)>` read at all - the corpus
  // asks for both spellings (`test_typeof_template_type_argument.cpp`).
  {"typeof", PM_KW_DECLTYPE}, {"__typeof__", PM_KW_DECLTYPE},
  {"__typeof", PM_KW_DECLTYPE},
  {"static_assert", PM_KW_STATIC_ASSERT}, {"static_cast", PM_KW_STATIC_CAST},
  {"dynamic_cast", PM_KW_DYNAMIC_CAST}, {"const_cast", PM_KW_CONST_CAST},
  {"reinterpret_cast", PM_KW_REINTERPRET_CAST}, {"typeid", PM_KW_TYPEID},
  {"union", PM_KW_UNION}, {"friend", PM_KW_FRIEND}, {"mutable", PM_KW_MUTABLE},
  {"register", PM_KW_REGISTER}, {"volatile", PM_KW_VOLATILE},
  {"explicit", PM_KW_EXPLICIT}, {"export", PM_KW_EXPORT},
  {"thread_local", PM_KW_THREAD_LOCAL}, {"wchar_t", PM_KW_WCHAR_T},
  {"char16_t", PM_KW_CHAR16_T}, {"char32_t", PM_KW_CHAR32_T},
  {"asm", PM_KW_ASM}, {"goto", PM_KW_GOTO}, {"and", PM_KW_AND},
  {"and_eq", PM_KW_AND_EQ}, {"or", PM_KW_OR}, {"or_eq", PM_KW_OR_EQ},
  {"not", PM_KW_NOT}, {"not_eq", PM_KW_NOT_EQ}, {"xor", PM_KW_XOR},
  {"xor_eq", PM_KW_XOR_EQ}, {"bitand", PM_KW_BITAND}, {"bitor", PM_KW_BITOR},
  {"compl", PM_KW_COMPL},
  {0, 0}
};

// The punctuators, longest spelling first so that one forward walk is maximal
// munch.  The digraphs are here because the standard defines them as
// punctuators, not as a preprocessing convenience.
typedef enum PmPunct {
  PM_PP_NONE = 0,
  PM_PP_LBRACE, PM_PP_RBRACE, PM_PP_LBRACKET, PM_PP_RBRACKET, PM_PP_LPAREN,
  PM_PP_RPAREN, PM_PP_SEMI, PM_PP_COLON, PM_PP_QUESTION, PM_PP_SCOPE,
  PM_PP_DOT, PM_PP_DOTSTAR, PM_PP_ARROW, PM_PP_ARROWSTAR, PM_PP_TILDE,
  PM_PP_BANG, PM_PP_PLUS, PM_PP_MINUS, PM_PP_STAR, PM_PP_SLASH, PM_PP_PERCENT,
  PM_PP_CARET, PM_PP_AMP, PM_PP_PIPE, PM_PP_ASSIGN, PM_PP_PLUSEQ,
  PM_PP_MINUSEQ, PM_PP_STAREQ, PM_PP_SLASHEQ, PM_PP_PERCENTEQ, PM_PP_CARETEQ,
  PM_PP_AMPEQ, PM_PP_PIPEEQ, PM_PP_EQEQ, PM_PP_NE, PM_PP_LT, PM_PP_GT,
  PM_PP_LE, PM_PP_GE, PM_PP_SPACESHIP, PM_PP_ANDAND, PM_PP_OROR,
  PM_PP_SHL, PM_PP_SHR, PM_PP_SHLEQ, PM_PP_SHREQ, PM_PP_INC, PM_PP_DEC,
  PM_PP_COMMA, PM_PP_HASH, PM_PP_HASHHASH, PM_PP_ELLIPSIS,
  PM_PP_LBRACE_DG, PM_PP_RBRACE_DG, PM_PP_LBRACKET_DG, PM_PP_RBRACKET_DG,
  PM_PP_HASH_DG, PM_PP_HASHHASH_DG, PM_PP_COUNT
} PmPunct;

struct PmPunctRow {
  cstr spelling;
  u32  id;
  cstr name;
};

static const PmPunctRow k_punct[] = {
  {"%:%:", PM_PP_HASHHASH_DG,  "hashhash-dg"},
  {".*",   PM_PP_DOTSTAR,      "dotstar"},
  {"->*",  PM_PP_ARROWSTAR,    "arrowstar"},
  {"<<=",  PM_PP_SHLEQ,        "shleq"},
  {">>=",  PM_PP_SHREQ,        "shreq"},
  {"...",  PM_PP_ELLIPSIS,     "ellipsis"},
  {"<=>",  PM_PP_SPACESHIP,    "spaceship"},
  {"::",   PM_PP_SCOPE,        "scope"},
  {"->",   PM_PP_ARROW,        "arrow"},
  {"++",   PM_PP_INC,          "inc"},
  {"--",   PM_PP_DEC,          "dec"},
  {"<<",   PM_PP_SHL,          "shl"},
  {">>",   PM_PP_SHR,          "shr"},
  {"<=",   PM_PP_LE,           "le"},
  {">=",   PM_PP_GE,           "ge"},
  {"==",   PM_PP_EQEQ,         "eqeq"},
  {"!=",   PM_PP_NE,           "ne"},
  {"&&",   PM_PP_ANDAND,       "andand"},
  {"||",   PM_PP_OROR,         "oror"},
  {"+=",   PM_PP_PLUSEQ,       "pluseq"},
  {"-=",   PM_PP_MINUSEQ,      "minuseq"},
  {"*=",   PM_PP_STAREQ,       "stareq"},
  {"/=",   PM_PP_SLASHEQ,      "slasheq"},
  {"%=",   PM_PP_PERCENTEQ,    "percenteq"},
  {"^=",   PM_PP_CARETEQ,      "careteq"},
  {"&=",   PM_PP_AMPEQ,        "ampeq"},
  {"|=",   PM_PP_PIPEEQ,       "pipee"},
  {"##",   PM_PP_HASHHASH,     "hashhash"},
  {"<:",   PM_PP_LBRACKET_DG,  "lbracket-dg"},
  {":>",   PM_PP_RBRACKET_DG,  "rbracket-dg"},
  {"<%",   PM_PP_LBRACE_DG,    "lbrace-dg"},
  {"%>",   PM_PP_RBRACE_DG,    "rbrace-dg"},
  {"%:",   PM_PP_HASH_DG,      "hash-dg"},
  {"{",    PM_PP_LBRACE,       "lbrace"},
  {"}",    PM_PP_RBRACE,       "rbrace"},
  {"[",    PM_PP_LBRACKET,     "lbracket"},
  {"]",    PM_PP_RBRACKET,     "rbracket"},
  {"(",    PM_PP_LPAREN,       "lparen"},
  {")",    PM_PP_RPAREN,       "rparen"},
  {";",    PM_PP_SEMI,         "semi"},
  {":",    PM_PP_COLON,        "colon"},
  {"?",    PM_PP_QUESTION,     "question"},
  {".",    PM_PP_DOT,          "dot"},
  {"~",    PM_PP_TILDE,        "tilde"},
  {"!",    PM_PP_BANG,         "bang"},
  {"+",    PM_PP_PLUS,         "plus"},
  {"-",    PM_PP_MINUS,        "minus"},
  {"*",    PM_PP_STAR,         "star"},
  {"/",    PM_PP_SLASH,        "slash"},
  {"%",    PM_PP_PERCENT,      "percent"},
  {"^",    PM_PP_CARET,        "caret"},
  {"&",    PM_PP_AMP,          "amp"},
  {"|",    PM_PP_PIPE,         "pipe"},
  {"=",    PM_PP_ASSIGN,       "assign"},
  {"<",    PM_PP_LT,           "lt"},
  {">",    PM_PP_GT,           "gt"},
  {",",    PM_PP_COMMA,        "comma"},
  {"#",    PM_PP_HASH,         "hash"},
  {0, 0, 0}
};

struct PmTok {
  const char* text;
  u32         len;
  u32         kind;    // PmTokKind
  u32         id;      // PmKw or PmPunct, by kind; 0 otherwise
  u32         flags;   // PmTokFlags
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

static cstr pm_tok_kind_name(u32 kind) {
  switch (kind) {
    case PM_TK_END:     return "END";
    case PM_TK_IDENT:   return "IDENT";
    case PM_TK_KEYWORD: return "KEYWORD";
    case PM_TK_NUMBER:  return "NUMBER";
    case PM_TK_CHAR:    return "CHAR";
    case PM_TK_STRING:  return "STRING";
    case PM_TK_PUNCT:   return "PUNCT";
    case PM_TK_HEADER:  return "HEADER";
    default:            return "OTHER";
  }
}

static cstr pm_punct_name(u32 id) {
  for (u32 i = 0; k_punct[i].spelling; i++) {
    if (k_punct[i].id == id) return k_punct[i].name;
  }
  return "?";
}

static int pm_tok_is(cstr text, u32 len, cstr s) {
  return pm_eq_n(text, s, len) && s[len] == 0;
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
// load, before `pm_keyword_id` is called at all.  The shipped compiler does not
// inline, so the call itself was the cost the profile named (G7.1: 124
// per-mille on the million-line preprocess unit, whose lines are single-letter
// identifiers that the call could never have matched).
static u8  kw_first[256];

static void pm_kw_index(void) {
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
    u32 l = (u32)pm_len(k_keywords[i].spelling);
    kw_len[k] = (u8)l;
    if (l > kw_maxlen) kw_maxlen = l;
  }
  kw_indexed = 1;
}

static u32 pm_keyword_id(cstr text, u32 len) {
  pm_kw_index();
  // A name longer than every keyword is not one, and a candidate of a different
  // length cannot match either: the bucket scan compares no bytes at all unless
  // first byte *and* length agree.  On the million-line preprocess unit this
  // keeps the keyword lookup off the full-table comparison path.
  if (len > kw_maxlen) return PM_KW_NONE;
  u8 c = (u8)text[0];
  for (u32 k = kw_bucket[c]; k < kw_bucket[c + 1]; k++) {
    if (kw_len[k] != len) continue;
    u32 i = kw_order[k];
    if (pm_tok_is(text, len, k_keywords[i].spelling)) return k_keywords[i].id;
  }
  return PM_KW_NONE;
}

// The eleven *alternative tokens* ([lex.digraph]/2): `and` is `&&`, `or` is
// `||`, `bitand` is `&`, `compl` is `~`, and the rest follow.  They are keywords
// to the lexer's table and the *punctuators* to every rule after it, so the
// substitution is made once, where the token is emitted, and no grammar rule has
// to know both spellings.  Zero means "not an alternative token".
static u32 pm_alt_token_punct(u32 kw) {
  switch (kw) {
    case PM_KW_AND:    return PM_PP_ANDAND;
    case PM_KW_OR:     return PM_PP_OROR;
    case PM_KW_NOT:    return PM_PP_BANG;
    case PM_KW_NOT_EQ: return PM_PP_NE;
    case PM_KW_BITAND: return PM_PP_AMP;
    case PM_KW_BITOR:  return PM_PP_PIPE;
    case PM_KW_XOR:    return PM_PP_CARET;
    case PM_KW_COMPL:  return PM_PP_TILDE;
    case PM_KW_AND_EQ: return PM_PP_AMPEQ;
    case PM_KW_OR_EQ:  return PM_PP_PIPEEQ;
    case PM_KW_XOR_EQ: return PM_PP_CARETEQ;
    default: return 0;
  }
}

// The punctuator table, indexed by first byte for the same reason the keyword
// table is, and carrying each row's length so the scan never counts the bytes
// again.  Maximal munch used to ask every one of the fifty-six rows whether it
// matched, and to call pm_len() on the row's spelling to find out how much to
// compare - two calls per row per punctuator token.  G7.1 on the flat corpus
// put that at pm_len 148 per-mille and pm_eq_n 68, both of them this loop.
// The table is ordered longest spelling first, and the counting sort is stable,
// so the first row that matches inside a bucket is still the longest one.
static u16 pp_bucket[257];
static u16 pp_order[64];
static u8  pp_len[64];
static int pp_indexed;

static void pm_punct_index(void) {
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
    pp_len[k] = (u8)pm_len(k_punct[i].spelling);
  }
  pp_indexed = 1;
}
