/* A pointer-to-member whose member type is itself a pointer-to-member is a
   declarator, and the `Owner::*` operator repeats exactly as `*` does.  The
   declarator reader consumed only the first `Owner::*` and then read the
   second owner as the declared name, so the direct spelling reported
   `':' expected in global scope qualifier` for the member form and `static
   data member name` at namespace scope and for the function spelling
   `bool (methods::* methods::*mp)(int &, float)`.  The typedef spelling of the
   same type already compiled, so the type itself was always expressible.
   Each `Owner::*` now wraps the type read so far, as the `*` loop below it
   does, and a nested provisional pointer-to-member is canonicalized before
   the outer one synthesizes its flat owner/member name. */
// EXPECT_EXIT: 0
struct methods { int m; };

/* The reported spellings: member, namespace scope and function member, each a
   pointer-to-member whose member type is a pointer-to-member, beside the
   typedef spelling of the same type. */
struct S { int methods::* methods::*mp; };
typedef int methods::* PM;
struct T { PM methods::*mp; };
int methods::* methods::*free_mp;

struct FS { bool (methods::* methods::*mp)(int &, float); };
typedef bool (methods::*PMF)(int &, float);
struct FT { PMF methods::*mp; };

/* The distinct-owner form assigns and reads through both operators. */
struct A { int a; };
struct B { int A::*link; };
struct Sem { int A::* B::*mp; };

struct Fun {
  int base;
  bool cb(int &x, float f) { return x == base && f > 0.0f; }
  bool (Fun::*cb_link)(int &, float);
};
struct FSem { bool (Fun::* Fun::*mp)(int &, float); };

int main() {
  if (sizeof(S) != sizeof(T) || sizeof(FS) != sizeof(FT))
    return 1;
  S s; s.mp = 0;
  T t; t.mp = 0;
  free_mp = 0;
  FS fsf; fsf.mp = 0;
  FT ft; ft.mp = 0;
  if (s.mp != 0 || t.mp != 0 || free_mp != 0 || fsf.mp != 0 || ft.mp != 0)
    return 2;

  A a; a.a = 7;
  B b; b.link = &A::a;
  Sem sem; sem.mp = &B::link;
  if (a.*(b.*(sem.mp)) != 7)
    return 3;

  Fun fu; fu.base = 3; fu.cb_link = &Fun::cb;
  FSem fsem; fsem.mp = &Fun::cb_link;
  int x = 3;
  if (!(fu.*(fu.*(fsem.mp)))(x, 1.0f))
    return 4;
  return 0;
}
