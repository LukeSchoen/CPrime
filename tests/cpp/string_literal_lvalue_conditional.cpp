template<int N> int length(const char (&)[N]) { return N; }

int main() {
  bool condition = true;
  if (length(condition ? "x" : "y") != 2) return 1;
  const char *text = condition ? "" : "x";
  return text[0] != 0;
}
