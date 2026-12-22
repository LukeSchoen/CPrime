// The shipped <sys/stat.h> exposes the canonical CRT tag `struct _stat64`,
// whose layout is the object `_wstat64` writes.
#include <cstdio>
#include <sys/stat.h>

int main() {
  struct _stat64 status = {};
  status.st_mode = S_IFREG | S_IREAD;
  printf("%d %d\n", (int)sizeof(struct _stat64),
         (status.st_mode & S_IFREG) != 0);
  return sizeof(struct _stat64) == 56 &&
         (status.st_mode & S_IFREG) != 0 ? 0 : 1;
}
