int increment(int value) { return value + 1; }

int main()
{
  auto pointer = static_cast<int (*)(int)>(increment);
  if (pointer != &increment) return 1;
  if (pointer(6) != 7) return 2;
  if (static_cast<int (*)(int)>(increment)(8) != 9) return 3;
  if ((int (*)(int))increment != &increment) return 4;
  return 0;
}
