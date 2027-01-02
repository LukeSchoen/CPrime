// cprime - the type model.
//
// A type is one small value in the arena with a pointer to its compound parts,
// which is what the architecture asks for: one derivation per use, identity by
// pointer, nothing to build twice (architecture.md, section 5).
//
// The scalar set is C++17's, spelled out rather than derived, because the
// compiler decides sizes once and never asks anybody.

typedef enum CprimeTyKind {
  CPRIME_TY_NONE = 0,
  CPRIME_TY_VOID, CPRIME_TY_BOOL,
  CPRIME_TY_CHAR, CPRIME_TY_SCHAR, CPRIME_TY_UCHAR,
  CPRIME_TY_SHORT, CPRIME_TY_USHORT,
  // `wchar_t` is a distinct 16-bit character type on this target (the
  // Microsoft ABI): the same size and alignment as `unsigned short`, but its
  // own kind, so `Size<wchar_t>` and `Size<unsigned short>` are two different
  // specializations and an overload set naming both is not "defined twice".
  CPRIME_TY_WCHAR,
  CPRIME_TY_INT, CPRIME_TY_UINT,
  CPRIME_TY_LONG, CPRIME_TY_ULONG,
  CPRIME_TY_LLONG, CPRIME_TY_ULLONG,
  CPRIME_TY_FLOAT, CPRIME_TY_DOUBLE, CPRIME_TY_LDOUBLE,
  CPRIME_TY_PTR, CPRIME_TY_LREF, CPRIME_TY_RREF,
  CPRIME_TY_ARRAY, CPRIME_TY_FUNC, CPRIME_TY_RECORD, CPRIME_TY_ENUM, CPRIME_TY_MEMBERPTR,
  CPRIME_TY_NULLPTR, CPRIME_TY_OVERLOAD, CPRIME_TY_TYPEREF, CPRIME_TY_ERROR,
  // A non-type template argument: a *value* carried where an argument type is
  // carried.  `base` is the parameter's declared type (`int`, `size_t`, ...);
  // `ntv` is the value.  This is what lets `template <class T, size_t N>` and
  // `integral_constant<bool, true>` bind a constant into a replay.
  CPRIME_TY_NTVAL,
  // A class-template name written with no argument list (`std::vector v{1, 2,
  // 3}`): a *placeholder* the initializer replaces by deducing the arguments
  // ([dcl.type.class.deduct]).  `tmpl_sym` names the class template.  It is to
  // a class template what `auto` is to a scalar, and like `auto` it is only
  // meaningful in a declaration - the declaration path is the one that resolves
  // it, and a use anywhere else is a located diagnostic rather than a guess.
  CPRIME_TY_DEDUCE
} CprimeTyKind;

enum {
  CPRIME_TF_UNSIGNED = 1,
  CPRIME_TF_CONST    = 2,
  CPRIME_TF_VOLATILE = 4,
  CPRIME_TF_COMPLETE = 8,     // record and array: the size is known
  CPRIME_TF_CLASS    = 16,    // a class/struct rather than a C struct
  CPRIME_TF_UNION    = 32,
  CPRIME_TF_ENUMCLASS = 64,
  CPRIME_TF_PACK     = 128,   // an alignment pack is in force (unused in v1)
  // A template-id written with an argument that is still an unbound parameter of
  // the template being read (`Vec2<U>` inside the member template that writes it).
  // It is *not* a real instance: instantiating it would bind the placeholder and
  // recurse.  It is a placeholder record that deduction matches structurally.
  CPRIME_TF_DEPENDENT = 256,
  // An empty, non-generic lambda closure: its call operator has no object state
  // and may convert to a matching pointer to function ([expr.prim.lambda]/6).
  CPRIME_TF_LAMBDA_FPTR = 512,
  // A completed template instance whose layout saw a member type that was
  // still incomplete.  Once that type is defined, the existing members are
  // re-laid out in place without replaying the template body.
  CPRIME_TF_LAYOUT_WAIT = 1024,
  // A lambda closure type.  It has no linkage outside its translation unit, so
  // any function-template instance specialised on it needs a TU-local identity.
  CPRIME_TF_LAMBDA = 2048,
  // A GNU vector extension.  It is represented as a complete record with one
  // scalar member per lane, so copying, layout and value passing reuse the
  // ordinary record machinery; arithmetic and subscripting are lowered as
  // explicit per-lane operations where those syntaxes are resolved.
  CPRIME_TF_VECTOR = 4096,
  // GNU complex extension: a two-member value of real and imaginary scalars.
  CPRIME_TF_COMPLEX = 8192,
  // A C++ function returning a record uses a hidden return buffer even when
  // the record fits in a register.  This makes the caller's destination the
  // result object, as C++17 guaranteed prvalue elision requires.
  CPRIME_TF_RETBUF = 16384
};

struct CprimeType;
struct CprimeSym;
struct CprimeTmpl;
struct CprimeTmplEnv;
struct CprimeNestedSpec;

struct CprimeMember {
  const char* name;
  CprimeType*     type;
  CprimeSym*      sym;         // the declaration this layout entry came from
  u32         offset;      // byte offset in the record
  u32         bit_off;     // bit offset inside the storage unit
  u32         bit_width;   // 0 when the member is not a bit-field
  u8          is_bitfield;
  u8          access;      // 0 private, 1 protected, 2 public
  u8          is_static;
  u8          is_mutable;
  // A base *subobject* is listed among the members: it has no name and no
  // symbol, its type is the base, and its offset is where that subobject lives
  // in the derived object.  The bit marks it so a constructor, a copy and a
  // destructor can tell a subobject from a data member.
  u8          is_base;
  u8          is_virtual_base;
  // A lambda init-capture (`[name = expression]`) keeps the initializer's token
  // span.  The closure's type is known before the hidden closure object is
  // built, so initialization is replayed at the point the object is created.
  u32         cap_init_start;
  u32         cap_init_end;
  CprimeMember*   next;
};

// One base subobject of a class, in the order the base clause wrote it.  The
// offset is filled in by the layout: the *primary* base - the first polymorphic
// one - is the object's first subobject (its vptr is the derived object's vptr),
// the rest follow in declaration order.
struct CprimeBase {
  CprimeType* ty;
  u32     offset;           // where the subobject starts in the derived object
  u8      is_virtual;       // the base clause said `virtual`
  u8      access;           // 0 private, 1 protected, 2 public
};

// One table of a class's vtable *group*.  The primary base subobject carries the
// class's own table (its slots first, then the virtual functions the class adds);
// every *other* polymorphic base subobject carries a table of its own, which is
// that base's slot list with the derived class's overrides substituted and the
// derived class's `type_info` in slot 0 - so a virtual call through a pointer to
// the second base reaches the override, and `typeid` through it answers the
// dynamic type.
struct CprimeVtGroup {
  CprimeType*     base;
  CprimeSym**     slots;
  u32         n;
  u32         base_index;   // which base subobject this table is installed in
  u64         ownmask;      // slot i was replaced by this class's own override
  const char* sym;          // the table's data symbol
  CprimeVtGroup*  next;
};

struct CprimeEnumVal {
  const char* name;
  i64         value;
  CprimeEnumVal*  next;
};

struct CprimeType {
  u32        kind;
  u32        size;
  u32        align;
  u32        nv_size;      // non-virtual part, used when this type is a base
  u32        flags;

  CprimeType*    base;         // pointee, element, member-pointer class
  u64        count;        // array length
  CprimeType*    dependent_bound; // array extent still naming a non-type parameter
  // CPRIME_TY_ARRAY: the extent's tokens when the extent is *not* a constant
  // expression - a GNU VLA, which CPrime accepts (rows
  // test_initialized_vla_run_time_bound.cpp, test_vla_cast_type_id.cpp,
  // test_vla_multidimensional_pointer.cpp).  `vla_end > vla_start` marks it and
  // the extent is re-evaluated wherever the array's size or its subscript stride
  // is needed, so a constant extent keeps its folded `size` and not one of the
  // ~141 `->size` read sites becomes a run-time value.
  u32        vla_start;
  u32        vla_end;

  const char* name;        // record name (the tag as written)
  CprimeSym*     def;          // the class or namespace declaration that owns it
  CprimeType*    outer_type;   // enclosing record for a nested class
  CprimeMember*  members;
  CprimeMember*  members_tail;
  // Class friends that may name this class's non-public destructor while an
  // enclosing subobject is being checked or destroyed.  Friend functions are
  // represented in their namespace scopes; this list is for `friend struct C`.
  CprimeMemberEntry* friends;
  u32        n_members;
  u32        n_bases;      // count of base subobjects (mangled)
  CprimeBase*    bases;        // the base subobjects, in declaration order
  u32        nbases;
  CprimeEnumVal* enum_vals;
  i64        enum_min, enum_max;

  CprimeType*    ret;          // function return type
  CprimeType**   params;       // function parameter list
  u32        nparams;
  u8         pconst[64];   // function: which parameters were declared const
  // Function: the parameter names as written, one slot per parameter and null
  // for an unnamed one.  They live on the type rather than in a parser-scoped
  // staging array because a parameter list can be read while another one is
  // still open: instantiating a template-id in a parameter's own type replays
  // the class's member declarators, whose lists used to overwrite the names the
  // enclosing list had already read (build/zz8.cpp).
  const char** pnames;
  // A default argument is an expression written at the declaration: its tokens
  // are kept so a call that omits the argument can replay it.  0 means "no
  // default" for that parameter.
  u32*       dflt_start;
  u32*       dflt_end;
  CprimeTmplEnv* dflt_env;       // class/function-template substitution for defaults
  // The class whose member function these defaults belong to, so a default that
  // names a member of that class (`substr(pos, count = npos)`) still resolves
  // when a call site replays the argument.
  CprimeSym*     dflt_cls;
  // Lexical scope in which a function's default arguments were written.
  CprimeScope*   dflt_scope;
  // Tags and enumerators declared in a function parameter list are visible in
  // that function's body.  The parameter scope itself is temporary, so keep the
  // non-parameter declarations here until the body opens its own scope.
  CprimeMemberEntry* param_scope_syms;
  // Explicit specializations of non-template nested classes declared for this
  // concrete class-template specialization.
  CprimeNestedSpec* nested_specs;
  u8         variadic;
  u8         is_const_member;   // function: a const member function
  u8         is_ref_qualified;
  u8         is_noexcept;       // function: `noexcept` or `noexcept(true)`
  // Token span of a parenthesized `noexcept(expr)`.  A template specialization
  // evaluates it again after replaying the concrete parameter types; the first
  // evaluation necessarily saw an unbound placeholder such as a generic
  // lambda's `auto`.
  u32        noexcept_start;
  u32        noexcept_end;
  u8         ctor_kind;         // 0 none, 1 ctor, 2 dtor
  u8         ret_auto;          // function: the return type is `auto`, not yet deduced
  u8         ret_decltype_auto; // ... or `decltype(auto)`
  CprimeSym**    vtbl;        // class: the vtable, one entry per virtual slot
  u32        nvt;
  const char* vtbl_name;  // class: the vtable data symbol, or 0
  CprimeVtGroup* vtgroups;    // class: one table per non-primary polymorphic base
  CprimeType*    inext;       // the intern table's chain for a compound type
  CprimeType*    unqual;      // the type this qualifies, or 0 when unqualified
  // The qualified copies of *this* type, newest first.  A cv-copy made before
  // the base was laid out would otherwise keep size 0 forever, and every
  // consumer that reads `.size` (a frame slot, an array length) would be wrong
  // by a whole object: `push_back("literal")` on a `vector<std::string>` built
  // the converting `..cvt` in an 8-byte slot and the 24-byte string ctor wrote
  // over its neighbour.  The layout walks this list and re-states the shape.
  CprimeType*    cvs;

  // The *aligned copies* of this type, newest first: a declaration that asks for
  // an alignment (`alignas(8)`, `__attribute__((aligned(8)))`) gets a copy of the
  // shared type carrying it, because raising the alignment of the interned base
  // in place would change every other use of `char[8]`.  The copy keeps `unqual`
  // zero on purpose: `cprime_strip_cv` follows it, and an aligned type has to survive
  // that walk (`__alignof(type)` must read 8, not the base's 1).
  CprimeType*    align_copies;
  CprimeType*    align_next;
  CprimeType*    vector_next; // next GNU vector type in this translation unit
  CprimeType*    complex_next; // next GNU complex type in this translation unit

  i64        ntv;         // CPRIME_TY_NTVAL: the value of a non-type argument
  u8         ntv_ph;      // this NTVAL is a template *parameter* placeholder
  // The symbol text a non-type *address* argument was read from, and its
  // addend.  An address argument's value is the evaluator's symbol+addend
  // encoding, which is a number about this unit's symbol order - so an instance
  // named after the value (`Ref$140187732541440#1$read`) is stable only by luck
  // and is a fixpoint hazard for the self-host.  The text is what names the
  // object the program has.  Set by cprime_ty_ntval_arg (src/cprime_parse.h), printed
  // by cprime_type_str_base for the instance name.
  const char* ntv_text;
  i64         ntv_off;
  CprimeSym*      ntv_sym;     // an address-valued argument's resolved symbol
  // This NTVAL is a *dependent* argument: it mentions a parameter of the
  // template being read, so it stands for a value only the replay can decide
  // (`Holder<Wrap<T>::text>`).  `cprime_ty_dependent` answers yes for it, which is
  // what makes the class instance a dependent one instead of an instantiation.
  u8          ntv_dep;

  // A *template template* parameter (`template <template <class> class TT>`):
  // the placeholder carries `is_tmpl_ph` and the nested list's arity, and a bound
  // argument carries `tmpl_sym` (the class or alias template it names).
  u8         is_tmpl_ph;
  u32        tmpl_arity;
  CprimeSym*     tmpl_sym;
  CprimeTmpl*    inst_tmpl;   // class-template identity of a record instance

  // A pointer to a *member*: `base` is the class and `mp_member` the member's
  // type (a data member's type, or the member function's function type).  The
  // representation is the host's two words: for a data member the byte offset,
  // for a function the code address; the this-adjustment is 0 because only
  // single inheritance is built.
  CprimeType*    mp_member;

  // A template parameter pack.  The name of a pack stands for a *list* of types:
  // `pelts`/`npelt` are the bound element types (a pack written in a pattern has
  // none yet), and `base` is the element *shape* a pattern still has to
  // substitute - `Args` itself for `Args...`, `RREF(Args)` for `Args&&...`.  A
  // constructor applied to a pack applies to each element (`Args&&...`), which
  // is what lets one declarator write a whole parameter list.
  u8         is_tpack;
  CprimeType**   pelts;
  u32        npelt;

  const char* ti_name;    // the `type_info` object emitted for this type, or 0
  const char* dtab_name;  // the base table for `dynamic_cast`, or 0
  const char* pfx;        // a class's assembler prefix (`V`, `Box$int#3`)
  const char* pretty_name; // dependent `T::member` spelling for pretty functions
};

// The compiler's context: the arena and the primitive types that everything
// else is built from.  One of these is created per run.
struct CprimeComp {
  CprimeArena* arena;
  int          unsigned_char;
  CprimeType   t_void;
  CprimeType   t_bool;
  CprimeType   t_char;
  CprimeType   t_schar;
  CprimeType   t_uchar;
  CprimeType   t_short;
  CprimeType   t_ushort;
  CprimeType   t_char16;
  CprimeType   t_wchar;
  CprimeType   t_int;
  CprimeType   t_uint;
  CprimeType   t_char32;
  CprimeType   t_long;
  CprimeType   t_ulong;
  CprimeType   t_llong;
  CprimeType   t_ullong;
  CprimeType   t_float;
  CprimeType   t_double;
  CprimeType   t_ldouble;
  CprimeType   t_nullptr;
  CprimeType   t_auto;         // the `auto` marker until a type is deduced
  // Compound types are interned so identity is pointer equality: a `char*`
  // written in one place and a `char*` written in another must be the *same*
  // type, or `Size<char*>` cannot find the `Size<char*>` specialization.
  CprimeType*  ty_tab[4096];
  // Bound parameter packs, interned by element list: the instance cache compares
  // `binds[]` by pointer, so two calls with the same argument list must produce
  // the same carrier or the same instantiation would be built twice.
  CprimeType*  pack_list;
  // Per-run scratch emission state used by unevaluated type probes.  It is
  // reused across probes in one translation unit, but belongs to this run's
  // arena and must not survive into the next batch job.
  void*    probe_obj;
  void*    probe_fn;
  CprimeType* vector_list;
  CprimeType* complex_list;
};

static CprimeType* cprime_ty_new(CprimeComp* c, u32 kind, u32 size, u32 align) {
  CprimeType* t = (CprimeType*)cprime_alloc0(c->arena, sizeof(CprimeType), 8);
  t->kind = kind;
  t->size = size;
  t->align = align ? align : 1;
  return t;
}

static void cprime_type_init(CprimeComp* c) {
  c->probe_obj = 0;
  c->probe_fn = 0;
  c->vector_list = 0;
  c->complex_list = 0;
  CprimeType* t;
  t = &c->t_void;   t->kind = CPRIME_TY_VOID;   t->size = 0; t->align = 1;
  t = &c->t_bool;   t->kind = CPRIME_TY_BOOL;   t->size = 1; t->align = 1; t->flags = CPRIME_TF_UNSIGNED;
  t = &c->t_char;   t->kind = CPRIME_TY_CHAR;   t->size = 1; t->align = 1;
  t->flags = c->unsigned_char ? CPRIME_TF_UNSIGNED : 0;
  t = &c->t_schar;  t->kind = CPRIME_TY_SCHAR;  t->size = 1; t->align = 1;
  t = &c->t_uchar;  t->kind = CPRIME_TY_UCHAR;  t->size = 1; t->align = 1; t->flags = CPRIME_TF_UNSIGNED;
  t = &c->t_short;  t->kind = CPRIME_TY_SHORT;  t->size = 2; t->align = 2;
  t = &c->t_ushort; t->kind = CPRIME_TY_USHORT; t->size = 2; t->align = 2; t->flags = CPRIME_TF_UNSIGNED;
  t = &c->t_char16; t->kind = CPRIME_TY_USHORT; t->size = 2; t->align = 2;
  t->flags = CPRIME_TF_UNSIGNED; t->name = "char16_t";
  t = &c->t_wchar;  t->kind = CPRIME_TY_WCHAR;  t->size = 2; t->align = 2; t->flags = CPRIME_TF_UNSIGNED;
  t = &c->t_int;    t->kind = CPRIME_TY_INT;    t->size = 4; t->align = 4;
  t = &c->t_uint;   t->kind = CPRIME_TY_UINT;   t->size = 4; t->align = 4; t->flags = CPRIME_TF_UNSIGNED;
  t = &c->t_char32; t->kind = CPRIME_TY_UINT;   t->size = 4; t->align = 4;
  t->flags = CPRIME_TF_UNSIGNED; t->name = "char32_t";
  t = &c->t_long;   t->kind = CPRIME_TY_LONG;   t->size = 4; t->align = 4;
  t = &c->t_ulong;  t->kind = CPRIME_TY_ULONG;  t->size = 4; t->align = 4; t->flags = CPRIME_TF_UNSIGNED;
  t = &c->t_llong;  t->kind = CPRIME_TY_LLONG;  t->size = 8; t->align = 8;
  t = &c->t_ullong; t->kind = CPRIME_TY_ULLONG; t->size = 8; t->align = 8; t->flags = CPRIME_TF_UNSIGNED;
  t = &c->t_float;  t->kind = CPRIME_TY_FLOAT;  t->size = 4; t->align = 4;
  t = &c->t_double; t->kind = CPRIME_TY_DOUBLE; t->size = 8; t->align = 8;
  t = &c->t_ldouble; t->kind = CPRIME_TY_LDOUBLE; t->size = 8; t->align = 8;
  t = &c->t_nullptr; t->kind = CPRIME_TY_NULLPTR; t->size = 8; t->align = 8;
  t = &c->t_auto;   t->kind = CPRIME_TY_TYPEREF; t->size = 0; t->align = 1;
  t->name = "auto";
}

// A cv-qualified type is a copy of the type it qualifies with CPRIME_TF_CONST (or
// VOLATILE) set and `unqual` pointing back at it.  The copy keeps the same kind,
// size, alignment and parts, so every predicate and every code path that reads
// the shape keeps working unchanged - `const int` is still an int to arithmetic -
// while identity (pointer equality) differs, which is what a template argument or
// an overload must see.  Qualification is one level deep: a type is either
// unqualified or a copy of an unqualified one.
static CprimeType* cprime_strip_cv(CprimeType* t) {
  while (t && t->unqual) t = t->unqual;
  return t;
}

// The size (or alignment) `sizeof`/`alignof` must answer for `t`: a *reference*
// is its referent ([expr.sizeof]/2, "if the type is a reference type, the size
// of the referenced type is used").  Forgetting this answered 8 for
// `sizeof(int&)` - the reference is pointer-sized here - which is a silent wrong
// answer wherever a header sizes a type it wrote as `T&&`
// (`sizeof(decltype(std::declval<T>()))`, `build/rf1.cpp`: cpc 4 / cprime 8).
static u32 cprime_sizeof_measure(CprimeType* t, int want_align) {
  t = cprime_strip_cv(t);
  while (t && (t->kind == CPRIME_TY_LREF || t->kind == CPRIME_TY_RREF)) {
    t = t->base ? cprime_strip_cv(t->base) : 0;
  }
  if (!t) return 0;
  return want_align ? t->align : t->size;
}

static CprimeType* cprime_ty_qual(CprimeComp* c, CprimeType* t, int cst, int vol) {
  if (!t) return t;
  u32 add = (cst ? CPRIME_TF_CONST : 0) | (vol ? CPRIME_TF_VOLATILE : 0);
  if (!add) return t;
  CprimeType* qbase = cprime_strip_cv(t);
  // Top-level cv-qualifiers are ignored on function types ([dcl.fct]/7).
  if (qbase && qbase->kind == CPRIME_TY_FUNC) return qbase;
  if (t->unqual && (t->flags & (CPRIME_TF_CONST | CPRIME_TF_VOLATILE)) == add) return t;
  CprimeType* base = cprime_strip_cv(t);
  u32 flags = (base->flags & ~(CPRIME_TF_CONST | CPRIME_TF_VOLATILE)) | add;
  // The identity of a cv-qualified type is the base plus the qualification,
  // *not* the base's other flags: a class's flags gain `CPRIME_TF_COMPLETE` when its
  // layout is finished, and a `const T` formed just before that and one formed
  // just after are the same type.  Keying on the whole flag word made them two
  // distinct types, so `const Box&` in a member's declaration and in its
  // out-of-line definition failed to match.
  u32 cv = flags & (CPRIME_TF_CONST | CPRIME_TF_VOLATILE);
  u32 b = (u32)((((u64)base >> 4) ^ 0x9E3779B97F4A7C15ull ^ (u64)cv) & 4095);
  for (CprimeType* q = c->ty_tab[b]; q; q = q->inext) {
    if (q->unqual == base && (q->flags & (CPRIME_TF_CONST | CPRIME_TF_VOLATILE)) == cv) {
      q->flags = flags;      // keep the rest of the shape in step with the base
      q->size = base->size;
      q->align = base->align;
      q->members = base->members;
      q->members_tail = base->members_tail;
      q->n_members = base->n_members;
      return q;
    }
  }
  CprimeType* q = cprime_ty_new(c, base->kind, base->size, base->align);
  // The whole shape travels: a qualified record still has its members, a
  // qualified pointer still has its pointee, a qualified function its signature.
  q->flags = flags;
  q->base = base->base;
  q->dependent_bound = base->dependent_bound;
  q->count = base->count;
  q->name = base->name;
  q->pretty_name = base->pretty_name;
  q->def = base->def;
  q->pfx = base->pfx;
  q->inst_tmpl = base->inst_tmpl;
  q->members = base->members;
  q->members_tail = base->members_tail;
  q->n_members = base->n_members;
  q->n_bases = base->n_bases;
  // The base list is shared, not copied: the layout writes each subobject's
  // offset into it once, and a cv-qualified copy must see the same offsets.
  q->bases = base->bases;
  q->nbases = base->nbases;
  q->vtgroups = base->vtgroups;
  q->enum_vals = base->enum_vals;
  q->enum_min = base->enum_min;
  q->enum_max = base->enum_max;
  q->ret = base->ret;
  q->params = base->params;
  q->nparams = base->nparams;
  for (u32 i = 0; i < 64; i++) q->pconst[i] = base->pconst[i];
  q->pnames = base->pnames;   // shared, like the parameter list itself
  q->variadic = base->variadic;
  q->is_const_member = base->is_const_member;
  q->is_ref_qualified = base->is_ref_qualified;
  q->is_noexcept = base->is_noexcept;
  q->ctor_kind = base->ctor_kind;
  q->ret_auto = base->ret_auto;
  q->vtbl = base->vtbl;
  q->nvt = base->nvt;
  q->vtbl_name = base->vtbl_name;
  q->unqual = base;
  // Linked onto the base so a later layout can reach it (see `cvs`).
  q->cvs = base->cvs;
  base->cvs = q;
  q->inext = c->ty_tab[b];
  c->ty_tab[b] = q;
  return q;
}

static CprimeType* cprime_ty_ptr(CprimeComp* c, CprimeType* to) {
  u32 b = (u32)((((u64)to >> 4) ^ 0x9E3779B97F4A7C15ull) & 4095);
  for (CprimeType* t = c->ty_tab[b]; t; t = t->inext) {
    if (t->kind == CPRIME_TY_PTR && t->base == to) return t;
  }
  CprimeType* t = cprime_ty_new(c, CPRIME_TY_PTR, 8, 8);
  t->base = to;
  t->flags = CPRIME_TF_COMPLETE;
  t->inext = c->ty_tab[b];
  c->ty_tab[b] = t;
  return t;
}

// A pointer to a member of `cls` with member type `to` ([expr.unary.op]).  It is
// a two-word value on this ABI: for a data member the byte offset followed by
// zero, for a member function the code address followed by zero.  The second
// word is the this-adjustment, which is never anything but zero here because
// only single inheritance is built.
static CprimeType* cprime_ty_memberptr(CprimeComp* c, CprimeType* to, CprimeType* cls) {
  if (!cls) return to;
  cls = cprime_strip_cv(cls);
  u64 h = ((u64)cls >> 4) * 0x9E3779B97F4A7C15ull ^ ((u64)to >> 4) * 0x100000001B3ull;
  u32 b = (u32)((h ^ 0x2545F4914F6CDD1Dull) & 4095);
  for (CprimeType* t = c->ty_tab[b]; t; t = t->inext) {
    if (t->kind == CPRIME_TY_MEMBERPTR && t->base == cls && t->mp_member == to) return t;
  }
  CprimeType* t = cprime_ty_new(c, CPRIME_TY_MEMBERPTR, 16, 8);
  t->base = cls;
  t->mp_member = to;
  t->flags = CPRIME_TF_COMPLETE;
  t->name = cls->name;
  t->def = cls->def;
  t->inext = c->ty_tab[b];
  c->ty_tab[b] = t;
  return t;
}

// A parameter pack's carrier.  `shape` is the type one element has while the
// pack is still a pattern (0 once it is bound), and `elts` are the bound element
// types.  Carriers are interned on (shape, elements) because the instance cache
// compares a binding by pointer.
static CprimeType* cprime_ty_ref(CprimeComp* c, CprimeType* to, int rvalue);

// A class-template name with no argument list, as a declaration writes it
// (`std::vector values{1, 2, 3}`).  The declaration path replaces the
// placeholder with the instance the initializer deduces; `tmpl_sym` is the
// class template the name resolved to.
static CprimeType* cprime_ty_deduce(CprimeComp* c, CprimeSym* ts) {
  CprimeType* t = cprime_ty_new(c, CPRIME_TY_DEDUCE, 0, 1);
  t->tmpl_sym = ts;
  return t;
}

static CprimeType* cprime_ty_pack(CprimeComp* c, CprimeType* shape, CprimeType** elts, u32 n) {
  for (CprimeType* t = c->pack_list; t; t = t->inext) {
    if (t->base != shape || t->npelt != n) continue;
    int same = 1;
    for (u32 i = 0; i < n; i++) if (t->pelts[i] != elts[i]) { same = 0; break; }
    if (same) return t;
  }
  CprimeType* t = cprime_ty_new(c, CPRIME_TY_TYPEREF, 0, 1);
  t->is_tpack = 1;
  t->base = shape;
  t->npelt = n;
  if (n) {
    t->pelts = (CprimeType**)cprime_alloc0(c->arena, (u64)n * sizeof(CprimeType*), 8);
    if (!t->pelts) return t;
    for (u32 i = 0; i < n; i++) t->pelts[i] = elts[i];
  }
  t->inext = c->pack_list;
  c->pack_list = t;
  return t;
}

// Apply a constructor to every element of a pack: `Args&&...` is a pack whose
// elements are rvalue references, and a pattern's pack has no elements yet, so
// its *shape* is transformed instead.
static CprimeType* cprime_ty_pack_ref(CprimeComp* c, CprimeType* to, int rvalue) {
  if (!to->npelt) {
    if (!to->base) return to;
    return cprime_ty_pack(c, cprime_ty_ref(c, to->base, rvalue), 0, 0);
  }
  CprimeType* elts[64];
  u32 n = to->npelt > 64 ? 64 : to->npelt;
  for (u32 i = 0; i < n; i++) elts[i] = cprime_ty_ref(c, to->pelts[i], rvalue);
  return cprime_ty_pack(c, 0, elts, n);
}

// The same, for a *pointer* shape: `T*...` is a pack whose elements are
// pointers to each bound `T`, so the pattern's shape becomes `T*` and a bound
// pack's elements become `pelts[i]*`.
static CprimeType* cprime_ty_pack_ptr(CprimeComp* c, CprimeType* to) {
  if (!to->npelt) {
    if (!to->base) return to;
    return cprime_ty_pack(c, cprime_ty_ptr(c, to->base), 0, 0);
  }
  CprimeType* elts[64];
  u32 n = to->npelt > 64 ? 64 : to->npelt;
  for (u32 i = 0; i < n; i++) elts[i] = cprime_ty_ptr(c, to->pelts[i]);
  return cprime_ty_pack(c, 0, elts, n);
}

// A qualifier on a pack pattern (`const Ts...`, `const Ts*...`) applies to each
// element and to a pattern's shape, in the same way the constructors above do.
static CprimeType* cprime_ty_pack_qual(CprimeComp* c, CprimeType* to, int cst, int vol) {
  if (!to) return to;
  if (!to->npelt) {
    if (!to->base) return to;
    return cprime_ty_pack(c, cprime_ty_qual(c, to->base, cst, vol), 0, 0);
  }
  CprimeType* elts[64];
  u32 n = to->npelt > 64 ? 64 : to->npelt;
  for (u32 i = 0; i < n; i++) elts[i] = cprime_ty_qual(c, to->pelts[i], cst, vol);
  return cprime_ty_pack(c, 0, elts, n);
}

static CprimeType* cprime_ty_ref(CprimeComp* c, CprimeType* to, int rvalue) {
  if (to && to->is_tpack) return cprime_ty_pack_ref(c, to, rvalue);
  // Reference collapsing: a reference to a reference is a reference, and it is
  // `&` unless *both* are `&&`.  This is what makes `T&&` mean `U&` when T is
  // deduced as `U&`, so `std::forward<T>` hands an lvalue on as an lvalue.
  if (to && (to->kind == CPRIME_TY_LREF || to->kind == CPRIME_TY_RREF)) {
    if (to->kind == CPRIME_TY_RREF && rvalue) return to;
    return cprime_ty_ref(c, to->base, 0);
  }
  u32 k = rvalue ? CPRIME_TY_RREF : CPRIME_TY_LREF;
  u32 b = (u32)((((u64)to >> 4) ^ 0x9E3779B97F4A7C15ull ^ (u64)k) & 4095);
  for (CprimeType* t = c->ty_tab[b]; t; t = t->inext) {
    if (t->kind == k && t->base == to) return t;
  }
  CprimeType* t = cprime_ty_new(c, k, 8, 8);
  t->base = to;
  t->flags = CPRIME_TF_COMPLETE;
  t->inext = c->ty_tab[b];
  c->ty_tab[b] = t;
  return t;
}

static CprimeType* cprime_ty_array(CprimeComp* c, CprimeType* elem, u64 count) {
  u32 b = (u32)((((u64)elem >> 4) ^ 0x9E3779B97F4A7C15ull ^ (count * 131)) & 4095);
  for (CprimeType* t = c->ty_tab[b]; t; t = t->inext) {
    if (t->kind == CPRIME_TY_ARRAY && t->base == elem && t->count == count) return t;
  }
  CprimeType* t = cprime_ty_new(c, CPRIME_TY_ARRAY, 0, elem->align);
  t->base = elem;
  t->count = count;
  if (count) {
    t->size = (u32)(elem->size * count);
    t->flags |= CPRIME_TF_COMPLETE;
  }
  t->inext = c->ty_tab[b];
  c->ty_tab[b] = t;
  return t;
}

// An array extent that is still the non-type template parameter itself.  This
// cannot use the interned `int[0]` node: the placeholder identity is what
// deduction uses to bind the extent from the argument.
static CprimeType* cprime_ty_dependent_array(CprimeComp* c, CprimeType* elem, CprimeType* bound_ph) {
  CprimeType* t = cprime_ty_new(c, CPRIME_TY_ARRAY, 0, elem ? elem->align : 1);
  t->base = elem;
  t->dependent_bound = bound_ph;
  return t;
}

// Is this an array whose extent is known only when the program runs?  (A GNU
// VLA: CPrime accepts them, and `count`/`size` stay 0 because there is no
// number to fold.)
static int cprime_array_is_vla(CprimeType* t) {
  t = cprime_strip_cv(t);
  return t && t->kind == CPRIME_TY_ARRAY && !t->dependent_bound
      && t->vla_end > t->vla_start;
}

// A *run-time* extent: deliberately not interned, because two extents written
// twice are two evaluations, and the tokens are what a later size or stride
// re-evaluates.
static CprimeType* cprime_ty_vla_array(CprimeComp* c, CprimeType* elem, u32 start, u32 end) {
  CprimeType* t = cprime_ty_new(c, CPRIME_TY_ARRAY, 0, elem ? elem->align : 1);
  t->base = elem;
  t->count = 0;
  t->vla_start = start;
  t->vla_end = end;
  return t;
}

static CprimeType* cprime_ty_record(CprimeComp* c, const char* name, int is_union) {
  CprimeType* t = cprime_ty_new(c, CPRIME_TY_RECORD, 0, 1);
  t->name = name;
  if (is_union) t->flags |= CPRIME_TF_UNION;
  return t;
}

// The same type with an alignment a declaration asked for (`alignas(8)`, or the
// same request written after the declarator as
// `__attribute__((aligned(8)))`).  It is a **copy**: the base type is shared -
// arrays, scalars and records are interned - and raising the alignment of the
// one the program already had would change every other use of `char[8]`.  Keyed
// by the base and the alignment so two declarations asking for the same one
// share, and never carrying cv-qualification itself (`cprime_ty_qual`'s scan keys on
// both, so the two cannot collide).
static CprimeType* cprime_ty_aligned(CprimeComp* c, CprimeType* t, u32 align) {
  if (!t || !align || align <= t->align) return t;
  for (CprimeType* q = t->align_copies; q; q = q->align_next) {
    if (q->align == align) return q;
  }
  CprimeType* q = cprime_ty_new(c, t->kind, t->size, align);
  *q = *t;                    // the whole shape travels: count, base, members
  q->align = align;
  q->unqual = 0;              // an aligned type is not a cv-copy of its base
  q->flags &= ~(CPRIME_TF_CONST | CPRIME_TF_VOLATILE);
  q->align_copies = 0;
  q->align_next = t->align_copies;
  t->align_copies = q;
  return q;
}

// A concrete non-type argument (`X<3>`, `enable_if<true>`): interned by
// (type, value) so the same argument twice is the same type and the instance
// cache's pointer comparison keeps working.
static CprimeType* cprime_ty_ntval(CprimeComp* c, CprimeType* vt, i64 v) {
  u32 b = (u32)((((u64)vt >> 4) ^ ((u64)v * 0x9E3779B97F4A7C15ull)) & 4095);
  for (CprimeType* t = c->ty_tab[b]; t; t = t->inext) {
    if (t->kind == CPRIME_TY_NTVAL && !t->ntv_ph && t->base == vt && t->ntv == v) return t;
  }
  CprimeType* t = cprime_ty_new(c, CPRIME_TY_NTVAL, vt ? vt->size : 8, 8);
  t->base = vt;
  t->ntv = v;
  t->flags |= CPRIME_TF_COMPLETE;
  t->inext = c->ty_tab[b];
  c->ty_tab[b] = t;
  return t;
}

// The *placeholder* a non-type parameter stands for while a template is read.
// Deliberately not interned: two distinct parameters (`template <int A, int B>`)
// must have distinct identities even though both start at value 0.
static CprimeType* cprime_ty_ntval_ph(CprimeComp* c, CprimeType* vt) {
  CprimeType* t = cprime_ty_new(c, CPRIME_TY_NTVAL, vt ? vt->size : 8, 8);
  t->base = vt;
  t->ntv = 0;
  t->ntv_ph = 1;
  return t;
}

static CprimeType* cprime_ty_func(CprimeComp* c, CprimeType* ret) {
  CprimeType* t = cprime_ty_new(c, CPRIME_TY_FUNC, 1, 1);
  t->ret = ret;
  t->params = (CprimeType**)cprime_alloc0(c->arena, 64 * sizeof(CprimeType*), 8);
  t->pnames = (const char**)cprime_alloc0(c->arena, 64 * sizeof(const char*), 8);
  t->nparams = 0;
  t->flags |= CPRIME_TF_COMPLETE;
  return t;
}

static CprimeType* cprime_ty_error(CprimeComp* c) {
  return cprime_ty_new(c, CPRIME_TY_ERROR, 1, 1);
}

static int cprime_ty_is_int(const CprimeType* t) {
  switch (t->kind) {
    case CPRIME_TY_BOOL: case CPRIME_TY_CHAR: case CPRIME_TY_SCHAR: case CPRIME_TY_UCHAR:
    case CPRIME_TY_SHORT: case CPRIME_TY_USHORT: case CPRIME_TY_WCHAR:
    case CPRIME_TY_INT: case CPRIME_TY_UINT:
    case CPRIME_TY_LONG: case CPRIME_TY_ULONG: case CPRIME_TY_LLONG: case CPRIME_TY_ULLONG:
    case CPRIME_TY_ENUM:
      return 1;
    default:
      return 0;
  }
}

static int cprime_ty_is_float(const CprimeType* t) {
  return t->kind == CPRIME_TY_FLOAT || t->kind == CPRIME_TY_DOUBLE
         || t->kind == CPRIME_TY_LDOUBLE;
}

static int cprime_ty_is_arith(const CprimeType* t) {
  return cprime_ty_is_int(t) || cprime_ty_is_float(t);
}

static int cprime_ty_is_scalar(const CprimeType* t) {
  return cprime_ty_is_arith(t) || t->kind == CPRIME_TY_PTR || t->kind == CPRIME_TY_NULLPTR
         || t->kind == CPRIME_TY_LREF || t->kind == CPRIME_TY_RREF
         || t->kind == CPRIME_TY_MEMBERPTR;
}

static int cprime_ty_is_ptr_like(const CprimeType* t) {
  return t->kind == CPRIME_TY_PTR || t->kind == CPRIME_TY_ARRAY
         || t->kind == CPRIME_TY_FUNC || t->kind == CPRIME_TY_LREF
         || t->kind == CPRIME_TY_RREF;
}

static int cprime_ty_is_record(const CprimeType* t) {
  return t->kind == CPRIME_TY_RECORD;
}

static int cprime_ty_unsigned(const CprimeType* t) {
  return (t->flags & CPRIME_TF_UNSIGNED) != 0;
}

static int cprime_ty_is_big(const CprimeType* t) { return t->size > 8; }

// May a value of type `from` be stored in an object of class `to`?  Only the
// same class, or a class derived from it: converting constructors and
// conversion operators are not in the model yet, and accepting one silently
// would store an address where an object belongs.
static int cprime_record_assignable(CprimeType* to, CprimeType* from) {
  if (!to || !from) return 0;
  to = cprime_strip_cv(to);
  from = cprime_strip_cv(from);
  if (to == from) return 1;
  while (from && (from->kind == CPRIME_TY_LREF || from->kind == CPRIME_TY_RREF)) from = from->base;
  for (CprimeType* t = from; t && t->kind == CPRIME_TY_RECORD;
       t = (t->base && t->base->kind == CPRIME_TY_RECORD) ? t->base : 0) {
    if (t == to) return 1;
  }
  return 0;
}

// The size of a type when it is loaded into a register: a bit-field smaller
// than a byte still occupies one, and a one-byte bool is one.
static u32 cprime_ty_reg_size(const CprimeType* t) {
  if (t->kind == CPRIME_TY_BOOL) return 1;
  if (t->kind == CPRIME_TY_PTR || t->kind == CPRIME_TY_LREF || t->kind == CPRIME_TY_RREF
      || t->kind == CPRIME_TY_ARRAY || t->kind == CPRIME_TY_FUNC
      || t->kind == CPRIME_TY_NULLPTR || t->kind == CPRIME_TY_MEMBERPTR) {
    return 8;
  }
  return t->size ? t->size : 8;
}

static CprimeType* cprime_ty_decay(CprimeComp* c, CprimeType* t) {
  if (t->kind == CPRIME_TY_ARRAY) return cprime_ty_ptr(c, t->base);
  if (t->kind == CPRIME_TY_FUNC) return cprime_ty_ptr(c, t);
  return t;
}

// The usual arithmetic conversions, in one place: the result type of a binary
// operation between two arithmetic types.
static CprimeType* cprime_ty_common(CprimeComp* c, CprimeType* a, CprimeType* b) {
  if (a->kind == CPRIME_TY_LDOUBLE || b->kind == CPRIME_TY_LDOUBLE) return &c->t_ldouble;
  if (a->kind == CPRIME_TY_DOUBLE || b->kind == CPRIME_TY_DOUBLE) return &c->t_double;
  if (a->kind == CPRIME_TY_FLOAT || b->kind == CPRIME_TY_FLOAT) return &c->t_float;
  u32 sa = a->size, sb = b->size;
  int ua = cprime_ty_unsigned(a), ub = cprime_ty_unsigned(b);
  if (sa < 4) { sa = 4; ua = 0; }
  if (sb < 4) { sb = 4; ub = 0; }
  if (sa != sb) return sa > sb ? (ua ? &c->t_ullong : &c->t_llong)
                               : (ub ? &c->t_ullong : &c->t_llong);
  if (sa == 8) return (ua || ub) ? &c->t_ullong : &c->t_llong;
  return (ua || ub) ? &c->t_uint : &c->t_int;
}
