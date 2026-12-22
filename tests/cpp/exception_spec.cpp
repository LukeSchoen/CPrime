#include <exception>
#include <stdlib.h>

int reached;

static void terminate_now() { _Exit(reached == 17 ? 0 : 1); }

void old_style() throw() { reached = 17; throw 1; }

int main() {
  std::set_terminate(terminate_now);
  old_style();
  return 2;
}
