// A float's sign bit is bit 31.  Toggling bit 63 leaves -x equal to +x and
// makes opposing flight controls rotate in the same direction.
extern "C" int printf(const char *, ...);

int main() {
  float rate = 4.0f;
  float dt = 1.0f / 120.0f;
  float left = rate * -1.68f * dt;
  float right = rate * 1.68f * dt;
  float up = rate * -1.2f * dt;
  float down = rate * 1.2f * dt;
  int ok = left < 0.0f && right > 0.0f && up < 0.0f && down > 0.0f;
  printf("%d\n", ok);
  return ok ? 0 : 1;
}
