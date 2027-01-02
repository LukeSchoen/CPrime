int main()
{
  if (!true)
    return 1;
  bool value = true;
  if (!value)
    return 2;
  if (!1)
    return 3;
  return 0;
}
