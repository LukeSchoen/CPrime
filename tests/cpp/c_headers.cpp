// Both spellings of the C headers.  The standard keeps `<stdlib.h>` and
// `<cstdlib>` (and the same for the other C headers), and real code - including
// most of CPrime's conformance corpus - includes the C one.  cprime shipped only
// the C++ spellings until the G8.3 census showed 101 files failing on the `.h`
// ones, so this case is the proof that both work and that they are the same
// declarations.
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <limits.h>
#include <math.h>

// The C++ spellings of the same headers, in the same unit: the guards must not
// clash and the names must be the same ones.
#include <cstddef>
#include <cstring>
#include <cstdlib>

int main() {
  size_t n = strlen("hello");                 // <string.h> and <cstring>
  int32_t v = (int32_t)n;                     // <stdint.h>
  char buf[32];
  sprintf(buf, "%d", v);                      // <stdio.h>
  int up = toupper(buf[0]);                   // <ctype.h>
  void* p = malloc(16);                       // <stdlib.h>
  free(p);
  int big = (int)(CHAR_BIT + INT_MAX % 7);    // <limits.h>
  double r = sqrt(16.0);                      // <math.h>
  printf("%d %s %d %d %d %d\n", (int)n, buf, up, big, (int)r,
         (int)sizeof(ptrdiff_t));
  return 0;
}
