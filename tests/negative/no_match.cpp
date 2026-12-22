// No overload accepts the argument: a located diagnostic, not a bad call.
struct Thing { int v; };
int takes(int) { return 1; }

int main() { Thing t; return takes(t); }
