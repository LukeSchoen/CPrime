constexpr double scale = 2.5;
constexpr float ratio = 1.5f;
constexpr auto deduced = 4.5;

struct Holder {
  static constexpr double value = 0.25;
};

static_assert(scale * 2.0 == 5.0);
static_assert(ratio * 2.0f > 2.0f);
static_assert(deduced > 4.0);
static_assert(Holder::value < 1.0);
static_assert((int)(ratio * 2.0f) == 3);

int main() {
  constexpr double local = 3.5;
  static_assert(local > 3.0);
  return local + scale == 6.0 ? 0 : 1;
}
