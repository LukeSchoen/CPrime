# cprime

`cprime` is a from-scratch C++17 compiler written in C99 for Windows x64. It is
built as one translation unit with no IR, borrowed compiler source, or host
runtime. The target is the C++17 language and library CPrime accepts, with faster
compilation and a self-host fixpoint.

## Source of truth

- `plan.md`: current phases and completion conditions.
- `gates.md`: exact commands and pass conditions.
- `architecture.md`: compiler model and invariants.
- `compatibility.md`: language/library ledger, shipped headers, and owed work.
- `readme.md`: build, test, and repository overview.

Do not create or depend on `build/log.md`, run histories, review queues, or
snapshot copies. Gate reports under `build/` are transient command output, not
project history.

## Work rules

- Keep the whole C++17 target. Missing features stay owed and receive a coded,
  located diagnostic; they are not removed from scope to improve a number.
- Preserve behavior goldens, oracles, compatibility entries, corpus fences, and
  the zero-loss census baseline.
- Land one coherent mechanism at a time and prove it with the affected corpus
  or census work, not by inspection alone.
- Run compiler and gate commands serially.
- After compiler-source changes, run the affected tests, `-Gate core`,
  `-Gate explore`, `-Gate selfhost`, and `-Gate seed`; also run
  `-Gate pedantic`, `-Gate clang`, and `-Gate lib` when those host-toolchain
  checks are available.
- Keep a green cycle committed and pushed. After work is green, commit it and
  push `main` to `origin/main`; before handoff, verify the working tree is clean
  and the branch is synced. If work cannot proceed, name the single blocker
  directly and continue with independent work.

## Build

Run from this directory:

```text
..\cprime_old\cpc.exe -nostdlib -lkernel32 -O1 -o build\cprime.exe src\pm.c
..\cprime_old\cpc.exe -nostdlib -lkernel32 -O1 -o build\run.exe tools\run.cpp
```

The authoritative build, library, and seed commands are in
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
build\run.exe -Gate seed
```

Do not parallelize timing or compiler runs. `-Record` is only for deliberately
refreshing a reviewed golden or baseline.
