// EXPECT_COMPILE_FAIL: 1
// EXPECT_COMPILE_ERROR: test_diagnostic_names_included_header.h:5
// A declaration saved from an included header is replayed after the include
// closes; the diagnostic used to name the including file with the header's
// line number ("file.cpp:5" for a five-line .cpp), or end of file.

#include "test_diagnostic_names_included_header.h"

int main()
{
  return 0;
}
