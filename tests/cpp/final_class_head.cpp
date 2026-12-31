// `final` is accepted after a class name in the class head.
struct Leaf final {
  int value() const { return 11; }
};

int main()
{
  Leaf leaf;
  return leaf.value() == 11 ? 0 : 1;
}
