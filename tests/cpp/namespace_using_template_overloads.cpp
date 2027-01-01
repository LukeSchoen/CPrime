namespace choices {
template<class T> int select(T) { return 1; }
template<class T> int select(T*) { return 2; }
long select(long, long) { return 3; }
}

int main() {
  using namespace choices;
  int value = 0;
  return select(value) == 1 && select(&value) == 2
         && select(1L, 2L) == 3 ? 0 : 1;
}
