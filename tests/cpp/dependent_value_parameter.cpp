// A later non-type template parameter may use an earlier type parameter:
// `template <class F, F Ptr>`.  The member-template parameter list must see the
// placeholders declared earlier in that same list.
void target() {}

struct Register {
  template <class F, F Ptr>
  int add() { return Ptr ? 7 : 0; }
};

int main() {
  Register reg;
  return reg.add<void (*)(), &target>() == 7 ? 0 : 1;
}
