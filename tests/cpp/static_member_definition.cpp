// An out-of-class definition of a *static* member keeps the static flag: the
// definition writes no `static` (the standard forbids it), so taking the flag
// from the definition's specifier list cleared it and `R::Set(29)` then read as
// "a member used outside a member function" (`build/mgr-probe13.cpp`, where cpc
// exits 0 and cprime exited 5).  The static data member is defined out of class
// here too, which is the same shape.
extern "C" int printf(const char*, ...);

struct R {
  static int v;
  static void Set(int x);
  static int Get();
};

int R::v = 0;
void R::Set(int x) { v = x; }
int R::Get() { return v; }

int main() {
  R::Set(29);
  if (R::Get() != 29) return 1;
  if (R::v != 29) return 2;
  R::v = 4;
  if (R::Get() != 4) return 3;
  printf("%d\n", R::Get());
  return 0;
}
