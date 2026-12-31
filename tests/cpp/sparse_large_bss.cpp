// Large zero-initialized storage is described by its logical extent and does not
// need one committed byte buffer per translation unit during a combined link.
static unsigned char storage[130000000];

int main()
{
  if (storage[0] != 0 || storage[129999999] != 0) return 1;
  storage[0] = 7;
  storage[129999999] = 9;
  return storage[0] == 7 && storage[129999999] == 9 ? 0 : 2;
}
