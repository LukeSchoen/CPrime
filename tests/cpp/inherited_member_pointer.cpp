#include <cstdio>

struct First {
  int first;
  int add_first(int n) { return first + n; }
};

struct Second {
  int second;
  int add_second(int n) { return second + n; }
};

struct Derived : First, Second {};

int Derived::*global_second = &Derived::second;

struct Parent {
  void DoSomething() {}
  int field;
};
struct Child : Parent {};

int pick(void (Child::*)()) { return 11; }
int pick(int Child::*) { return 12; }

struct VBase { int x; };
struct VLeft : virtual VBase {};
struct VRight : virtual VBase {};
struct VDiamond : VLeft, VRight {};

int main() {
  int First::*pf = &Derived::first;
  int Second::*ps = &Derived::second;
  int (First::*mf)(int) = &Derived::add_first;
  int (Second::*ms)(int) = &Derived::add_second;

  Derived d;
  d.first = 1;
  d.second = 2;
  int ok = (d.*pf == 1) && (d.*ps == 2)
           && ((d.*mf)(4) == 5) && ((d.*ms)(5) == 7);

  d.*ps = 20;
  int Derived::*ds = ps;
  ok = ok && d.second == 20 && d.*ds == 20;
  d.*ds = 30;
  ok = ok && d.second == 30;
  d.*global_second = 40;
  ok = ok && d.second == 40;

  int (Derived::*dm)(int) = ms;
  ok = ok && (d.*dm)(1) == 41;

  ok = ok && pick(&Child::DoSomething) == 11;
  ok = ok && pick(&Child::field) == 12;

  VDiamond diamond;
  diamond.x = 5;
  ok = ok && (&diamond.x == &diamond.VLeft::x)
           && (&diamond.x == &diamond.VRight::x)
           && (&diamond.x == &diamond.VBase::x);
  std::printf("%d\n", ok ? 1 : 0);
  return ok ? 0 : 1;
}
