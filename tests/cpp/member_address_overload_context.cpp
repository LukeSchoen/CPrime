struct Type {
  static int function(int value) { return value; }
  int function() { return 9; }
};

int main() {
  int (Type::*member)() = &Type::function;
  int (*plain)(int) = &Type::function;
  Type value;
  return (value.*member)() == 9 && plain(4) == 4 ? 0 : 1;
}
