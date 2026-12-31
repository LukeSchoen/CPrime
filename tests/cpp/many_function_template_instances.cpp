// The selected template instance lookup must find each concrete function and
// must not confuse it with ordinary functions called in the same unit.
extern "C" int printf(const char*, ...);

template <int N> int add(int x) { return x + N; }
int plain(int x) { return x + 100; }

int main() {
  int s = add<0>(0) + add<1>(0) + add<2>(0) + add<3>(0)
        + add<4>(0) + add<5>(0) + add<6>(0) + add<7>(0)
        + add<8>(0) + add<9>(0) + add<10>(0) + add<11>(0)
        + add<12>(0) + add<13>(0) + add<14>(0) + add<15>(0);
  printf("%d %d\n", s, plain(0));
  return 0;
}
