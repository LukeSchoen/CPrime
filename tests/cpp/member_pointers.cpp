// Pointers to members: the declarator (int Rec::*p, int (Rec::*f)()), the
// address of a member (&Rec::a, &Rec::get), access through an object for a data
// member and a call for a member function, the null member pointer, auto
// deduction, and sizeof (two words on this ABI).
extern "C" int printf(const char*, ...);

struct Rec {
  int a;
  int b;
  int get() { return a; }
  int add(int n) { return a + n; }
};

int main() {
  Rec r; r.a = 7; r.b = 9;
  int Rec::*p = &Rec::a;
  int Rec::*q = &Rec::b;
  r.*p = 3;
  printf("%d %d\n", r.*p, r.*q);
  int (Rec::*f)() = &Rec::get;
  int (Rec::*g)(int) = &Rec::add;
  int x = (r.*f)();
  int y = (r.*g)(4);
  printf("%d %d\n", x, y);
  Rec* pr = &r;
  pr->*p = 12;
  printf("%d\n", r.a);
  printf("%d %d\n", (int)sizeof(int Rec::*), (int)sizeof(int (Rec::*)()));
  int Rec::*n = nullptr;
  printf("%d\n", n == nullptr ? 1 : 0);
  auto ap = &Rec::a;
  printf("%d\n", r.*ap);
  return 0;
}
