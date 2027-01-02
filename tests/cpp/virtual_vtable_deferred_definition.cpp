struct Unused {
  virtual ~Unused();
};

struct Base {
  virtual int value();
};

int Base::value() { return 7; }

int main() {
  if (sizeof(Unused) == 0) return 1;
  Base base;
  return base.value() == 7 ? 0 : 2;
}
