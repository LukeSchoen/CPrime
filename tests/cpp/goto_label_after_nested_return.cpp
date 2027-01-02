// A user label is a reachable entry even when the preceding nested block ends
// with a return.  The compiler must bind the label and emit the code after it.
static int choose(int kind, int flag) {
  if (kind == 22) {
    if (flag) return 1;
    {
      int slot = 0;
      if (!flag) goto after_block;
      return slot + 2;
    }
  after_block:
    return 4;
  }
  return 5;
}

int main() {
  if (choose(22, 1) != 1) return 1;
  if (choose(22, 0) != 4) return 2;
  if (choose(0, 0) != 5) return 3;
  return 0;
}
