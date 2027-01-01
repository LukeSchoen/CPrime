// EXPECT_COMPILE_FAIL: 1
// The error is raised while ReplayedBody<int>::broken's saved body (from the
// header) is replayed here; the report must carry the header file and line.
#include "replayed_header_diagnostic.h"
int main() { ReplayedBody<int> body; return body.broken(); }
