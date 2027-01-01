struct Values {
  int elements[3];
};

constexpr Values values{{3, 7, 9}};

constexpr int read(const Values &object) {
  const int *first = object.elements;
  const int *last = first + 2;
  return *last;
}

constexpr bool distance(const Values &object) {
  const int *first = object.elements;
  const int *past = first + 3;
  return past - first == 3;
}

struct Counter {
  int member;
  constexpr int add(int amount) {
    member += amount;
    return member;
  }
};

constexpr int invoke() {
  Counter value{3};
  auto pointer = &Counter::add;
  Counter *address = &value;
  int first = (value.*pointer)(4);
  return first + (address->*pointer)(2);
}

static_assert(read(values) == 9);
static_assert(distance(values));
static_assert(invoke() == 16);

int main() { return read(values) == 9 && distance(values) && invoke() == 16 ? 0 : 1; }
