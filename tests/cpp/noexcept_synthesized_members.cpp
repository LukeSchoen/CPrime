int calls;
int risky();

struct ThrowingMember {
  int value = risky();
};

struct SafeMember {
  int value = 5;
};

struct LateDefaulted {
  ThrowingMember member;
  LateDefaulted();
};

LateDefaulted::LateDefaulted() = default;

static_assert(!noexcept(ThrowingMember()), "default member initializer may throw");
static_assert(noexcept(SafeMember()), "safe default member initializer");
static_assert(!noexcept(LateDefaulted()), "first declaration controls");

int risky() { ++calls; return calls; }

int main() {
  SafeMember safe;
  return calls == 0 && safe.value == 5 ? 0 : 1;
}
