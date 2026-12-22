// The shipped C-library headers: <cstring>, <cstdlib>, <climits>, <cctype>,
// <cmath>.  A large program includes these constantly, so they are part of the
// compatibility surface even though they carry no template machinery.
#include <cstring>
#include <cstdlib>
#include <climits>
#include <cctype>
#include <cmath>
#include <cstdio>

int main() {
  const char* s = "hello";
  printf("%d %d\n", (int)strlen(s), strcmp(s, "hello"));

  char buf[16];
  memcpy(buf, s, strlen(s) + 1);
  buf[0] = 'H';
  memset(buf + 1, 'e', 1);
  printf("%s %d\n", buf, (int)strlen(buf));

  printf("%d %d\n", abs(-7), atoi("123"));
  printf("%d %d %d\n", INT_MAX, INT_MIN, CHAR_BIT);
  printf("%d %d %d\n", isdigit('7') ? 1 : 0, isalpha('x') ? 1 : 0,
         toupper('a'));

  printf("%d\n", (int)std::sqrt(81.0));
  return 0;
}
