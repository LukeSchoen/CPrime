int calls;
int source() { ++calls; return 7; }

int main() {
  int value = -3;
  const unsigned& converted = static_cast<const unsigned&>(value);
  const int& alias = static_cast<const int&>(value);
  value = 4;
  return converted == static_cast<unsigned>(-3)
      && alias == 4
      && static_cast<const double&>(source()) == 7.0
      && calls == 1
      && static_cast<const int&>(5) == 5 ? 0 : 1;
}
