static const char joined[] = "ab" "cd";

int main()
{
  if (sizeof(joined) != 5) return 1;
  if (joined[0] != 'a' || joined[1] != 'b') return 2;
  if (joined[2] != 'c' || joined[3] != 'd') return 3;
  if (joined[4] != 0) return 4;
  return 0;
}
