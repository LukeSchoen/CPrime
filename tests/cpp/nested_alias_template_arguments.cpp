template<class T> struct Box {};
template<class T, class P = Box<int>> using Alias = Box<T>;
template<class T> int pick() { return 1; }

int main() {
  return pick<Alias<int>>() == 1 ? 0 : 1;
}
