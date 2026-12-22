// A *deep pack*: every instantiation names the next with one more element at the
// front (`Ring<int, Ts...>`), so the argument list grows by one per step and
// nothing stops it.  It has to be a located diagnostic (G4.4) - never a hang,
// never a crash.  The fence here is the argument list's own cap (a class
// template's arguments are canonicalized into a fixed array, so a pack instance
// takes at most eight), which is reached before the step budget: the *nested*
// chain that the budget's depth guard catches is `runaway_chain.cpp`.
template <class... Ts>
struct Ring {
  Ring<int, Ts...> next;
};

int main() {
  Ring<> r;
  return 0;
}
