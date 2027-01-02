template<class F>
int invoke(const F& function) {
  auto closure = [=]() { return function(); };
  return closure();
}

int answer() { return 7; }

int main() {
  return invoke(answer) == 7 ? 0 : 1;
}
