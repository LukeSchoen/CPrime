int main() {
  struct Throws {
    Throws() { throw 17; }
  };
  try { Throws value; }
  catch (int value) { return value == 17 ? 0 : 1; }
  return 2;
}
