// If one conditional operand is a record and the other is implicitly
// convertible to it through a constructor, the conditional has record type in
// either arm order and converts only the selected non-record operand.
#include <cstdio>

struct Text {
  const char *data;

  Text(const char *input) : data(input) {}
  Text(const Text &other) : data(other.data) {}
  const char *c_str() const { return data; }
};

int main()
{
  bool first = false;
  Text right = first ? Text("yes") : "no";
  Text left = first ? "no" : Text("yes");
  std::printf("%s %s\n", right.c_str(), left.c_str());
  return 0;
}
