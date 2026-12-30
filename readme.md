# cprime

cprime is a C and C++17 compiler for 64-bit Windows. It builds `.obj` files and
`.exe` programs from C, C++, and assembly source.

![cprime status](status.svg)

## Use it

`cpc.exe` is a ready-to-use build of cprime included in this repository, so it
can be used immediately after cloning:

```powershell
.\cpc.exe hello.cpp -o hello.exe
.\cpc.exe main.cpp helper.s -o app.exe
```

C and C++ builds include a preprocessor, standard headers, templates,
exceptions, RTTI, lambdas, `constexpr`, structured bindings, and class
template argument deduction. The assembler and linker handle `.s` and `.S`
files, inline assembly, and mixed C/C++/assembly builds. `-S` emits AT&T/GAS
assembly, `-Sbytes` emits exact section bytes, `-E` prints preprocessed source,
and `-pack` embeds the shipped headers in a copy of the compiler.

## Build

cprime is self-hosting. Build the next compiler with the included `cpc.exe`:

```powershell
New-Item -ItemType Directory -Force build | Out-Null
.\cpc.exe -o build\cprime.exe src\pm.c
```

Other C compilers can build cprime from `src/pm.c` as well.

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
build\run.exe -Gate lib
```

## Current measures

| Measure | Current |
|---|---|
| Source size | 49,347 lines |
| cpc-built compiler image | 3.37 MB |
| Bundled `cpc.exe` | 1.14 MB |
| C++17 census | 1641/2183 compile (75.2%); 1552/2183 link (71.1%) |
| Self-host | Byte-identical `cprime2 == cprime3` fixpoint |

cprime is licensed under the [MIT License](LICENSE).
