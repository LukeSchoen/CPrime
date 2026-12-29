// A base initializer may spell its base as a template-id.  Cprime must dispatch
// that base's constructor with the written arguments rather than falling back
// to its zero-argument default constructor.
extern "C" int printf(const char*, ...);

struct Base
{
  int value;
  Base() : value(0) {}
  Base(int v) : value(v) {}
};

struct Derived : Base
{
  Derived() : Base(7) {}
};

template<typename T>
struct TBase
{
  T value;
  TBase() : value(0) {}
  TBase(T v) : value(v) {}
};

template<typename T>
struct TDerived : TBase<T>
{
  TDerived(T v) : TBase<T>(v) {}
};

int main()
{
  Derived plain;
  TDerived<int> templated(9);
  printf("%d %d\n", plain.value, templated.value);
  return 0;
}
