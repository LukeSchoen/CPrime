# cprime

cprime is a from-scratch C and C++17 compiler for Windows x64, written in C99
as one freestanding translation unit. It emits PE/COFF objects and Windows
executables without an IR. Compiler builds link only against kernel32.

## Supported surface

- C and the C++17 language and library surface tracked in
  [compatibility.md](compatibility.md).
- A C preprocessor and C++ front end with templates, overload resolution,
  two-phase lookup, SFINAE, exceptions, RTTI, lambdas, constant evaluation,
  structured bindings, CTAD, and virtual inheritance.
- A direct x86-64 backend, PE/COFF writer and linker, and built-in assembler.
  `-S` emits AT&T/GAS text, `-Sbytes` emits exact section bytes, and `.s`,
  `.S`, C, and C++ inputs can be assembled and linked together.
- Self-hosting, a payload mode that embeds shipped headers (`-pack`), and an
  in-process code-generation library (`sdk/cprime.h` / `libcprime.dll`).

C++20-only constructs are outside the target. Remaining C++17 gaps and explicit
rejection fences are recorded in compatibility.md.

## Build

From this directory, with [cprime_old](../cprime_old) beside it:

```powershell
New-Item -ItemType Directory -Force build | Out-Null
..\cprime_old\cpc.exe -nostdlib -lkernel32 -O1 -o build\cprime.exe src\pm.c
..\cprime_old\cpc.exe -nostdlib -lkernel32 -O1 -o build\run.exe tools\run.cpp
```

The compiler can also be built as freestanding C99 with Clang/lld:

```powershell
powershell -ExecutionPolicy Bypass -File tools\build-clang.ps1
```

The pinned compiler, runner, library, and TCC seed commands are in
[baseline/bootstrap.txt](baseline/bootstrap.txt).

## Test

Run the required gates serially:

```powershell
build\run.exe -Gate core
build\run.exe -Gate explore
build\run.exe -Gate selfhost
build\run.exe -Gate seed
```

Available host-toolchain checks:

```powershell
build\run.exe -Gate clang
build\run.exe -Gate lib
powershell -ExecutionPolicy Bypass -File tools\cltests.ps1
```

`build\run.exe -Gate list` prints all implemented gates. `-Record` replaces a
reviewed golden, and `-Calibrate` rewrites `baseline/rig.txt`; neither is part
of a normal test run.

## Current measures

- `-Gate core` passes the committed correctness corpora, including 15/15 C
  cases and 232/232 C++ cases, preprocessor and token goldens, ABI, template,
  two-phase, negative, diagnostic, payload, and library checks. The `cpc`
  oracle independently reproduced 220 of 232 C++ goldens; the remaining 12
  were reported as not verifiable because `cpc` could not build them.
- `-Gate explore` passes the 60-case named subset. The CPrime census compiles
  1641 of 2183 pass rows and links 1552, with zero timeouts and zero crashes.
- `-Gate selfhost` passes with byte-identical `cprime2` and `cprime3` images;
  the self-built compiler reproduced all 247 corpus cases.
- `-Gate seed` passes independently of CPrime: checked-in TCC builds `cprime1`,
  the chain reaches a byte-identical `cprime2 == cprime3`, and `cprime2`
  reproduces all 247 corpus cases.
- `-Gate clang` passes. The strict C99 Clang/lld build emits an object
  byte-identical to the `cprime_old`-built compiler for `src/pm.c` and runs a
  compiled round trip. Current self-compile medians are 1.663 s for the
  `cprime_old`-built compiler and 1.096 s for the Clang-built compiler.

The behavior goldens live under `tests/golden/`, the language and header ledger
is `compatibility.md`, and `build/` is disposable command output.

cprime is licensed under the MIT License; see [LICENSE](LICENSE).
