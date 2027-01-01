namespace Values {
constexpr int value = 17;
constexpr int read() { return value + 2; }
}

static_assert(Values::read() == 19);

int main() { return Values::read() != 19; }
