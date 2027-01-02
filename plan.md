# cprime plan

Destination: a small, fast C++17 compiler for Windows x64 with full C++17
language and library compatibility, a zero-loss compatibility census, correct
behaviour against the committed goldens, and a compiler source and binary that
stay fast to build. Unsupported constructs keep coded, located diagnostics;
C++20 and later stay out of set except where an accepted extension is fenced.

## Remaining work

### 1. Compatibility census closure

The vendored census at `tests/compat/features` has 2183 pass rows. The latest
serial run measures:

- 22 C++20 coroutine rows (`-fcoroutines`), classified separately;
- C++17 compile: 2159 / 2161 rows;
- C++17 link set: 2100 / 2102 rows;
- 16 compile-only, 18 platform-compile-only, 25 provider, and 23 multi-source
  rows;
- 31 explicit `EXPECT_EXIT`/`EXPECT_STDOUT` rows agree in run mode;
- the run column passes 1902 / 2102 rows; 198 rows return a different result
  from the expectation, 38 of them access-violation crashes;
- zero-loss floors: 1471 compile, 1378 link, 0 timeouts, 0 crashes.

The only two compile/link failures are
`Namespaces/pass/test_using_overload_address.cpp` and
`Namespaces/pass/test_using_overload_redeclaration.cpp`. Each includes a
provider from `tests/compat/integration/`, which was outside the imported
`tests/features` tree. Vendor those providers with provenance recorded in
`tests/compat/README.md`.

### 2. Runtime and library gaps

The 198 run-column divergences group by corpus area:

- 38 Templates (9 crash): specialization binding, static members, pack
  invocation, and capture-pack lowering.
- 29 Constructors: allocation lookup, anonymous-union and member
  initialization order, array and explicit-member initialization.
- 26 Exceptions (7 crash): unwind cleanup, catch conversions, and terminate
  boundaries.
- 24 Expressions, 18 OperatorOverloads, 14 Destructors (3 crash), 12 Classes,
  9 Includes (6 crash), 7 Cpp17Gaps (4 crash), and smaller groups in
  Declarations, Statements, Namespaces, All, MemberFunctions, Abi,
  StdConcurrency, and GnuExtensions.

`std::exception_ptr` lifetime and ownership remains a library gap:
`test_standard_exception_ptr_lifetime.cpp` still exits 1 because the handle
does not release the exception object when the last `exception_ptr` dies, and
`current_exception()` keeps returning the last caught handle after its handler
ends. The remaining mechanisms are recorded in `compatibility.md`.

### 3. Linux native target (experimental)

`tools/build-linux.sh` and `-target linux` build static x86-64 ELF executables
from defined source symbols. Remaining:

- [ ] Implement the Linux SysV function ABI and system-library/dynamic linking.
- [ ] Add ELF relocatable output and Linux exception handling with corpus tests.

### 4. Native shared-library output

- [ ] Emit `libcprime.dll` from CPrime itself and add the `lib-command` /
  `lib-host-command` entries to `baseline/bootstrap.txt`, so the G9.2 runtime
  library API gate can run.

## Verification loop

Run compiler commands serially. The per-edit loop is bounded:

```powershell
.\cpc.exe -o build\cprime.exe src\cprime.c
.\cpc.exe -o build\run.exe tools\run.cpp

build\run.exe -Gate cpp <substring>
powershell -ExecutionPolicy Bypass -File tools\cppcensus.ps1 -Filter '<pattern>'
```

At green milestones run `build\run.exe -Gate core` and the serial census
columns (`tools\cppcensus.ps1 -Filter '*.c*' -Mode compile|link|run`). Refresh
the measures at the top of `tools/status.c`, rebuild `build\status.exe` with
CPrime, regenerate `status.svg`, commit, and push `main`.
