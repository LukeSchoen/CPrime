# the C behaviour corpus

Each file here is a program whose behaviour is the test: what it prints and what
it returns.  `tools/run.exe -Gate c` compiles each one with cprime, runs it, and
compares both against the golden recorded beside it under `tests/golden/c/`.

The goldens are recorded from cprime's own run and reviewed by hand; the oracle
that says what the program *should* do is the compiler's own behaviour checked
against CPrime for the same source, which is where the `oracle:` line in each
golden's header comes from.

Two details a reader should know:

- The exit code in a golden is the unsigned 32-bit value the operating system
  reports, so a program that returns -55 records `exit: 4294967236`.  It is the
  same number; the gate compares like with like.
- Every case in this directory was checked against CPrime's `cpc.exe` compiling
  the same source: same output, same exit code.  That comparison is a run, not a
  committed artifact, so it is repeated by hand when a case is added or a
  compiler change touches behaviour.
