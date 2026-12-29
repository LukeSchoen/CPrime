// A floating literal's *suffix* is its type ([lex.fcon]): `f` is float, `l` is
// long double, and neither is double.  Overload resolution is the probe - the
// three literals must pick three different overloads - and template deduction
// and `sizeof` fence the same fact from two other directions, because a wrong
// literal type is otherwise a silent wrong answer at run time
// (`build/mgr-probe6`: cprime picked `which(double)` for `1.0L`).
extern "C" int printf(const char*, ...);

int which(float) { return 1; }
int which(double) { return 2; }
int which(long double) { return 3; }

template <class T> int type_of(T) { return which(T()); }

long double widen(double d) { return d; }

int main() {
  if (which(1.0f) != 1) return 1;
  if (which(1.0) != 2) return 2;
  if (which(1.0L) != 3) return 3;
  // The same three through deduction: the deduced `T` is the literal's type.
  if (type_of(1.0f) != 1) return 4;
  if (type_of(1.0) != 2) return 5;
  if (type_of(1.0L) != 3) return 6;
  // ...and through storage.
  if (sizeof(1.0f) != 4) return 7;
  if (sizeof(1.0) != 8) return 8;
  if (sizeof(1.0L) != 8) return 9;   // this target's long double is 8 bytes
  // A long double value travels through a double parameter and back out.
  long double wide = widen(2.5L);
  if (wide < 2.0L || wide > 3.0L) return 10;
  if (which(wide) != 3) return 11;
  printf("%d %d %d\n", which(1.0f), which(1.0), which(1.0L));
  return 0;
}
