// A GNU statement expression - `({ ... })` - is a construct CPrime accepts and
// cprime does not model yet, so it is a located diagnostic rather than a crash
// or a silent acceptance (G3.3, G6.1).  It is the remaining gap in CPrime's
// `test_statement_expression_short_circuit_lifetime.cpp`; the file's other
// shape, `enabled && (Guard(), 3)`, now compiles (`tests/cpp/paren_comma.cpp`).
int work() { return 7; }

int main() { return ({ int value = work(); value; }); }
