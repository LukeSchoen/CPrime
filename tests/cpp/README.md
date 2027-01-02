# the C++ behaviour corpus

Each file here is a program whose behaviour is the test: what it prints and what
it returns. `tools/run.exe -Gate cpp` compiles each one with cprime, runs it, and
compares both against the golden recorded beside it under `tests/golden/cpp/`.
A filename substring selects a focused subset, for example `-Gate cpp constexpr`.

Each golden is reviewed before commit when a case is added or the specified
output changes. `-Gate cpp` compiles, links, and runs every case against that
golden. Goldens are written only by an explicit `-Gate cpp -Record` refresh;
recording the current compiler output without review is not an accepted
correctness check.

`-Gate goldens` checks that every case has a complete golden and no orphan
golden remains. The clause ledger in `tests/ledger.txt` maps each case to an
area in `compatibility.md`.
