// With two different class operands, the conditional operator converts the
// operand that has a converting path to the other operand's class.
struct Small {
  int value;
  Small(int input) : value(input) {}
};

struct Big {
  int value;
  Big(int input) : value(input) {}
  Big(const Small &input) : value(input.value + 5) {}
};

static Big choose(bool first, const Big &big, const Small &small)
{
  return first ? big : small;
}

int main()
{
  Big big(9);
  Small small(4);
  Big from_big = choose(true, big, small);
  Big from_small = choose(false, big, small);
  return from_big.value == 9 && from_small.value == 9 ? 0 : 1;
}
