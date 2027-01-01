#line 100
enum { source_line = __builtin_LINE() };
static_assert(source_line == 100);

int main() { return source_line != 100; }
