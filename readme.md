# cprime

cprime is an ASM, C, and C++17 compiler for Windows x64.

![cprime goal status](status.svg)

## Use it

`cpc.exe` is included and ready to run:

```powershell
.\cpc.exe hello.cpp -o hello.exe
.\cpc.exe main.cpp helper.s -o app.exe
```

One command handles preprocessing, compilation, assembly, and linking. Windows
x64 C and C++ builds support standard headers, templates, exceptions, RTTI,
lambdas, `constexpr`, structured bindings, and class template argument deduction.
The assembler handles `.s` and `.S` files, inline assembly, and mixed-language
builds. `-S` emits AT&T/GAS assembly, `-E` prints preprocessed source, and
`-pack` embeds the shipped headers in a copy of the compiler.

## Build

cprime builds itself with the included `cpc.exe`:

```powershell
New-Item -ItemType Directory -Force build | Out-Null
.\cpc.exe -o build\cprime.exe src\cprime.c
```

Clang/lld can build `src/cprime.c` as well.

On Linux, build the native-hosted compiler and produce static x86-64 ELF
executables with:

```sh
sh tools/build-linux.sh
build/cprime-linux -target linux -o build/hello.elf hello.cpp
sh tools/test-linux.sh
```

The initial Linux target supports statically defined symbols in standalone
executables, including multi-source builds. ELF object output, system-library
linking, and CPrime's Windows x64 calling convention are not yet compatible
with the Linux SysV ABI. Exception handling is diagnosed as unsupported on
this target.

## Test

Build the test runner:

```powershell
.\cpc.exe -o build\run.exe tools\run.cpp
```

Run the gates one at a time:

```powershell
build\run.exe -Gate core
build\run.exe -Gate explore
build\run.exe -Gate selfhost
build\run.exe -Gate lib
```

The full compatibility census reads the vendored corpus at
`tests\compat\features`; no second CPrime checkout is required. Its layout and
provenance are recorded in [`tests/compat/README.md`](tests/compat/README.md).
`-Gate cpp` is the behavioral correctness gate and depends only on the checked-in
tests and goldens.

cprime is licensed under the [MIT License](LICENSE).
