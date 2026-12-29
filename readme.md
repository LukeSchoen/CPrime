# pmini

`pmini` is a from-scratch C++17 compiler written in C99 for Windows x64. It
compiles from one translation unit with no IR, no borrowed compiler source, no
host runtime, and no dependency on a host C or C++ standard library.

`pmini` is licensed under the MIT License; see [LICENSE](LICENSE).

The goal is full compatibility with the C++17 language and library CPrime
accepts, faster compilation on the shared corpus, a zero-loss CPrime census,
and a byte-identical self-host fixpoint.

## Design

- The front end parses, resolves, and emits in one pass.
- Templates use captured-token replay and explicit overload/deduction tables.
- The backend emits x86-64 directly into PE/COFF objects.
- Missing C++17 features are coded diagnostics and owed work, never silent
  wrong answers.
- C++20 and later are outside the target and have explicit rejection fences.

See `architecture.md` for the data model and hot path, `compatibility.md` for
the language/library ledger, and `plan.md` for the completion sequence.

## Build

Run from this directory:

```text
..\cprime_old\cpc.exe -nostdlib -lkernel32 -O1 -o build\pmini.exe src\pm.c
..\cprime_old\cpc.exe -nostdlib -lkernel32 -O1 -o build\run.exe tools\run.cpp
```

`baseline/bootstrap.txt` records the authoritative compiler, flags, link set,
library build, and seed command.

### Clang host build

The same translation unit is standard C99 and can also be built with a
freestanding Clang/lld toolchain:

```powershell
powershell -File tools\build-clang.ps1
```

The script locates CPrime's bundled Clang by default, compiles `src/pm.c`
with strict C99, `-fno-builtin -ffreestanding`, and links `_start` against
`kernel32.lib` with `lld-link`. The Clang-only support symbols live in
`src/pm_clang_rt.h`; TCC uses the same fallback layer when it lowers a
loop-shaped operation to a support symbol.

## Test

```text
build\run.exe -Gate core
build\run.exe -Gate explore
build\run.exe -Gate seed
```

Run these serially. The first three are required for a complete verification;
the seed gate is also required after every compiler-source change.

Useful focused commands:

```text
build\run.exe -Gate cpp
build\run.exe -Gate asm
build\run.exe -Gate clang
build\run.exe -Gate lib
build\run.exe -Gate selfhost
build\run.exe -Gate size
powershell -File tools\cppcensus.ps1 -Filter 'test_atomic*'
```

The assembly surface has two explicit output modes and round-trips through
pmini:

```text
build\pmini.exe -S -o build\unit.s tests\asm\roundtrip.cpp
build\pmini.exe -c -o build\unit.obj build\unit.s
build\pmini.exe build\unit.obj -o build\unit.exe
build\pmini.exe -Sbytes -o build\bytes.s tests\asm\roundtrip.cpp
build\pmini.exe tests\asm\hello.s -o build\hello.exe
build\pmini.exe tests\asm\mixed_main.cpp tests\asm\mixed_add.s -o build\mixed.exe
build\pmini.exe tests\asm\macros_main.cpp tests\asm\macros.S -o build\macros.exe
build\pmini.exe -E tests\asm\macros.S -o build\macros.i
build\pmini.exe -S tests\asm\macros.S -o build\macros.s
build\pmini.exe -x a tests\asm\typed_add.src -x n tests\asm\mixed_main.cpp -o build\typed.exe
type tests\asm\hello.s | build\pmini.exe -x a - -o build\stdin.exe
```

`-S` records mnemonics directly in the x64 instruction-emission path and emits
AT&T/GAS text; the recorder is disabled for ordinary compilation. `-Sbytes`
emits the byte-exact section/relocation vocabulary used to verify exact round
trips. The built-in x86-64 assembler handles GPR, scalar/x87/SSE/MMX operands,
prefixes, branch relaxation, RIP-relative addressing, labels and expressions,
and the directives used by real assembly sources. `.s`/`.asm` are raw
assembly, while `.S` runs through pmini's preprocessor for macros,
conditionals, and includes. `-E` preprocesses source and assembly inputs to
stdout or `-o <file>` (`-o -` keeps stdout). `-x c|a|b|n` selects C,
preprocessed assembly, binary/link input, or extension detection for the inputs
that follow; `-` reads an input from stdin. The driver compiles C/C++ and
assembly inputs as separate modules and links them together; GNU inline and
file-scope asm use the same assembler.

`-Record` deliberately replaces a golden and is not part of normal testing.

## Layout

```text
AGENTS.md          working rules and commands
plan.md            phases and completion conditions
gates.md           commands, pass conditions, and current blocker
architecture.md    compiler model and invariants
compatibility.md   clause ledger, shipped headers, measured gaps
baseline/          pinned build/rig data and CPrime exploration manifest
include/           headers carried by a packed compiler image
seed/              pinned TCC host, support files, and C bootstrap gate inputs
sdk/               runtime code-generation API and host
src/               compiler source, included by the single src/pm.c unit
tests/             C, C++, preprocessing, ABI, template, and negative corpora
  golden/          committed expected outputs
tools/run.cpp      gate and measurement runner
```

`build/` is disposable command workspace. It contains compiled tools, temporary
inputs, and transient gate reports; it is not a project log or historical
record.

## Current state

The behavior, library, self-host, payload, and oracle gates are exercised by the
three required tiers. The current census covers 1607 compiles and 1519 links
out of 2183 CPrime pass-test rows, with zero timeouts and zero crashes.

The same compiler source is standard C99 and has a freestanding Clang build
path. `-Gate clang` rebuilds it as C99 with Clang/lld and confirms that the
CPrime-built and Clang-built compilers emit byte-identical objects; on the
current checkout the self-compile median is 2.44 s for the CPrime-built
compiler and 1.10 s for the Clang-built compiler.

The current CL replacement probe compiles all 171 of the 171 Release x64
manifest units directly with zero failures and zero crashes. The current
CodeClip-selected Release x64 graph (70 translation units) builds and links end
to end through `Modes\PM.exe`, producing `common.lib` and `Model Viewer.exe`;
the PM-linked executable starts Racer and stays live; the broader behavior and
timing comparison gate is still owed. `tools/clsweep.ps1` reproduces
the direct manifest sweep and `tools/cltests.ps1` runs the reduced CL
regressions. The ordered work is in `plan.md`. CL remains an acceptance target,
not a dependency of the normal gate suite.

The remaining language/library work is listed in `compatibility.md` and is
measured directly by `-Gate explore`.
