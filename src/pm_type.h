// cprime - the type model.
//
// A type is one small value in the arena with a pointer to its compound parts,
// which is what the architecture asks for: one derivation per use, identity by
// pointer, nothing to build twice (architecture.md, section 5).
//
// The scalar set is C++17's, spelled out rather than derived, because the
// compiler decides sizes once and never asks anybody.

typedef enum PmTyKind {
  PM_TY_NONE = 0,
  PM_TY_VOID, PM_TY_BOOL,
  PM_TY_CHAR, PM_TY_SCHAR, PM_TY_UCHAR,
  PM_TY_SHORT, PM_TY_USHORT,
  // `wchar_t` is a distinct 16-bit character type on this target (the
  // Microsoft ABI): the same size and alignment as `unsigned short`, but its
  // own kind, so `Size<wchar_t>` and `Size<unsigned short>` are two different
  // specializations and an overload set naming both is not "defined twice".
  PM_TY_WCHAR,
  PM_TY_INT, PM_TY_UINT,
  PM_TY_LONG, PM_TY_ULONG,
  PM_TY_LLONG, PM_TY_ULLONG,
  PM_TY_FLOAT, PM_TY_DOUBLE, PM_TY_LDOUBLE,
  PM_TY_PTR, PM_TY_LREF, PM_TY_RREF,
  PM_TY_ARRAY, PM_TY_FUNC, PM_TY_RECORD, PM_TY_ENUM, PM_TY_MEMBERPTR,
  PM_TY_NULLPTR, PM_TY_OVERLOAD, PM_TY_TYPEREF, PM_TY_ERROR,
  // A non-type template argument: a *value* carried where an argument type is
  // carried.  `base` is the parameter's declared type (`int`, `size_t`, ...);
  // `ntv` is the value.  This is what lets `template <class T, size_t N>` and
  // `integral_constant<bool, true>` bind a constant into a replay.
  PM_TY_NTVAL,
  // A class-template name written with no argument list (`std::vector v{1, 2,
  // 3}`): a *placeholder* the initializer replaces by deducing the arguments
  // ([dcl.type.class.deduct]).  `tmpl_sym` names the class template.  It is to
  // a class template what `auto` is to a scalar, and like `auto` it is only
  // meaningful in a declaration - the declaration path is the one that resolves
  // it, and a use anywhere else is a located diagnostic rather than a guess.
  PM_TY_DEDUCE
} PmTyKind;

enum {
  PM_TF_UNSIGNED = 1,
  PM_TF_CONST    = 2,
  PM_TF_VOLATILE = 4,
  PM_TF_COMPLETE = 8,     // record and array: the size is known
  PM_TF_CLASS    = 16,    // a class/struct rather than a C struct
  PM_TF_UNION    = 32,
  PM_TF_ENUMCLASS = 64,
  PM_TF_PACK     = 128,   // an alignment pack is in force (unused in v1)
  // A template-id written with an argument that is still an unbound parameter of
  // the template being read (`Vec2<U>` inside the member template that writes it).
  // It is *not* a real instance: instantiating it would bind the placeholder and
  // recurse.  It is a placeholder record that deduction matches structurally.
  PM_TF_DEPENDENT = 256
};

struct PmType;
struct PmSym;
struct PmTmplEnv;

struct PmMember {
  const char* name;
  PmType*     type;
  PmSym*      sym;         // the declaration this layout entry came from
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
  PmMember*   next;
};

// One base subobject of a class, in the order the base clause wrote it.  The
// offset is filled in by the layout: the *primary* base - the first polymorphic
// one - is the object's first subobject (its vptr is the derived object's vptr),
// the rest follow in declaration order.
struct PmBase {
  PmType* ty;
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
struct PmVtGroup {
  PmType*     base;
  PmSym**     slots;
  u32         n;
  u32         base_index;   // which base subobject this table is installed in
  u64         ownmask;      // slot i was replaced by this class's own override
  const char* sym;          // the table's data symbol
  PmVtGroup*  next;
};

struct PmEnumVal {
  const char* name;
  i64         value;
  PmEnumVal*  next;
};

struct PmType {
  u32        kind;
  u32        size;
  u32        align;
  u32        nv_size;      // non-virtual part, used when this type is a base
  u32        flags;

  PmType*    base;         // pointee, element, member-pointer class
  u64        count;        // array length
  PmType*    dependent_bound; // array extent still naming a non-type parameter
  // PM_TY_ARRAY: the extent's tokens when the extent is *not* a constant
  // expression - a GNU VLA, which CPrime accepts (rows
  // test_initialized_vla_run_time_bound.cpp, test_vla_cast_type_id.cpp,
  // test_vla_multidimensional_pointer.cpp).  `vla_end > vla_start` marks it and
  // the extent is re-evaluated wherever the array's size or its subscript stride
  // is needed, so a constant extent keeps its folded `size` and not one of the
  // ~141 `->size` read sites becomes a run-time value.
  u32        vla_start;
  u32        vla_end;

  const char* name;        // record name (the tag as written)
  PmSym*     def;          // the class or namespace declaration that owns it
  PmType*    outer_type;   // enclosing record for a nested class
  PmMember*  members;
  PmMember*  members_tail;
  u32        n_members;
  u32        n_bases;      // count of base subobjects (mangled)
  PmBase*    bases;        // the base subobjects, in declaration order
  u32        nbases;
  PmEnumVal* enum_vals;
  i64        enum_min, enum_max;

  PmType*    ret;          // function return type
  PmType**   params;       // function parameter list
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
  PmTmplEnv* dflt_env;       // class/function-template substitution for defaults
  // The class whose member function these defaults belong to, so a default that
  // names a member of that class (`substr(pos, count = npos)`) still resolves
  // when a call site replays the argument.
  PmSym*     dflt_cls;
  u8         variadic;
  u8         is_const_member;   // function: a const member function
  u8         is_ref_qualified;
  u8         is_noexcept;       // function: `noexcept` or `noexcept(true)`
  u8         ctor_kind;         // 0 none, 1 ctor, 2 dtor
  u8         ret_auto;          // function: the return type is `auto`, not yet deduced
  u8         ret_decltype_auto; // ... or `decltype(auto)`
  PmSym**    vtbl;        // class: the vtable, one entry per virtual slot
  u32        nvt;
  const char* vtbl_name;  // class: the vtable data symbol, or 0
  PmVtGroup* vtgroups;    // class: one table per non-primary polymorphic base
  PmType*    inext;       // the intern table's chain for a compound type
  PmType*    unqual;      // the type this qualifies, or 0 when unqualified
  // The qualified copies of *this* type, newest first.  A cv-copy made before
  // the base was laid out would otherwise keep size 0 forever, and every
  // consumer that reads `.size` (a frame slot, an array length) would be wrong
  // by a whole object: `push_back("literal")` on a `vector<std::string>` built
  // the converting `..cvt` in an 8-byte slot and the 24-byte string ctor wrote
  // over its neighbour.  The layout walks this list and re-states the shape.
  PmType*    cvs;

  // The *aligned copies* of this type, newest first: a declaration that asks for
  // an alignment (`alignas(8)`, `__attribute__((aligned(8)))`) gets a copy of the
  // shared type carrying it, because raising the alignment of the interned base
  // in place would change every other use of `char[8]`.  The copy keeps `unqual`
  // zero on purpose: `pm_strip_cv` follows it, and an aligned type has to survive
  // that walk (`__alignof(type)` must read 8, not the base's 1).
  PmType*    align_copies;
  PmType*    align_next;

  i64        ntv;         // PM_TY_NTVAL: the value of a non-type argument
  u8         ntv_ph;      // this NTVAL is a template *parameter* placeholder
  // The symbol text a non-type *address* argument was read from, and its
  // addend.  An address argument's value is the evaluator's symbol+addend
  // encoding, which is a number about this unit's symbol order - so an instance
  // named after the value (`Ref$140187732541440#1$read`) is stable only by luck
  // and is a fixpoint hazard for the self-host.  The text is what names the
  // object the program has.  Set by pm_ty_ntval_arg (src/pm_parse.h), printed
  // by pm_type_str_base for the instance name.
  const char* ntv_text;
  i64         ntv_off;
  PmSym*      ntv_sym;     // an address-valued argument's resolved symbol
  // This NTVAL is a *dependent* argument: it mentions a parameter of the
  // template being read, so it stands for a value only the replay can decide
  // (`Holder<Wrap<T>::text>`).  `pm_ty_dependent` answers yes for it, which is
  // what makes the class instance a dependent one instead of an instantiation.
  u8          ntv_dep;

  // A *template template* parameter (`template <template <class> class TT>`):
  // the placeholder carries `is_tmpl_ph` and the nested list's arity, and a bound
  // argument carries `tmpl_sym` (the class or alias template it names).
  u8         is_tmpl_ph;
  u32        tmpl_arity;
  PmSym*     tmpl_sym;

  // A pointer to a *member*: `base` is the class and `mp_member` the member's
  // type (a data member's type, or the member function's function type).  The
  // representation is the host's two words: for a data member the byte offset,
  // for a function the code address; the this-adjustment is 0 because only
  // single inheritance is built.
  PmType*    mp_member;

  // A template parameter pack.  The name of a pack stands for a *list* of types:
  // `pelts`/`npelt` are the bound element types (a pack written in a pattern has
  // none yet), and `base` is the element *shape* a pattern still has to
  // substitute - `Args` itself for `Args...`, `RREF(Args)` for `Args&&...`.  A
  // constructor applied to a pack applies to each element (`Args&&...`), which
  // is what lets one declarator write a whole parameter list.
  u8         is_tpack;
  PmType**   pelts;
  u32        npelt;

  const char* ti_name;    // the `type_info` object emitted for this type, or 0
  const char* dtab_name;  // the base table for `dynamic_cast`, or 0
  const char* pfx;        // a class's assembler prefix (`V`, `Box$int#3`)
};

// The compiler's context: the arena and the primitive types that everything
// else is built from.  One of these is created per run.
struct PmComp {
  PmArena* arena;
  PmType   t_void;
  PmType   t_bool;
  PmType   t_char;
  PmType   t_schar;
  PmType   t_uchar;
  PmType   t_short;
  PmType   t_ushort;
  PmType   t_wchar;
  PmType   t_int;
  PmType   t_uint;
  PmType   t_long;
  PmType   t_ulong;
  PmType   t_llong;
  PmType   t_ullong;
  PmType   t_float;
  PmType   t_double;
  PmType   t_ldouble;
  PmType   t_nullptr;
  PmType   t_auto;         // the `auto` marker until a type is deduced
  // Compound types are interned so identity is pointer equality: a `char*`
  // written in one place and a `char*` written in another must be the *same*
  // type, or `Size<char*>` cannot find the `Size<char*>` specialization.
  PmType*  ty_tab[4096];
  // Bound parameter packs, interned by element list: the instance cache compares
  // `binds[]` by pointer, so two calls with the same argument list must produce
  // the same carrier or the same instantiation would be built twice.
  PmType*  pack_list;
  // Per-run scratch emission state used by unevaluated type probes.  It is
  // reused across probes in one translation unit, but belongs to this run's
  // arena and must not survive into the next batch job.
  void*    probe_obj;
  void*    probe_fn;
};

static PmType* pm_ty_new(PmComp* c, u32 kind, u32 size, u32 align) {
  PmType* t = (PmType*)pm_alloc0(c->arena, sizeof(PmType), 8);
  t->kind = kind;
  t->size = size;
  t->align = align ? align : 1;
  return t;
}

static void pm_type_init(PmComp* c) {
  c->probe_obj = 0;
  c->probe_fn = 0;
  PmType* t;
  t = &c->t_void;   t->kind = PM_TY_VOID;   t->size = 0; t->align = 1;
  t = &c->t_bool;   t->kind = PM_TY_BOOL;   t->size = 1; t->align = 1; t->flags = PM_TF_UNSIGNED;
  t = &c->t_char;   t->kind = PM_TY_CHAR;   t->size = 1; t->align = 1;
  t = &c->t_schar;  t->kind = PM_TY_SCHAR;  t->size = 1; t->align = 1;
  t = &c->t_uchar;  t->kind = PM_TY_UCHAR;  t->size = 1; t->align = 1; t->flags = PM_TF_UNSIGNED;
  t = &c->t_short;  t->kind = PM_TY_SHORT;  t->size = 2; t->align = 2;
  t = &c->t_ushort; t->kind = PM_TY_USHORT; t->size = 2; t->align = 2; t->flags = PM_TF_UNSIGNED;
  t = &c->t_wchar;  t->kind = PM_TY_WCHAR;  t->size = 2; t->align = 2; t->flags = PM_TF_UNSIGNED;
  t = &c->t_int;    t->kind = PM_TY_INT;    t->size = 4; t->align = 4;
  t = &c->t_uint;   t->kind = PM_TY_UINT;   t->size = 4; t->align = 4; t->flags = PM_TF_UNSIGNED;
  t = &c->t_long;   t->kind = PM_TY_LONG;   t->size = 4; t->align = 4;
  t = &c->t_ulong;  t->kind = PM_TY_ULONG;  t->size = 4; t->align = 4; t->flags = PM_TF_UNSIGNED;
  t = &c->t_llong;  t->kind = PM_TY_LLONG;  t->size = 8; t->align = 8;
  t = &c->t_ullong; t->kind = PM_TY_ULLONG; t->size = 8; t->align = 8; t->flags = PM_TF_UNSIGNED;
  t = &c->t_float;  t->kind = PM_TY_FLOAT;  t->size = 4; t->align = 4;
  t = &c->t_double; t->kind = PM_TY_DOUBLE; t->size = 8; t->align = 8;
  t = &c->t_ldouble; t->kind = PM_TY_LDOUBLE; t->size = 8; t->align = 8;
  t = &c->t_nullptr; t->kind = PM_TY_NULLPTR; t->size = 8; t->align = 8;
  t = &c->t_auto;   t->kind = PM_TY_TYPEREF; t->size = 0; t->align = 1;
  t->name = "auto";
}

// A cv-qualified type is a copy of the type it qualifies with PM_TF_CONST (or
// VOLATILE) set and `unqual` pointing back at it.  The copy keeps the same kind,
// size, alignment and parts, so every predicate and every code path that reads
// the shape keeps working unchanged - `const int` is still an int to arithmetic -
// while identity (pointer equality) differs, which is what a template argument or
// an overload must see.  Qualification is one level deep: a type is either
// unqualified or a copy of an unqualified one.
static PmType* pm_strip_cv(PmType* t) {
  while (t && t->unqual) t = t->unqual;
  return t;
}

// The size (or alignment) `sizeof`/`alignof` must answer for `t`: a *reference*
// is its referent ([expr.sizeof]/2, "if the type is a reference type, the size
// of the referenced type is used").  Forgetting this answered 8 for
// `sizeof(int&)` - the reference is pointer-sized here - which is a silent wrong
// answer wherever a header sizes a type it wrote as `T&&`
// (`sizeof(decltype(std::declval<T>()))`, `build/rf1.cpp`: cpc 4 / cprime 8).
static u32 pm_sizeof_measure(PmType* t, int want_align) {
  t = pm_strip_cv(t);
  while (t && (t->kind == PM_TY_LREF || t->kind == PM_TY_RREF)) {
    t = t->base ? pm_strip_cv(t->base) : 0;
  }
  if (!t) return 0;
  return want_align ? t->align : t->size;
}

static PmType* pm_ty_qual(PmComp* c, PmType* t, int cst, int vol) {
  if (!t) return t;
  u32 add = (cst ? PM_TF_CONST : 0) | (vol ? PM_TF_VOLATILE : 0);
  if (!add) return t;
  if (t->unqual && (t->flags & (PM_TF_CONST | PM_TF_VOLATILE)) == add) return t;
  PmType* base = pm_strip_cv(t);
  u32 flags = (base->flags & ~(PM_TF_CONST | PM_TF_VOLATILE)) | add;
  // The identity of a cv-qualified type is the base plus the qualification,
  // *not* the base's other flags: a class's flags gain `PM_TF_COMPLETE` when its
  // layout is finished, and a `const T` formed just before that and one formed
  // just after are the same type.  Keying on the whole flag word made them two
  // distinct types, so `const Box&` in a member's declaration and in its
  // out-of-line definition failed to match.
  u32 cv = flags & (PM_TF_CONST | PM_TF_VOLATILE);
  u32 b = (u32)((((u64)base >> 4) ^ 0x9E3779B97F4A7C15ull ^ (u64)cv) & 4095);
  for (PmType* q = c->ty_tab[b]; q; q = q->inext) {
    if (q->unqual == base && (q->flags & (PM_TF_CONST | PM_TF_VOLATILE)) == cv) {
      q->flags = flags;      // keep the rest of the shape in step with the base
      q->size = base->size;
      q->align = base->align;
      q->members = base->members;
      q->members_tail = base->members_tail;
      q->n_members = base->n_members;
      return q;
    }
  }
  PmType* q = pm_ty_new(c, base->kind, base->size, base->align);
  // The whole shape travels: a qualified record still has its members, a
  // qualified pointer still has its pointee, a qualified function its signature.
  q->flags = flags;
  q->base = base->base;
  q->count = base->count;
  q->name = base->name;
  q->def = base->def;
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

static PmType* pm_ty_ptr(PmComp* c, PmType* to) {
  u32 b = (u32)((((u64)to >> 4) ^ 0x9E3779B97F4A7C15ull) & 4095);
  for (PmType* t = c->ty_tab[b]; t; t = t->inext) {
    if (t->kind == PM_TY_PTR && t->base == to) return t;
  }
  PmType* t = pm_ty_new(c, PM_TY_PTR, 8, 8);
  t->base = to;
  t->flags = PM_TF_COMPLETE;
  t->inext = c->ty_tab[b];
  c->ty_tab[b] = t;
  return t;
}

// A pointer to a member of `cls` with member type `to` ([expr.unary.op]).  It is
// a two-word value on this ABI: for a data member the byte offset followed by
// zero, for a member function the code address followed by zero.  The second
// word is the this-adjustment, which is never anything but zero here because
// only single inheritance is built.
static PmType* pm_ty_memberptr(PmComp* c, PmType* to, PmType* cls) {
  if (!cls) return to;
  cls = pm_strip_cv(cls);
  u64 h = ((u64)cls >> 4) * 0x9E3779B97F4A7C15ull ^ ((u64)to >> 4) * 0x100000001B3ull;
  u32 b = (u32)((h ^ 0x2545F4914F6CDD1Dull) & 4095);
  for (PmType* t = c->ty_tab[b]; t; t = t->inext) {
    if (t->kind == PM_TY_MEMBERPTR && t->base == cls && t->mp_member == to) return t;
  }
  PmType* t = pm_ty_new(c, PM_TY_MEMBERPTR, 16, 8);
  t->base = cls;
  t->mp_member = to;
  t->flags = PM_TF_COMPLETE;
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
static PmType* pm_ty_ref(PmComp* c, PmType* to, int rvalue);

// A class-template name with no argument list, as a declaration writes it
// (`std::vector values{1, 2, 3}`).  The declaration path replaces the
// placeholder with the instance the initializer deduces; `tmpl_sym` is the
// class template the name resolved to.
static PmType* pm_ty_deduce(PmComp* c, PmSym* ts) {
  PmType* t = pm_ty_new(c, PM_TY_DEDUCE, 0, 1);
  t->tmpl_sym = ts;
  return t;
}

static PmType* pm_ty_pack(PmComp* c, PmType* shape, PmType** elts, u32 n) {
  for (PmType* t = c->pack_list; t; t = t->inext) {
    if (t->base != shape || t->npelt != n) continue;
    int same = 1;
    for (u32 i = 0; i < n; i++) if (t->pelts[i] != elts[i]) { same = 0; break; }
    if (same) return t;
  }
  PmType* t = pm_ty_new(c, PM_TY_TYPEREF, 0, 1);
  t->is_tpack = 1;
  t->base = shape;
  t->npelt = n;
  if (n) {
    t->pelts = (PmType**)pm_alloc0(c->arena, (u64)n * sizeof(PmType*), 8);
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
static PmType* pm_ty_pack_ref(PmComp* c, PmType* to, int rvalue) {
  if (!to->npelt) {
    if (!to->base) return to;
    return pm_ty_pack(c, pm_ty_ref(c, to->base, rvalue), 0, 0);
  }
  PmType* elts[32];
  u32 n = to->npelt > 32 ? 32 : to->npelt;
  for (u32 i = 0; i < n; i++) elts[i] = pm_ty_ref(c, to->pelts[i], rvalue);
  return pm_ty_pack(c, 0, elts, n);
}

// The same, for a *pointer* shape: `T*...` is a pack whose elements are
// pointers to each bound `T`, so the pattern's shape becomes `T*` and a bound
// pack's elements become `pelts[i]*`.
static PmType* pm_ty_pack_ptr(PmComp* c, PmType* to) {
  if (!to->npelt) {
    if (!to->base) return to;
    return pm_ty_pack(c, pm_ty_ptr(c, to->base), 0, 0);
  }
  PmType* elts[32];
  u32 n = to->npelt > 32 ? 32 : to->npelt;
  for (u32 i = 0; i < n; i++) elts[i] = pm_ty_ptr(c, to->pelts[i]);
  return pm_ty_pack(c, 0, elts, n);
}

// A qualifier on a pack pattern (`const Ts...`, `const Ts*...`) applies to each
// element and to a pattern's shape, in the same way the constructors above do.
static PmType* pm_ty_pack_qual(PmComp* c, PmType* to, int cst, int vol) {
  if (!to) return to;
  if (!to->npelt) {
    if (!to->base) return to;
    return pm_ty_pack(c, pm_ty_qual(c, to->base, cst, vol), 0, 0);
  }
  PmType* elts[32];
  u32 n = to->npelt > 32 ? 32 : to->npelt;
  for (u32 i = 0; i < n; i++) elts[i] = pm_ty_qual(c, to->pelts[i], cst, vol);
  return pm_ty_pack(c, 0, elts, n);
}

static PmType* pm_ty_ref(PmComp* c, PmType* to, int rvalue) {
  if (to && to->is_tpack) return pm_ty_pack_ref(c, to, rvalue);
  // Reference collapsing: a reference to a reference is a reference, and it is
  // `&` unless *both* are `&&`.  This is what makes `T&&` mean `U&` when T is
  // deduced as `U&`, so `std::forward<T>` hands an lvalue on as an lvalue.
  if (to && (to->kind == PM_TY_LREF || to->kind == PM_TY_RREF)) {
    if (to->kind == PM_TY_RREF && rvalue) return to;
    return pm_ty_ref(c, to->base, 0);
  }
  u32 k = rvalue ? PM_TY_RREF : PM_TY_LREF;
  u32 b = (u32)((((u64)to >> 4) ^ 0x9E3779B97F4A7C15ull ^ (u64)k) & 4095);
  for (PmType* t = c->ty_tab[b]; t; t = t->inext) {
    if (t->kind == k && t->base == to) return t;
  }
  PmType* t = pm_ty_new(c, k, 8, 8);
  t->base = to;
  t->flags = PM_TF_COMPLETE;
  t->inext = c->ty_tab[b];
  c->ty_tab[b] = t;
  return t;
}

static PmType* pm_ty_array(PmComp* c, PmType* elem, u64 count) {
  u32 b = (u32)((((u64)elem >> 4) ^ 0x9E3779B97F4A7C15ull ^ (count * 131)) & 4095);
  for (PmType* t = c->ty_tab[b]; t; t = t->inext) {
    if (t->kind == PM_TY_ARRAY && t->base == elem && t->count == count) return t;
  }
  PmType* t = pm_ty_new(c, PM_TY_ARRAY, 0, elem->align);
  t->base = elem;
  t->count = count;
  if (count) {
    t->size = (u32)(elem->size * count);
    t->flags |= PM_TF_COMPLETE;
  }
  t->inext = c->ty_tab[b];
  c->ty_tab[b] = t;
  return t;
}

// An array extent that is still the non-type template parameter itself.  This
// cannot use the interned `int[0]` node: the placeholder identity is what
// deduction uses to bind the extent from the argument.
static PmType* pm_ty_dependent_array(PmComp* c, PmType* elem, PmType* bound_ph) {
  PmType* t = pm_ty_new(c, PM_TY_ARRAY, 0, elem ? elem->align : 1);
  t->base = elem;
  t->dependent_bound = bound_ph;
  return t;
}

// Is this an array whose extent is known only when the program runs?  (A GNU
// VLA: CPrime accepts them, and `count`/`size` stay 0 because there is no
// number to fold.)
static int pm_array_is_vla(PmType* t) {
  t = pm_strip_cv(t);
  return t && t->kind == PM_TY_ARRAY && !t->dependent_bound
      && t->vla_end > t->vla_start;
}

// A *run-time* extent: deliberately not interned, because two extents written
// twice are two evaluations, and the tokens are what a later size or stride
// re-evaluates.
static PmType* pm_ty_vla_array(PmComp* c, PmType* elem, u32 start, u32 end) {
  PmType* t = pm_ty_new(c, PM_TY_ARRAY, 0, elem ? elem->align : 1);
  t->base = elem;
  t->count = 0;
  t->vla_start = start;
  t->vla_end = end;
  return t;
}

static PmType* pm_ty_record(PmComp* c, const char* name, int is_union) {
  PmType* t = pm_ty_new(c, PM_TY_RECORD, 0, 1);
  t->name = name;
  if (is_union) t->flags |= PM_TF_UNION;
  return t;
}

// The same type with an alignment a declaration asked for (`alignas(8)`, or the
// same request written after the declarator as
// `__attribute__((aligned(8)))`).  It is a **copy**: the base type is shared -
// arrays, scalars and records are interned - and raising the alignment of the
// one the program already had would change every other use of `char[8]`.  Keyed
// by the base and the alignment so two declarations asking for the same one
// share, and never carrying cv-qualification itself (`pm_ty_qual`'s scan keys on
// both, so the two cannot collide).
static PmType* pm_ty_aligned(PmComp* c, PmType* t, u32 align) {
  if (!t || !align || align <= t->align) return t;
  for (PmType* q = t->align_copies; q; q = q->align_next) {
    if (q->align == align) return q;
  }
  PmType* q = pm_ty_new(c, t->kind, t->size, align);
  *q = *t;                    // the whole shape travels: count, base, members
  q->align = align;
  q->unqual = 0;              // an aligned type is not a cv-copy of its base
  q->flags &= ~(PM_TF_CONST | PM_TF_VOLATILE);
  q->align_copies = 0;
  q->align_next = t->align_copies;
  t->align_copies = q;
  return q;
}

// A concrete non-type argument (`X<3>`, `enable_if<true>`): interned by
// (type, value) so the same argument twice is the same type and the instance
// cache's pointer comparison keeps working.
static PmType* pm_ty_ntval(PmComp* c, PmType* vt, i64 v) {
  u32 b = (u32)((((u64)vt >> 4) ^ ((u64)v * 0x9E3779B97F4A7C15ull)) & 4095);
  for (PmType* t = c->ty_tab[b]; t; t = t->inext) {
    if (t->kind == PM_TY_NTVAL && !t->ntv_ph && t->base == vt && t->ntv == v) return t;
  }
  PmType* t = pm_ty_new(c, PM_TY_NTVAL, vt ? vt->size : 8, 8);
  t->base = vt;
  t->ntv = v;
  t->flags |= PM_TF_COMPLETE;
  t->inext = c->ty_tab[b];
  c->ty_tab[b] = t;
  return t;
}

// The *placeholder* a non-type parameter stands for while a template is read.
// Deliberately not interned: two distinct parameters (`template <int A, int B>`)
// must have distinct identities even though both start at value 0.
static PmType* pm_ty_ntval_ph(PmComp* c, PmType* vt) {
  PmType* t = pm_ty_new(c, PM_TY_NTVAL, vt ? vt->size : 8, 8);
  t->base = vt;
  t->ntv = 0;
  t->ntv_ph = 1;
  return t;
}

static PmType* pm_ty_func(PmComp* c, PmType* ret) {
  PmType* t = pm_ty_new(c, PM_TY_FUNC, 1, 1);
  t->ret = ret;
  t->params = (PmType**)pm_alloc0(c->arena, 64 * sizeof(PmType*), 8);
  t->pnames = (const char**)pm_alloc0(c->arena, 64 * sizeof(const char*), 8);
  t->nparams = 0;
  t->flags |= PM_TF_COMPLETE;
  return t;
}

static PmType* pm_ty_error(PmComp* c) {
  return pm_ty_new(c, PM_TY_ERROR, 1, 1);
}

static int pm_ty_is_int(const PmType* t) {
  switch (t->kind) {
    case PM_TY_BOOL: case PM_TY_CHAR: case PM_TY_SCHAR: case PM_TY_UCHAR:
    case PM_TY_SHORT: case PM_TY_USHORT: case PM_TY_WCHAR:
    case PM_TY_INT: case PM_TY_UINT:
    case PM_TY_LONG: case PM_TY_ULONG: case PM_TY_LLONG: case PM_TY_ULLONG:
    case PM_TY_ENUM:
      return 1;
    default:
      return 0;
  }
}

static int pm_ty_is_float(const PmType* t) {
  return t->kind == PM_TY_FLOAT || t->kind == PM_TY_DOUBLE
         || t->kind == PM_TY_LDOUBLE;
}

static int pm_ty_is_arith(const PmType* t) {
  return pm_ty_is_int(t) || pm_ty_is_float(t);
}

static int pm_ty_is_scalar(const PmType* t) {
  return pm_ty_is_arith(t) || t->kind == PM_TY_PTR || t->kind == PM_TY_NULLPTR
         || t->kind == PM_TY_LREF || t->kind == PM_TY_RREF
         || t->kind == PM_TY_MEMBERPTR;
}

static int pm_ty_is_ptr_like(const PmType* t) {
  return t->kind == PM_TY_PTR || t->kind == PM_TY_ARRAY
         || t->kind == PM_TY_FUNC || t->kind == PM_TY_LREF
         || t->kind == PM_TY_RREF;
}

static int pm_ty_is_record(const PmType* t) {
  return t->kind == PM_TY_RECORD;
}

static int pm_ty_unsigned(const PmType* t) {
  return (t->flags & PM_TF_UNSIGNED) != 0;
}

static int pm_ty_is_big(const PmType* t) { return t->size > 8; }

// May a value of type `from` be stored in an object of class `to`?  Only the
// same class, or a class derived from it: converting constructors and
// conversion operators are not in the model yet, and accepting one silently
// would store an address where an object belongs.
static int pm_record_assignable(PmType* to, PmType* from) {
  if (!to || !from) return 0;
  to = pm_strip_cv(to);
  from = pm_strip_cv(from);
  if (to == from) return 1;
  while (from && (from->kind == PM_TY_LREF || from->kind == PM_TY_RREF)) from = from->base;
  for (PmType* t = from; t && t->kind == PM_TY_RECORD;
       t = (t->base && t->base->kind == PM_TY_RECORD) ? t->base : 0) {
    if (t == to) return 1;
  }
  return 0;
}

// The size of a type when it is loaded into a register: a bit-field smaller
// than a byte still occupies one, and a one-byte bool is one.
static u32 pm_ty_reg_size(const PmType* t) {
  if (t->kind == PM_TY_BOOL) return 1;
  if (t->kind == PM_TY_PTR || t->kind == PM_TY_LREF || t->kind == PM_TY_RREF
      || t->kind == PM_TY_ARRAY || t->kind == PM_TY_FUNC
      || t->kind == PM_TY_NULLPTR || t->kind == PM_TY_MEMBERPTR) {
    return 8;
  }
  return t->size ? t->size : 8;
}

static PmType* pm_ty_decay(PmComp* c, PmType* t) {
  if (t->kind == PM_TY_ARRAY) return pm_ty_ptr(c, t->base);
  if (t->kind == PM_TY_FUNC) return pm_ty_ptr(c, t);
  return t;
}

// The usual arithmetic conversions, in one place: the result type of a binary
// operation between two arithmetic types.
static PmType* pm_ty_common(PmComp* c, PmType* a, PmType* b) {
  if (a->kind == PM_TY_LDOUBLE || b->kind == PM_TY_LDOUBLE) return &c->t_ldouble;
  if (a->kind == PM_TY_DOUBLE || b->kind == PM_TY_DOUBLE) return &c->t_double;
  if (a->kind == PM_TY_FLOAT || b->kind == PM_TY_FLOAT) return &c->t_float;
  u32 sa = a->size, sb = b->size;
  int ua = pm_ty_unsigned(a), ub = pm_ty_unsigned(b);
  if (sa < 4) { sa = 4; ua = 0; }
  if (sb < 4) { sb = 4; ub = 0; }
  if (sa != sb) return sa > sb ? (ua ? &c->t_ullong : &c->t_llong)
                               : (ub ? &c->t_ullong : &c->t_llong);
  if (sa == 8) return (ua || ub) ? &c->t_ullong : &c->t_llong;
  return (ua || ub) ? &c->t_uint : &c->t_int;
}
