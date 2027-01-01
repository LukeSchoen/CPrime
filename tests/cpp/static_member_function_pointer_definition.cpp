struct Owner {
  static int function() { return 7; }
  static int (*handler)();
};

int (*Owner::handler)() = function;

int main() {
  return Owner::handler() == 7 ? 0 : 1;
}
