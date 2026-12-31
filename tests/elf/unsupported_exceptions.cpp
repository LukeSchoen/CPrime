int main() {
  try {
    throw 1;
  } catch (...) {
    return 0;
  }
}
