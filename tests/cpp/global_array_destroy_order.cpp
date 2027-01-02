#include <stdio.h>

struct Item {
  char digit;
  Item(char value) : digit(value) {}
  ~Item() {
    putchar(digit);
    if (digit == '0') putchar('\n');
  }
};

static Item before('0');
static Item items[3] = {'1', '2', '3'};

int main() {
  return 0;
}
