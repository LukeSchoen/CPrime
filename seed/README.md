# the C bootstrap

`tcc.exe` is the pinned TinyCC 0.9.28rc Windows x64 host used to bootstrap
pmini without CPrime. It is built from upstream TinyCC commit
`2ba12e83b3599ca8f5d50c179fe5138fe956f0c9`, the version recorded in
`TCC-PROVENANCE.txt`. `TCC-COPYING.txt` carries its LGPL-2.1 terms.

The implementation is C, so the bootstrap follows the same shape as CPrime's:

```text
seed/tcc.exe -> build/seed/pmini1.exe -> pmini2.exe -> pmini3.exe
```

`tools/run.exe -Gate seed` reads the authoritative TCC command from
`baseline/bootstrap.txt` (`seed-command:`), runs it, and proves four things:

1. TCC builds `pmini1.exe` from `src/pm.c` without invoking CPrime.
2. `pmini1.exe` builds `pmini2.exe` from the same C source.
3. `pmini2.exe` builds `pmini3.exe`, and the two PE images are byte-identical.
4. `pmini2.exe` reproduces both the C and C++ behavior corpora.

The TCC command uses `-nostdlib` and the checked-in `kernel32.def`. The
executable imports only kernel32 and enters at `_start`. `libtcc1.a` contains
TCC's `__chkstk` code-generation helper; it supplies no host C runtime or
standard library.

`include/` carries the headers TCC itself needs to parse a translation unit.
`lib/kernel32.def` is the upstream TinyCC import definition extended with the
two newer kernel32 exports pmini imports (`GetFileSizeEx` and
`GetTickCount64`).

This directory intentionally contains TCC, not a prebuilt pmini stage 0. A
prebuilt pmini seed would hide whether the C source could still bootstrap from
an unrelated C compiler.
