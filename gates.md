# cprime gates

A gate is a command and a pass condition. A claim without a passing command is
not evidence. Gate commands write transient reports under `build/`; they do not
keep project history.

## Build

From the repository root:

```text
.\cpc.exe -o build\cprime.exe src\cprime.c
.\cpc.exe -o build\run.exe tools\run.cpp
```

`baseline/bootstrap.txt` pins the compiler, link set, and library commands. The
checked-in `cpc.exe` is the bootstrap compiler; it builds itself and the runner.

## Verification loop

The per-edit loop uses bounded, filtered checks:

```text
build\run.exe -Gate cpp <substring>
powershell -File tools\cppcensus.ps1 -Filter '<pattern>'
powershell -File tools\cppcensus.ps1 -ExplicitExpectations
```

`-Gate core` is the bounded milestone gate. It runs the build, lexer,
preprocessor, C/C++ behavior, templates, ABI, goldens, ledger, diagnostics,
shipped headers, allocation, object identity, and payload checks. Long
unfiltered gates are disabled and fail immediately instead of starting a long
run; the census script likewise refuses an unfiltered sweep. Full census
columns are run serially at green milestones.

## Census accounting

`tools\cppcensus.ps1` compiles every pass row under `tests\compat\features`,
links the runnable rows, and compares `EXPECT_EXIT`/`EXPECT_STDOUT` when
present. `-Mode compile|link|run` selects the column; `-Filter` selects rows.

- 22 rows carry `-fcoroutines` and are C++20; they are classified separately.
- 16 rows are compile-only and 18 are platform-compile-only.
- 25 rows are provider translation units referenced by other rows.
- 23 link rows compile multiple sources (`EXPECT_SOURCES` or companion files).

The raw census has 2183 pass rows and the zero-loss floors are 1471 compile,
1378 link, 0 timeouts, and 0 crashes. Neither raw column may decrease.

## Commands

| command | checks |
|---|---|
| `-Gate core` | bounded milestone set (all sections below) |
| `-Gate build` | G0.1-G0.3 |
| `-Gate pp` | G1.1 |
| `-Gate tokens` | G1.2 |
| `-Gate c` | G2.1 |
| `-Gate asm` | G2.5 mnemonic output, assembler, preprocessing, inline asm, mixed linking |
| `-Gate abi` | G2.3 |
| `-Gate obj` | G2.4 |
| `-Gate cpp` | G3.1, G5.2 (optional filename substring filter) |
| `-Gate why` | G3.2 |
| `-Gate negative` | G3.3 |
| `-Gate goldens` | G3.5 |
| `-Gate templates` | G4.1 |
| `-Gate 2phase` | G4.2 |
| `-Gate runaway` | G4.4 |
| `-Gate ledger` | G5.1 |
| `-Gate lib` | G5.3 |
| `-Gate reject` | G5.4 |
| `-Gate diagnostics` | G6.2 |
| `-Gate size` | G7.3 |
| `-Gate alloc` | G1.3 |
| `-Gate pack` | G9.1 |
| `-Gate list` | implemented gate names |

`-Record` rewrites a golden deliberately and is never used by a comparison run.
`-Calibrate` rewrites `baseline/rig.txt`; `-CountLines` reports source size.

Keep tiers separate while iterating:

- language and library regressions use filtered `-Gate cpp` plus matching
  `cppcensus.ps1 -Filter` rows;
- diagnostic work adds `-Gate diagnostics` or focused `-Gate reject` rows;
- ABI work adds the affected `-Gate abi` cases;
- template work adds filtered template cases before `-Gate templates`;
- shipped-header work uses the focused header case and `-Gate lib`.

Do not rerun unrelated tiers after a local edit. Replace a test that is too
slow for the per-edit path rather than charging it to every cycle.

## Pass conditions

### G0 - build

- G0.1: two consecutive builds are byte-identical, `cprime -h` exits 0, and the
  runner builds the expected artifact.
- G0.2: `baseline/bootstrap.txt` names one host command and one link set.
- G0.3: the build names `src/cprime.c` as its only translation unit.
- G0.4: calibration data exists in `baseline/rig.txt` (`-Calibrate`).

### G1 - preprocessor

- G1.1: every `tests/pp` output byte-matches `tests/golden/pp`.
- G1.2: token kind, spelling, and location match `tests/golden/tokens`.
- G1.3: one million preprocess tokens grow the arena in chunks, not per token.

### G2 - objects and C

- G2.1: every C case compiles, links, runs, and matches its golden.
- G2.2: `cprime -run` returns the program exit code and output.
- G2.3: every ABI vector matches its golden.
- G2.4: repeated object builds and compiler rebuilds are identical; batch
  compilation matches direct objects; template emission order is deterministic.
- G2.5: `-S` emits mnemonic assembly that reassembles and runs; `-Sbytes`
  round-trips section bytes; mnemonic `.s`, `.S`, and inline asm builds pass;
  `-x c|a|b|n`, stdin inputs, rejection of multiple `-S` inputs, and mixed
  C++/assembly modules are covered.

### G3 - C++ core

- G3.1: every C++ corpus case matches its committed golden.
- G3.2: `-why-expr` rows match the decision goldens.
- G3.3: every expected rejection exits nonzero with one coded, located
  diagnostic and no crash.
- G3.5: every `tests/cpp` case has a complete committed golden and no orphan
  golden remains.

### G4 - templates

- G4.1: every template-area case matches its golden.
- G4.2: two-phase pairs distinguish definition-time and instantiation-time
  binding.
- G4.3: SFINAE removes only immediate-context candidates.
- G4.4: runaway instantiation stops inside the step budget with the chain.

### G5 - C++17 and library

- G5.1: every compatibility area maps to a corpus test and every corpus test
  maps to an area (`tests/ledger.txt`).
- G5.2: the full C++17 behavior corpus matches its goldens.
- G5.3: every header listed in `compatibility.md` exists, compiles alone, is
  fenced or explicitly recorded as unfenced, and `include/` has no unlisted
  header.
- G5.4: every construct still owed is rejected with a specific diagnostic.

### G6 - robustness

- G6.2: every rejection has a code, location, and message.
- G6.3: no known approximation remains in the accepted language surface.

### G7 - size and speed

- G7.3: source-line and binary-size results are printed with no size ceiling.
- The status image records `cpc.exe` and self-built compiler size, source
  lines, and serial build times from `tools/status.c`.

### G8 - census

- G8.2: the census compiles, links, and runs the named CPrime subset with no
  crashes, and neither coverage column drops below its zero-loss baseline. The
  corpus lives at `tests/compat/features`; every C++17 source remains counted.

### G9 - payload

- G9.1: a packed image carries its headers, installs into an isolated directory,
  compiles without `-I`, runs, and rejects a modified payload.
- G9.2: the `libcprime` API gate waits on native shared-library output from
  CPrime and is not part of the current gate surface.

## Goldens and oracle

A behavior golden is committed expected output and exit status reviewed when
the case is added or its specified behavior changes. A golden may not be
blindly replaced by this compiler's output to hide a disagreement. `-Gate
goldens` checks that every local C++ behavior case has a complete golden with
no orphan files.
