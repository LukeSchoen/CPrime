// A *nested* runaway: every instantiation names the next with a larger argument,
// so the chain has no end and each step is a nested call.  The depth guard must
// stop it with a diagnostic (G4.4) - never a hang and never a crash: before the
// guard existed this exhausted the C stack (0xC00000FD) long before the step
// budget was reached.
template <int N>
struct Deep {
  Deep<N + 1> next;
};

int main() {
  Deep<0> d;
  return 0;
}
