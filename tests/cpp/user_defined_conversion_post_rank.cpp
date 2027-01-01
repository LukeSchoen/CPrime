struct Year {
  unsigned short value;
  Year(unsigned short v) : value(v) {}
  operator unsigned short() const { return value; }
};

int pick(unsigned short) { return 1; }
int pick(long) { return 2; }

int main() {
  return pick(Year(2020)) != 1;
}
