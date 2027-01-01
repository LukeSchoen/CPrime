struct Item { int value; };

struct Source {
  Item value;
  Source() { value.value = 29; }
  operator const Item&() const { return value; }
};

int main() {
  Item *result = new Item(Source());
  int ok = result->value == 29;
  delete result;
  return ok ? 0 : 1;
}
