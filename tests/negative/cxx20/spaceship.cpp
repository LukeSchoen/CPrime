// C++20's three-way comparison (`<=>`) is out of set: a located diagnostic.
struct S {
  int v;
};

int main() {
  S a;
  S b;
  return (a <=> b) ? 0 : 1;
}
