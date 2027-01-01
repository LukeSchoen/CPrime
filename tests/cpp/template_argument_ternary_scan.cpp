enum Kind { First, Second, Third };

template <Kind K, int Count>
struct Choice {
  static const int result = K * 10 + Count;
};

static_assert(Choice<static_cast<Kind>((2 > 1) ? 0 : 2),
                     (3 < 4 ? 7 : 8)>::result == 7);

int main() {
  return Choice<static_cast<Kind>((2 > 1) ? 0 : 2),
                (3 < 4 ? 7 : 8)>::result != 7;
}
