// A class used as a template type argument can expose an enumerator through a
// qualified dependent name: `Opt::value`.
struct OptTrue {
  enum { value = 1 };
};

template <class Opt>
int read_value() {
  return Opt::value;
}

int main() {
  return read_value<OptTrue>() == 1 ? 0 : 1;
}
