// Arithmetic, control flow and the integer operators.
int main() {
  int a = 17, b = 5;
  int r = a + b * 2 - (a % b);
  r += a / b;
  r <<= 2;
  r >>= 1;
  r ^= 0x55;
  r &= 0xFF;
  r |= 1;

  int s = 0;
  for (int i = 0; i < 10; i++) {
    if (i % 3 == 0) continue;
    if (i == 8) break;
    s += i;
  }
  int w = 0;
  while (w < 5) w++;
  int d = 0;
  do { d += 2; } while (d < 7);
  int t = s > 10 ? s : 10;
  return (r + s + w + d + t) % 251;
}
