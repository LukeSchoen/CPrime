# cprime

cprime is a C and C++17 compiler for 64-bit Windows. It builds `.obj` files and
`.exe` programs from C, C++, and assembly source.

![cprime status](status.svg)

## Use it

`cpc.exe` is a Clang/lld build of cprime included in the repository, so it can
be used immediately after cloning:

```powershell
.\cpc.exe hello.cpp -o hello.exe
.\cpc.exe main.cpp helper.s -o app.exe
```

cpc can build the next cprime itself:

```powershell
New-Item -ItemType Directory -Force build | Out-Null
.\cpc.exe -o build\cprime.exe src\pm.c
```

C and C++ builds include a preprocessor, standard headers, templates,
exceptions, RTTI, lambdas, `constexpr`, structured bindings, and class
template argument deduction. The assembler and linker handle `.s` and `.S`
files, inline assembly, and mixed C/C++/assembly builds. `-S` emits AT&T/GAS
assembly, `-Sbytes` emits exact section bytes, `-E` prints preprocessed source,
and `-pack` embeds the shipped headers in a copy of the compiler.

## Build cpc with Clang

Clang and lld are not included. With your own LLVM installation:

```powershell
powershell -ExecutionPolicy Bypass -File tools\build-clang.ps1 `
  -Clang C:\LLVM\bin\clang.exe -LldLink C:\LLVM\bin\lld-link.exe -Out cpc.exe
```

## Test

Build the test runner first:

```powershell
.\cpc.exe -o build\run.exe tools\run.cpp
```

Run these one at a time:

```powershell
build\run.exe -Gate core
build\run.exe -Gate explore
build\run.exe -Gate selfhost
```

Additional checks (`-Gate clang` expects `clang.exe` and `lld-link.exe` on `PATH`):

```powershell
build\run.exe -Gate clang
build\run.exe -Gate lib
powershell -ExecutionPolicy Bypass -File tools\cltests.ps1
```

## Current results

| Check | Result |
|---|---|
| Correctness gates | 23/23 core gate sections pass |
| Behavior corpus | 247/247: 15 C and 232 C++ cases |
| C++ oracle check | 220/220 verifiable cases match `cprime_old`; 12 are not buildable by it |
| CPrime census | 1641/2183 compile (75.2%); 1552/2183 link (71.1%) |
| Self-host | Pass: `cpc -> cprime1 -> cprime2 == cprime3`; 247/247 cases reproduced |
| CL regressions | 101/101 pass |
| Bundled `cpc.exe` | Clang/lld build, byte-identical self object, round trip passes |
| Self-compile median | 2.126 s for cpc-built cprime; 1.093 s for Clang-built `cpc.exe` (48.6% faster) |

cprime is licensed under the [MIT License](LICENSE).
