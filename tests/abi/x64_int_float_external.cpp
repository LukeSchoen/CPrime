extern "C" double ldexp(double value, int exponent);

static float mixed_register_positions(int a, float b, float c, float d, float e)
{
  return (float)a + b + c + d + e;
}

int main()
{
  double scaled = ldexp(1.5, 4);
  double reduced = ldexp(0.75, -2);
  float total = mixed_register_positions(1, 2.25f, 3.5f, 4.75f, 5.0f);
  return scaled == 24.0 && reduced == 0.1875 && total == 16.5f ? 0 : 1;
}
