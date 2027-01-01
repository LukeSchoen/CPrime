# Task: finish C++17 compatibility without regressing size or speed

Work in `C:\Luke\Src\CPrime` on `main`. Read `AGENTS.md`, `compatibility.md`,
`gates.md`, `plan.md`, `tests/compat/README.md`, and `baseline/explore.txt`
before editing. The compatibility corpus is now vendored at
`tests/compat/features`; gates and census tools must use only this checkout.

## Goal

Reach 100% of the in-scope C++17 compatibility census:

- every C++17 pass row compiles with `-c`;
- every linkable C++17 row, including each complete `EXPECT_SOURCES` set,
  compiles and links;
- runnable rows agree with `EXPECT_EXIT` and `EXPECT_STDOUT`;
- C++20 coroutine, compile-only, platform-compile-only, and provider rows stay
  explicitly classified and are never silently dropped;
- raw census counts and the zero-loss baseline must never decrease.

The recorded local baseline is 1,633/2,161 C++17 compile rows and
1,558/2,118 link-set rows, with 528 compile rows and 560 link-set rows still
remaining. Treat `-Gate explore` and `tools/cppcensus.ps1` as the source of
truth rather than these historical figures.

## Constraints

- **Never invoke Clang, lld, a host-compiler build script, or any other
  non-CPrime toolchain unless the user explicitly requests it in the current
  turn. Do not spend compatibility turns on toolchain or speed detours.**
- Fix general compiler language, library, ABI, object, and linker mechanisms.
  Never edit, exclude, weaken, or special-case a corpus test to make it pass.
- Preserve exact diagnostics, object determinism, behavior goldens, the
  self-host fixpoint, and existing CL acceptance. Do not edit CL source.
- Keep compiler executable size and compile speed green. Record the current
  Windows Clang/lld `cpc.exe` size, the self-hosted compiler size, the Linux
  compiler size when available, and a serial 171-TU non-unity CPC OT build
  timing. Do not accept a change that trades away those measurements for
  compatibility coverage.
- Do not add threading or parallelism, use Unity, change toolchains, weaken
  checks, or introduce cross-run caches.
- Keep one coherent mechanism per change. Add a reduced regression for every
  mechanism fixed. Use focused subsets while iterating; do not repeatedly run
  the slow full suite. Use `build\run.exe -Gate cpp <substring>` for the owning
  behavior lane and compatibility `-Filter` cases for the affected feature;
  choose diagnostics/pedantic, ABI, template, or library checks according to
  the mechanism. Reserve broad gates for green milestones and replace tests
  that are too slow for this loop.
- Run compiler commands serially. Rebuild with the existing `cpc.exe` and the
  CPrime bootstrap described in `AGENTS.md`; never refresh the checked-in
  compiler with Clang/lld unless the user explicitly requests that exact action.

## Recovered state from the failed remote run

The remote run did not land its source edits. Inspect the local tree and
reimplement or recover them as needed:

- `-std=c++17` is required by 137 corpus rows; it should be accepted while
  newer unsupported standards remain explicitly rejected.
- `-funsigned-char` must change plain-char signedness, with its specialization
  behavior fenced by a focused regression.
- Floating literals with digit separators and hexadecimal exponents need
  correct constant values.
- Array and alias allocation/deallocation paths must construct and destroy
  elements correctly, including the corpus case that exposed missing
  destructors.
- Shipped `<cmath>`/`<cstdlib>` need type-preserving `abs`/`fabs` overloads.

After the remote run's partial fixes, its native compile sweep reported
1,636/2,161 C++17 rows with no timeouts. Verify every item locally before
claiming it.

## Execution order

1. Build the runner and establish fresh serial baselines:
   `build\run.exe -Gate explore`,
   `powershell -ExecutionPolicy Bypass -File tools\cppcensus.ps1 -Mode compile`,
   plus compiler-size and 171-TU speed measurements.
2. Group remaining failures by first diagnostic and by feature in
   `tests/compat/features`, following the mechanism order in `plan.md`.
3. Prefer the smallest general mechanism that moves multiple rows, after which
   run the focused rows and the affected existing `tests/cpp` cases.
4. After each coherent milestone, run a compile/link census subset or full
   census as appropriate, update `compatibility.md`, `plan.md`, and status
   measures only when warranted, and commit/push the green change. A push that
   changes any tracked measure is forbidden while `status.svg` is stale:
   update the measures at the top of `tools/status.c`, regenerate `status.svg`
   with the CPrime-built `build\status.exe`, and include both in the same
   commit.
5. Finish with `-Gate core`, `-Gate explore`, `-Gate selfhost`, the full
   compatibility census, and a dependency-certified 171-TU non-unity CPC OT
   build. Run `-Gate clang`, library/pedantic host gates, or any other
   non-CPrime toolchain only when the user explicitly requests it in the
   current turn. Report compiler sizes, before/after census counts, build
   timing, commits, and push status.

Do not stop at a partial count. Continue selecting and fixing verified
mechanisms until the C++17 compile and link sets are complete or a single
external blocker is proven and reported.
