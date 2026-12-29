# the C++ behaviour corpus

Each file here is a program whose behaviour is the test: what it prints and what
it returns.  `tools/run.exe -Gate cpp` compiles each one with cprime, runs it, and
compares both against the golden recorded beside it under `tests/golden/cpp/`.

The cases in the set today:

- `overloads.cpp` - the ranking ladder for free and member overloads
  (exact, promotion; `pick('a')` picks `pick(char)`).
- `operators.cpp` - member, free, unary, subscript, call and stream operators.
- `refs.cpp` - references as members, return types and initializers; record
  arguments and returns, including the hidden buffer for a large record.
- `logic.cpp` - short-circuit `&&`/`||` and `?:`, with a side effect counted.
- `templates.cpp` - function templates: deduction, replay, the instantiation
  cache, a local of template type, and deduction through a pointer.
- `direct_init_copy.cpp` - direct and copy initialization, including
  copy-initialization from a value of *another* type (`Text t = "ok";` finds the
  converting constructor) and a namespace-scope object built from one before
  `main` (`static Num global_num = 21;`).
- `default_member_init.cpp` - a data member's *default member initializer*
  ([class.base.init]/9): it runs for a local, a temporary, a namespace-scope
  object and a `constexpr` object whenever no member initializer list or brace
  list names the member - a scalar, a braced scalar, `{}`, a partially filled
  array (the rest zero), a nested array, a string, a reference, a const
  reference, a pointer, a sibling member named from inside another member's
  initializer (`int second = first + 3;`), a class member with its own
  initializer, and a user-declared constructor that names one member while the
  others keep theirs.
- `multiple_bases.cpp` - a class with several bases: the subobject offsets the
  layout gives them (the first polymorphic base first, the rest in declaration
  order), construction and destruction order, a pointer and a reference to any
  base, a polymorphic class whose non-polymorphic base follows its vtable
  pointer, a base constructor named with an argument in a member initializer
  list, a polymorphic base declared second (its override reached through both
  base pointers and through the derived type, through the adjustor thunk its
  subobject's table holds), a virtual destructor dispatched by `delete`, and
  `new` on a class whose implicit constructor has a base to construct.
- `constexpr_strings.cpp` - a string literal as a *constant object*: a
  `constexpr` pointer bound to one (the evaluator builds the literal's array in
  its own memory so the pointer has an address), the encoding prefix choosing
  the element type (`u8`/`char`, `char16_t`, `char32_t`), a universal character
  name carried in that type (UTF-8 bytes in a narrow literal, a surrogate pair
  in a `char16_t` one), a raw string holding the file's bytes and a CRLF inside
  it reading as one newline, `__null` as a null pointer constant, and a
  `constexpr` function template called with its template arguments written.
- `template_auto_operand.cpp` - the first call to an `auto`-return function
  template as the right operand of a larger expression preserves the parked
  left operand, for both `+` and `-`.
- `class_enum_member.cpp` - an unscoped enumerator declared in a class folds to
  its value through `.` and `->`, including class-template instances.
- `base_template_ctor.cpp` - a constructor initializer naming a base template-id
  dispatches the base constructor with its written arguments.

Every case was also compiled with CPrime's `cpc.exe` on the same source and
agrees on exit code and output.  That comparison is a run, not a committed
artifact, so it is repeated by hand when a case is added or the compiler
changes behaviour.

Goldens are written only by an explicit `-Gate cpp -Record` refresh and are
reviewed before commit.
