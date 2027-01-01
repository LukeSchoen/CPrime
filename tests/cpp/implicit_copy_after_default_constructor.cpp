struct Block {
  int values[4];
  Block() = default;
};

int main() {
  Block source;
  for (int i = 0; i < 4; ++i) source.values[i] = i + 1;
  Block copy = Block(source);
  for (int i = 0; i < 4; ++i)
    if (copy.values[i] != i + 1) return i + 1;
  return 0;
}
