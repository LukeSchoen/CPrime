static int increment(int value) { return value + 1; }

int main()
{
  void *raw = (void *)increment;
  int (*callable)(int) = (int (*)(int))raw;
  return callable(6) == 7 ? 0 : 1;
}
