# C++17 compatibility corpus

The broad C++17 compatibility corpus is separate from the curated behavioral
suite in `tests/cpp`. Its 2,183 pass rows and categorized feature directories
are useful as a coverage census, but they are not a compiler oracle and do not
replace the committed behavior goldens.

The corpus is currently absent from this repository. Move the existing
`C++17Compatibility/tests/features` tree into this repository unchanged:

- destination: `tests/compat/features/`;
- preserve every source filename, feature directory, and leading `EXPECT_*`
  metadata line;
- move the complete corpus rather than a hand-picked subset, so raw counts and
  zero-loss floors remain comparable;
- record the corpus source, license or provenance, and any local modifications
  beside this file.

Do not fetch or execute another CPrime checkout to provide these files. The
compatibility suite must be vendor data in this repository. `-Gate explore`
reports `tests/compat/features` as missing until this move is completed.

`-Gate cpp` remains the correctness gate: each local behavior program is
compiled, linked, run, and compared with its committed output and exit golden.
The compatibility gate is the broader discovery census: each row records
compile and link coverage and optional runtime metadata.
