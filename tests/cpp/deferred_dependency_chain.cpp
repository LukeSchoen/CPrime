// Each deferred body exposes a relocation to the next member, so draining must
// revisit its queue until the whole dependency chain is emitted.
extern "C" int printf(const char*, ...);

template <class T>
struct Stage {
  T value;
  T leaf() { return value + 2; }
  T middle() { return leaf() + leaf(); }
  T top() { return middle() + 1; }
};

int main() {
  Stage<int> stage;
  stage.value = 5;
  printf("%d\n", stage.top());
  return 0;
}
