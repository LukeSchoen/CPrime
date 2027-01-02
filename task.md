# Task: finish C++17 compatibility

Work in `C:\Luke\Src\CPrime` on `main`. `plan.md` lists what is left in order,
`compatibility.md` holds the ledger and remaining gaps, and `gates.md` has the
commands.

## Goal

Close the remaining C++17 coverage in the vendored census at
`tests/compat/features`:

- every C++17 pass row compiles with `-c`;
- every linkable C++17 row, including each complete `EXPECT_SOURCES` set, links;
- runnable rows agree with `EXPECT_EXIT` and `EXPECT_STDOUT`;
- C++20 coroutine, compile-only, platform-compile-only, and provider rows stay
  explicitly classified and are never dropped;
- raw census counts and the zero-loss baseline never decrease.

Current state (serial census against `build\cprime.exe`): 2159 / 2161 C++17
rows compile and 2100 / 2102 link. The only two failures are
`Namespaces\pass\test_using_overload_address.cpp` and
`Namespaces\pass\test_using_overload_redeclaration.cpp`, which include
provider sources under `tests\compat\integration\` that were not vendored.
The run column passes 1902 / 2102 rows; 198 rows return a different result
from the expectation (38 of them crash) and are grouped in `plan.md`.
`build\run.exe -Gate core` passes in full.

## Constraints

- Never invoke Clang, lld, `tools/build-clang.ps1`, a host-compiler build
  script, or any other non-CPrime toolchain unless the user explicitly requests
  that action in the current turn. Build with the checked-in `cpc.exe` and the
  CPrime self-host bootstrap only.
- Fix general compiler language, library, ABI, object, and linker mechanisms.
  Never edit, exclude, weaken, or special-case a corpus test.
- Preserve goldens, the zero-loss census floor, object determinism, and the
  size and build-time measures. No threading, Unity, toolchain switch, or
  cross-run cache.
- Keep one coherent mechanism per change and add a reduced regression under
  `tests/`.
- Routine loop: focused `build\run.exe -Gate cpp <substring>` and
  `tools\cppcensus.ps1 -Filter '<pattern>'`; reserve `-Gate core` and a serial
  census for green milestones.

## Done rule

After a green milestone: run `-Gate core` and the affected census column;
refresh the measures at the top of `tools\status.c`, rebuild `build\status.exe`
with CPrime, regenerate `status.svg`, commit both files, push `main`, and
confirm the working tree is clean and synced.
