#include <optional>

constexpr int contained() {
  std::optional<int> value{5};
  if (!value.has_value()) return -1;
  return *value;
}

constexpr std::optional<int> empty{};

static_assert(contained() == 5);
static_assert(!empty.has_value());

int main() { return 0; }
