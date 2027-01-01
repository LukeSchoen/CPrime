#include <cstdio>

struct Plain {
  template <class T>
  using identity = T;
};

template <class... T>
struct Bag {
  int tag;
};

template <template <class...> class F>
struct Quote {
  template <class... T>
  using fn = F<T...>;
};

template <class T>
struct Defaulted {
  template <class U = T>
  using same = U;
};

template <class... Args>
struct Holder {
  template <class... Inner>
  using Function = int (*)(Inner...);
  Function<Args...> handler;
};

struct Local {
  template <class T>
  using Ptr = T *;
  Ptr<int> value;
  int width = sizeof(Ptr<int>);
};

typedef Quote<Bag> QuotedBag;
Plain::identity<int> plain_value;
QuotedBag::fn<int, char> direct;
Quote<Bag>::template fn<char> via_template;
Defaulted<int>::same<> defaulted;
Holder<int, float> holder;

int main() {
  Local local;
  holder.handler = nullptr;
  local.value = nullptr;
  direct.tag = 7;
  via_template.tag = 8;
  defaulted = 9;
  std::printf("%d %d %d %d %d\n", local.value == nullptr, local.width,
              direct.tag, via_template.tag, defaulted);
  return local.value != nullptr || local.width != (int)sizeof(void *)
      || direct.tag != 7 || via_template.tag != 8 || defaulted != 9;
}
