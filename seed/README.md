# the seed

`pmini-stage0.exe` is a compiler of this source, checked in, and it is what
builds pmini when CPrime is not on the machine.

## Why a *pmini* seed, where CPrime seeds from TCC

CPrime's `scripts/seed-tcc.c` reseeds `cpc` with TinyCC, and that works because
`cpc` is written in C: a C compiler can build a C compiler, so the chain can
start from something that is not CPrime at all.  pmini is written in C++17 -
that is the point of it - so no pure C compiler can build it, and a seed built
that way cannot exist.  The chain has to start from a pmini:

```
seed/pmini-stage0.exe -> build/seed/pmini2.exe -> build/seed/pmini3.exe
```

which is what `tools/run.exe -Gate seed` runs and checks.  The two claims it
makes are the two that matter:

1. **The seed builds pmini without CPrime.**  The command is the one recorded in
   `baseline/bootstrap.txt` (`seed-command:`), it names the seed as the compiler,
   and nothing in it mentions `cpc`.
2. **What it builds is a compiler**, proven the way pmini proves a compiler:
   `pmini2` builds `pmini3` and the two are byte-identical, and `pmini2` compiles
   the corpus to the goldens.

## Refreshing the seed

The seed is a build of *some* revision of this source.  When the source moves
on, the seed still builds a working compiler - it just builds an older one, and
the stage-2/stage-3 fixpoint still holds.  A run refreshes it deliberately, as a
release act, with:

```
copy build\pmini.exe seed\pmini-stage0.exe
```

which is why `-Gate seed` also reports whether `pmini2` came out byte-identical
to the compiler the *bootstrap* host builds: when it does, the seed is current,
and CPrime has been out of the loop for that whole build.
