# the negative corpus

Each file here is a construct cprime does not accept today.  `tools/run.exe
-Gate negative` compiles each one and requires two things: a non-zero exit and a
coded, located diagnostic (`cprime: error CPRIME....`).  Never a crash, never a
silent acceptance.

A fold expression, `type_info` comparison, a const violation,
an ambiguous overload, a call with no matching overload, and an unbounded
template instantiation.  As a fence is removed (the construct starts working),
its case moves to `tests/cpp/` and a new fence is written here.
