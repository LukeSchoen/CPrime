// `std::function<Sig>`, `std::bind` and `std::not_fn`.  `function` is a
// copyable, type-erased callable: the signature is a function type, so the
// partial `function<R(Args...)>` deduces, its constructor template is
// instantiated for whatever callable is stored, and its `const T&` parameter
// forwards the referent to the stored callable's own `operator()`.
#include <functional>
#include <cstdio>

int called = 0;
void use(const std::function<void()>& f) { f(); }
long long call(const std::function<long long()>& f) { return f(); }

struct Delegate { bool cancelled; };

long long inv(const std::function<long long(const Delegate&)>& cb) {
  Delegate d = {false};
  return cb(d);
}

int add(int a, int b) { return a + b; }
int increment(int& value, int amount) { value += amount; return value; }
struct Member { int value; int add(int n) { value += n; return value; } };

int main() {
  int invoked = 1;
  if (std::invoke(&increment, std::ref(invoked), 2) != 3) return 1;
  Member member = {4};
  if (std::invoke(&Member::add, std::ref(member), 3) != 7) return 2;
  std::invoke(&Member::value, std::ref(member)) = 9;
  if (member.value != 9) return 3;

  // A callable returning a value reaching a `function<void()>`: the value is
  // discarded.
  use([]() -> int { ++called; return 7; });
  std::printf("%d\n", called);

  std::printf("%lld\n", call([]() -> long long { return 7; }));

  // A reference parameter, and a lambda that captured by copy.
  int n = 9;
  std::printf("%lld\n", inv([=](const Delegate& d) -> long long {
    return d.cancelled ? 0 : n;
  }));

  // Copy, and assignment from `nullptr`.
  std::function<long long()> f = []() -> long long { return 42; };
  std::function<long long()> g = f;
  f = nullptr;
  std::printf("%d %lld\n", (int)(bool)f, g());

  auto sum = std::bind(add, 1, 2);
  std::printf("%d\n", sum());
  auto inverted = std::not_fn([]() -> bool { return false; });
  std::printf("%d\n", (int)inverted());
  return 0;
}
