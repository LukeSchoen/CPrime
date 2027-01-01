// EXPECT_EXIT: 0
// EXPECT_COMPILE_ARGS: -Werror
// <process.h> claims _CRT_TERMINATE_DEFINED, so <stdlib.h> skips its own copy
// of that block.  Both headers have to declare the same names in it, including
// the C99 `_Exit`, or a translation unit that sees <process.h> first loses the
// name entirely and <cstdlib>'s `using ::_Exit;` fails to compile.
// SDL_thread.h includes <process.h> ahead of everything else, which is how
// CL's clWindow.cpp reached it.
#include <process.h>
#include <cstdlib>

int main()
{
  void (*standard_exit)(int) = std::_Exit;
  void (*global_exit)(int) = ::_Exit;
  if (standard_exit != global_exit) return 1;
  void (*standard_process_exit)(int) = std::exit;
  void (*global_process_exit)(int) = ::exit;
  if (standard_process_exit != global_process_exit) return 2;
  void (*standard_abort)(void) = std::abort;
  void (*global_abort)(void) = ::abort;
  if (standard_abort != global_abort) return 3;
  return 0;
}
