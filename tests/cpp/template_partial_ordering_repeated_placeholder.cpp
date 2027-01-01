template <class A, class B>
int choose(const A&, const B&) { return 1; }

template <class A>
int choose(const A&, const A&) { return 2; }

int main() {
  int first = 3;
  int second = 4;
  return choose(first, second) != 2;
}
