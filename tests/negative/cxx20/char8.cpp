// C++20's `char8_t` is out of set: a located diagnostic.
int main() {
  char8_t c = u8'a';
  return c == u8'a' ? 0 : 1;
}
