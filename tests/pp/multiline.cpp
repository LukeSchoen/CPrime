// A function-like macro invocation whose argument list crosses a line end.
// This is valid C++ (a newline is whitespace), and mini's preprocessor used to
// expand a *line* at a time, so the list was cut in two and the invocation came
// back as CPRIME0012 `missing ')' in macro arguments`.  The bug was found when a
// `cprime_lex_emit(...)` call in cprime's own source was split across two lines.

#define ADD(a, b) ((a) + (b))
#define SUM3(a, b, c) ((a) + (b) + (c))
#define CALL(f, x) f(x)

int one = ADD(1,
              2);

int two = SUM3(1, 2,
               3);

int three = ADD(ADD(1,
                    2),
                3);

int four = SUM3(ADD(1, 2),
                ADD(3,
                    4),
                5);
