# cprime gates

A gate is a command and a pass condition. A claim without a passing command is
not evidence. Gate commands write transient reports under `build/`; they do not
write project logs or maintain historical run records.

## Build the runner

From the repository root:

```text
.\cpc.exe -o build\cprime.exe src\cprime.c
.\cpc.exe -o build\run.exe tools\run.cpp
```

The exact compiler, link set, and library commands are pinned in
`baseline/bootstrap.txt`. The checked-in `cpc.exe` is a Clang/lld build and
uses itself as the bootstrap compiler.

## Verification tiers

The routine loop uses bounded, filtered checks only:

```text
build\run.exe -Gate cpp <substring>
powershell -File tools\cppcensus.ps1 -Filter '<pattern>'
powershell -File tools\cppcensus.ps1 -ExplicitExpectations
```

Unfiltered long runs are quarantined in the disabled pedantic tier. `-Gate
pedantic` reports the quarantine; direct `clang`, `explore`, `libapi`, and
`selfhost` gate names fail immediately instead of starting a long run.
`cppcensus.ps1` likewise refuses an unfiltered suite. These checks are kept as
explicit milestone infrastructure, never routine verification.

`core` contains the bounded build, lexer, preprocessor, C/C++ behavior,
templates, ABI, goldens, ledger, diagnostics, shipped headers, allocation,
object identity, and payload checks. The runtime library API gate waits on
native CPrime shared-library output. Long fuzz, timing, memory,
preprocessing-speed and profiling runs are not part of the gate surface.

The behavioral CPrime census is a separate serial check. It compiles each pass
row, links runnable single-source cases, and compares their exit status and
stdout with the row's `EXPECT_EXIT`/`EXPECT_STDOUT` metadata:

```text
powershell -File tools\cppcensus.ps1 -CasesRoot 'C:\path\to\CPrime\tests\compat\features'
powershell -File tools\cppcensus.ps1 -Filter 'test_filesystem*'
powershell -File tools\cppcensus.ps1 -ExplicitExpectations
```

Rows carrying `-fcoroutines` are C++20 and reported separately. Rows requiring a
link library outside the kernel32-only contract are compile-checked and marked
`platform-compile-only`. Multi-source rows compile every source in
`EXPECT_SOURCES` and link the complete object set as one program. Translation
units referenced only as providers are compiled but are not counted as failed
standalone links.

The raw `-Gate explore` columns retain all 2183 pass-test rows. Its link column
withholds 65 rows: 18 compile-only cases, four platform-compile-only cases, 22
C++20 coroutine rows, and 21 provider translation units. The applicability
denominators and their exact buckets are recorded in `compatibility.md` and
controlled by `plan.md` under "C++17 coverage closure". A link percentage is
only a C++17 target when its denominator contains linkable C++17 rows;
compile-only and C++20 rows may not be used to lower or inflate that target.

## Commands

| command | checks |
|---|---|
| `-Gate build` | G0.1-G0.3 |
| `-Gate pp` | G1.1 |
| `-Gate tokens` | G1.2 |
| `-Gate c` | G2.1 |
| `-Gate asm` | G2.5 mnemonic export, assembler, preprocessing, inline asm, mixed linking |
| `-Gate abi` | G2.3 |
| `-Gate obj` | G2.4 |
| `-Gate clang` | G2.6 standard C99 Clang host build and speed |
| `-Gate cpp` | G3.1, G5.2 |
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
| `-Gate selfhost` | G8.1 |
| `-Gate explore` | G8.2 |
| `-Gate pack` | G9.1 |
| `-Gate libapi` | G9.2 |

`-Record` rewrites a golden deliberately and must not be used by a comparison
run. `-Calibrate` rewrites `baseline/rig.txt`; `-CountLines` reports source
size; `-Gate list` prints the implemented command list.

For the fast change loop, `-Gate cpp <substring>` runs only C++ behavior cases
whose filename contains that substring (for example `constexpr`, `aggregate`,
or `member_pointer`). Run the focused category plus the affected compatibility
rows for each edit. Reserve the unfiltered `-Gate cpp`, `-Gate core`,
`-Gate explore`, and `-Gate selfhost` commands for milestone checks.

Keep test tiers separate while iterating:

- language and library regressions use filtered `-Gate cpp` plus matching
  `cppcensus.ps1 -Filter` rows;
- diagnostic work adds `-Gate diagnostics` or the focused `reject` rows;
- ABI work adds the affected `-Gate abi` cases;
- template work adds filtered template cases before a coherent
  `-Gate templates` milestone run;
- shipped-header work uses its focused header case and selects host library or
  pedantic checks only when `AGENTS.md` permits them.

Do not rerun unrelated test tiers after a local edit. Replace a test that is
too slow for the per-edit path rather than repeatedly charging it to every
cycle.

## Pass conditions

### G0 - build

- G0.1: two consecutive builds are byte-identical, `cprime -h` exits 0, and the
  runner builds the expected artifact.
- G0.2: `baseline/bootstrap.txt` names one host command and one link set.
- G0.3: the build names `src/cprime.c` as its only translation unit.
- G0.4: calibration data exists in `baseline/rig.txt`.

### G1 - preprocessor

- G1.1: every `tests/pp` output byte-matches `tests/golden/pp`.
- G1.2: token kind, spelling, and location match `tests/golden/tokens`.
- G1.3: one million preprocess tokens grow the arena in chunks, not per token.

### G2 - objects and C

- G2.1: every C case compiles, links, runs, and matches its golden.
- G2.2: `cprime -run` returns the program exit code and output.
- G2.3: every ABI vector matches the host ABI golden.
- G2.4: repeated object builds and compiler rebuilds produce identical objects;
  multi-job batch compilation matches direct objects, and out-of-line template
  instance emission order is deterministic.
- G2.5: `-S` emits mnemonic AT&T assembly from the instruction-emission path
  and a wide C++ shape corpus reassembles and runs; `-Sbytes` round-trips
  section bytes exactly; a mnemonic `.s` file links and runs; a representative
  assembler regression covers directives, expressions, relaxation, RIP-relative
  addressing, GPR/scalar/MMX/SSE, and prefixes; `.S` macros, conditionals, and
  includes are preprocessed and support `-E` output, `-S` text, and `-Sbytes`;
  GAS comments, unsuffixed mnemonics, GNU named variadic macros, and `#line`
  macro expansion are accepted; `-x c|a|b|n`, stdin files/pipes, and rejecting
  multiple `-S` inputs are covered; C++ and assembly inputs link together as
  modules; general inline and file-scope asm use the assembler and pass
  regressions.
- G2.6: the same `src/cprime.c` builds as freestanding C99 with Clang/lld, emits
  byte-identical objects to the cpc-built compiler, runs a round-tripped
  program, and reports a faster self-compile median. The checked-in `cpc.exe`
  identifies as a Clang/lld build, matches a fresh Clang self object, runs the
  round trip, and self-compiles faster than the cpc-built compiler.

### G3 - C++ core

- G3.1: every C++ corpus case matches its committed golden.
- G3.2: `-why-expr` rows match the decision goldens.
- G3.3: every expected rejection exits nonzero with one coded, located
  diagnostic and no crash.
- G3.5: every `tests/cpp` case has a complete committed golden and no orphan
  golden remains. Behavioral agreement is enforced by G3.1.

### G4 - templates

- G4.1: every template-area case matches its golden.
- G4.2: the two-phase pairs distinguish definition-time and instantiation-time
  binding exactly as declared.
- G4.3: SFINAE removes only candidates failing in the immediate context and
  selects the expected overload.
- G4.4: runaway instantiation stops inside the step budget with the chain.

### G5 - C++17 and library

- G5.1: every compatibility area maps to a corpus test and every corpus test
  maps to a compatibility area.
- G5.2: the full C++17 corpus, including exceptions, RTTI, lambdas, constant
  evaluation, structured bindings, and library cases, matches the goldens.
- G5.3: every header listed in `compatibility.md` exists, compiles alone, is
  fenced or explicitly recorded as unfenced, and `include/` has no unlisted
  header.
- G5.4: every construct still owed is rejected with a specific diagnostic.

### G6 - robustness

- G6.2: every rejection has a code, location, and message.
- G6.3: no known approximation remains in the accepted language surface.

### G7 - performance

- G7.3: source-line and binary-size results are printed with no size ceiling.

### G8 - bootstrap and coverage

- G8.1: the checked-in `cpc.exe` builds `cprime1`, `cprime1` builds `cprime2`,
  `cprime2` builds `cprime3`, `cprime2 == cprime3`, and the self-built compiler
  reproduces corpus goldens.
- G8.2: the named CPrime subset compiles, divergences name their clause, the
  census has no crashes, and neither coverage column drops below its zero-loss
  baseline. The compatibility corpus lives at `tests/compat/features`.

`-Gate core` includes G2.5. `-Gate clang` is an optional host-toolchain gate
because it depends on a user-provided Clang/lld installation; it also verifies
the checked-in Clang/lld `cpc.exe`.

The raw G8.2 floor remains mandatory while coverage work proceeds. The gate
must also report and protect:

- C++17 compilation over every C++17 translation unit, including compile-only
  and multi-source sources;
- C++17 linking over every linkable single-source case and every
  `EXPECT_SOURCES` object set;
- separate totals for compile-only, platform-compile-only, multi-source,
  provider, C++20 coroutine, timeout, and crash rows;
- the unchanged raw 2183-row census and the zero-loss floors.

A provider translation unit is not a failed standalone link. A multi-source
case passes only when every listed source compiles and the object set links
into a program. No accounting change may remove an in-scope C++17 source from
the compile column.

### G9 - payload and API

- G9.1: a packed image carries its headers, installs into an isolated directory,
  compiles without `-I`, runs, and rejects a modified payload.
- G9.2: `libcprime` compiles an in-memory source, links it in-process, calls the
  result, supports a host callback, writes a runnable executable, and matches
  its export declarations. Native shared-library output is still an owed
  CPrime feature; the gate must report that blocker rather than borrowing
  another compiler.

## Goldens and oracle

A behavior golden is committed expected output and exit status reviewed when
the case is added or its specified behavior changes. A golden may not be
blindly replaced by this compiler's output to hide a disagreement. Every future
compiler run is compared against the committed golden, and `-Gate goldens`
checks that every local C++ behavior case has a complete golden with no orphan
files.

