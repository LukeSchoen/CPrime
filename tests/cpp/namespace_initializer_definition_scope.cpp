namespace outer {
  int base = 5;
  int doubled = base * 2;
  namespace inner {
    const int seed = 7;
    extern int value;
    extern int copy;
  }
}

int outer::inner::value = seed;
int outer::inner::copy(seed);

int main() {
  return outer::doubled == 10 && outer::inner::value == 7
      && outer::inner::copy == 7 ? 0 : 1;
}
