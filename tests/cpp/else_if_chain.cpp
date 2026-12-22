// A long ordinary else-if chain is parsed iteratively; it must not consume
// one recursive statement frame per arm or hit the nesting diagnostic.
#define ONE else if (++count == target) return count;
#define TEN ONE ONE ONE ONE ONE ONE ONE ONE ONE ONE
#define HUNDRED TEN TEN TEN TEN TEN TEN TEN TEN TEN TEN
#define THOUSAND HUNDRED HUNDRED HUNDRED HUNDRED HUNDRED HUNDRED HUNDRED HUNDRED HUNDRED HUNDRED

static int pick(int target) {
  int count = 0;
  if (target == 0) return 0;
  THOUSAND
  else return -1;
}

int main() {
  return pick(0) == 0 && pick(1) == 1 && pick(537) == 537
         && pick(1000) == 1000 && pick(1001) == -1 ? 0 : 1;
}
