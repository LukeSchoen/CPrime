template <class... Ts>
struct traits;

template <class First>
struct traits<First> {
  static constexpr int count = 1;
};

static_assert(traits<int>::count == 1);

int main() { return traits<int>::count != 1; }
