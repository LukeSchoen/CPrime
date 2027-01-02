template<class T>
int later(T value);

int call_later() { return later(7); }

template<class T>
int later(T value) {
  return value + 1;
}

int main() {
  return call_later() == 8 ? 0 : 1;
}
