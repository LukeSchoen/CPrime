// A user-defined conversion must be ranked together with the standard
// conversion that follows it.  This is the ostream consumer shape, plus a
// free-function overload set with distinguishable conversion targets.
#include <sstream>

struct Year {
  unsigned short value;
  Year(unsigned short v) : value(v) {}
  operator unsigned short() const { return value; }
};

int pick(unsigned short) { return 1; }
int pick(long) { return 2; }

int main() {
  std::ostringstream out;
  Year year(2020);
  out << year;
  if (out.str() != "2020") return 1;
  return pick(year) == 1 ? 0 : 2;
}
