template<class... T> using Void = void;
struct Has { using type = int; };

template<class T, class = Void<typename T::type>>
int choose(int) { return 1; }
template<class T> int choose(long) { return 2; }

int main() {
  return choose<Has>(0) != 1 || choose<int>(0) != 2;
}
