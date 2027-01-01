# cprime

`cprime` is a from-scratch C++17 compiler written in C99 for Windows x64. It is
built as one translation unit with no IR, borrowed compiler source, or host
runtime. The target is the C++17 language and library CPrime accepts, with faster
compilation and a self-host fixpoint.

## HARD BAN: NON-CPRIME TOOLCHAINS

Never invoke Clang, lld, `tools/build-clang.ps1`, a host-compiler build script,
or any other non-CPrime compiler, linker, or toolchain unless the user
explicitly requests that exact action in the current turn. Never spend C++17
compatibility work on host-toolchain setup, installation, investigation, or
speed detours. Build the compiler with the existing CPrime binary and
self-host bootstrap only. This rule overrides every host-toolchain or
host-built-binary instruction elsewhere in this repository.

## Source of truth

- `plan.md`: current phases and completion conditions.
- `gates.md`: exact commands and pass conditions.
- `architecture.md`: compiler model and invariants.
- `compatibility.md`: language/library ledger, shipped headers, and owed work.
- `tests/compat/README.md`: layout, scope, and provenance of the in-repository
  C++17 compatibility corpus.
- `readme.md`: build, test, and repository overview.

Do not create or depend on `build/log.md`, run histories, review queues, or
snapshot copies. Gate reports under `build/` are transient command output, not
project history.

## Work rules

- Keep the whole C++17 target. Missing features stay owed and receive a coded,
  located diagnostic; they are not removed from scope to improve a number.
- Preserve behavior goldens, oracles, compatibility entries, corpus fences, and
  the zero-loss census baseline.
- When a production C or C++ consumer finds a valid construct that CPrime
  rejects or miscompiles, fix the missing language, library, linkage, or runtime
  mechanism in CPrime. Do not alter, weaken, exclude, or shim the consumer to
  evade a compiler gap; add a reduced compiler test that proves the fix.
- Keep compiler verification self-contained. CPrime gates must use the current
  compiler, committed goldens, and files in this repository. Do not depend on a
  second CPrime checkout, historical compiler binary, or external test tree.
- Land one coherent mechanism at a time and prove it with the affected corpus
  or census work, not by inspection alone.
- Keep the edit loop fast and focused. After an edit, run the new/reduced
  regression and the affected compatibility rows (`-Gate cpp <substring>` and
  `cppcensus.ps1 -Filter <pattern>`). Select the matching tier instead of
  rerunning everything: diagnostics/pedantic checks for diagnostic changes,
  ABI/template checks for those mechanisms, and library/header checks for
  shipped headers. Reserve full `core`, `explore`, census, and self-host runs
  for coherent milestones. Remove or replace tests that are too slow for the
  per-edit path instead of charging them to every cycle.
- Run compiler and gate commands serially.
- After compiler-source changes, run the affected tests, `-Gate core`,
  `-Gate explore`, and `-Gate selfhost`. Run host-toolchain checks such as
  `-Gate pedantic`, `-Gate clang`, and `-Gate lib` only when the user explicitly
  requests them in the current turn.
- Do not rebuild the checked-in `cpc.exe` with Clang/lld unless the user
  explicitly requests it in the current turn. After compiler-source changes,
  use the CPrime self-host bootstrap instead.
- **HARD RULE: PUSH REQUIRES A CURRENT STATUS IMAGE.** Never commit or push a
  change that affects any tracked goal measure while `status.svg` still shows
  older census, link, CL, or gate results. Before every such push, refresh the
  measures from a reviewed serial census/gate run, update the constants at the
  top of `tools/status.c`, build `build\status.exe` with CPrime, run it to
  regenerate `status.svg`, and include both `tools/status.c` and `status.svg`
  in the same commit. A push with a stale status image is incomplete work and
  must not be handed back.
- Keep a green cycle committed and pushed. After work is green, commit it and
  push `main` to `origin/main`; before handoff, verify the working tree is clean
  and the branch is synced. If work cannot proceed, name the single blocker
  directly and continue with independent work.

## Build

Run from this directory:

```text
.\cpc.exe -o build\cprime.exe src\cprime.c
.\cpc.exe -o build\run.exe tools\run.cpp
```

The checked-in `cpc.exe` was produced by a Clang/lld build. Do not rebuild it
with Clang/lld under the hard ban above; that historical build command is not
authorization to use a non-CPrime toolchain.

The authoritative build and library commands are in
`baseline/bootstrap.txt`.

The README status image comes from the measures at the top of `tools/status.c`:

```text
build\cprime.exe -o build\status.exe tools\status.c
build\status.exe
```

Refresh those values from a reviewed gate run and regenerate `status.svg`
whenever tracked measures change.

## Test

```text
build\run.exe -Gate core
build\run.exe -Gate explore
build\run.exe -Gate selfhost
```

Do not parallelize timing or compiler runs. `-Record` is only for deliberately
refreshing a reviewed golden or baseline.
