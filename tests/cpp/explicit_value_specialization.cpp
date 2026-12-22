// An explicit class specialization reads each argument according to the
// primary template's parameter kind, including non-type arguments.
template <unsigned long long N>
struct Selector;

template <>
struct Selector<2> {
  typedef unsigned short type;
};

template <>
struct Selector<4> {
  typedef unsigned int type;
};

int main() {
  return sizeof(Selector<2>::type) == 2 && sizeof(Selector<4>::type) == 4 ? 0 : 1;
}
