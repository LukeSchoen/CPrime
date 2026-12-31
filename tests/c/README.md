# the C behaviour corpus

Each file here is a program whose behaviour is the test: what it prints and what
it returns.  `tools/run.exe -Gate c` compiles each one with cprime, runs it, and
compares both against the golden recorded beside it under `tests/golden/c/`.

Each golden records the reviewed exit status and output expected for the case.
`-Gate c` compiles, links, and runs every case against that committed result;
recording current compiler output without review is not an accepted correctness
check.

Two details a reader should know:

- The exit code in a golden is the unsigned 32-bit value the operating system
  reports, so a program that returns -55 records `exit: 4294967236`.  It is the
  same number; the gate compares like with like.
- A behavior change is accepted only after the expected output is reviewed and
  the matching golden is updated deliberately.
