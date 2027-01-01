// EXPECT_LINK_FAIL: 1
// EXPECT_COMPILE_ERROR: (referenced by
// A link that cannot resolve a symbol must name the input that referenced it,
// not only the mangled name.  With the gated container bodies that name is the
// only clue about which unit still needs the define covering the member it
// uses, and without it the reference has to be found by scanning objects.

extern int absent_provider(int);

int main()
{
  return absent_provider(1);
}
