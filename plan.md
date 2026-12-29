# cprime plan

The destination is a faster, drop-in replacement for CPrime: full C++17
language and library compatibility, correct behavior against the oracle, a
zero-loss CPrime census, and a byte-identical self-host fixpoint.

There is no size or effort budget that permits refusing a C++17 feature. Source
and binary size are reported, not used as caps. Each accepted feature has a
mechanism, a corpus fence, and a gate; each rejected feature has a coded,
located diagnostic and an entry in `compatibility.md`.

## Completion conditions

- `-Gate core`, `-Gate explore`, and `-Gate pedantic` pass.
- C++ and C corpus results match their committed goldens.
- The shipped headers compile in isolation, are accounted for as fenced or
  unfenced, and every fenced case matches its oracle golden.
- The CPrime census compiles and links at least the zero-loss baseline and has
  no crashes.
- `-Gate selfhost` proves `cprime2 == cprime3` and runs the corpus through the
  self-built compiler.
- `-Gate seed` proves TCC bootstraps the C implementation and reaches a
  self-host fixpoint without CPrime.
- `-Gate profile` identifies the dominant hot path and enforces the G7.1
  attribution and concentration limits.

## Next work: CL replacement acceptance

Recorded 2026-12-12 against CPrime 0.9.28. The latest CPrime compiler rebuilt
CL Release x64 successfully: 171 translation units, `common.lib`, and
`Model Viewer.exe`, in 28.2 seconds. This is the concrete replacement target.

Current evidence:

- cprime builds with that CPrime, and `-Gate core`, `-Gate explore`, and
  `-Gate seed` pass. It also builds freestanding with Clang and emits
  byte-identical objects through both host builds. `-Gate pedantic` is still
  owed and is not implemented in this checkout.
- The CPrime census compiles 1607 of 2183 pass-tests and links 1519, with zero
  timeouts and zero crashes.
- A direct `-c` sweep using each of CL's 171 manifest command lines compiles
  all 171 units (171/171) with zero failures and zero crashes.
- The current CodeClip-selected Release x64 graph (70 translation units) builds
  end to end through cprime: `common.lib` and `Model Viewer.exe` are produced,
  with zero unresolved symbols, and the PM-linked viewer starts Racer and stays
  live. The checked-in `Modes\PM.exe` selector and
  `scripts\model-viewer-pm.exe` drive that build; a cold full rebuild takes
  about 8.5 seconds on this checkout.
- Include-directory storage now grows from the command line instead of silently
  truncating. The first CL unit compiles through a 61-argument manifest row.
- cprime accepts the build-project optimization, warning, dependency, forced
  include, undefine, library, subsystem, and entry options. It merges COFF
  inputs, writes archives, consumes import libraries, and links the current CL
  object graph end to end.

Complete these in order:

- [x] Remove the include-path ceiling and size command-line lists dynamically.
- [x] Accept the build-project compiler contract and add the COFF merge,
  archive, library, subsystem, and entry primitives needed by CL's linker.
- [x] Add a repeatable CL manifest sweep that reports the first diagnostic for
  every unit and retains reduced `tests/cl` regressions without making the
  normal gate depend on the external checkout.
- [x] Remove all CL compile crashes. `clKNN3.cpp` and `clAlloc.cpp` compile;
  `clOTProtocol76.cpp` is a coded, located failure rather than an access
  violation.
- [x] Close overload and conversion resolution gaps: 13 missing overloads, 16
  class-to-target conversions, six target-class conversions, and six
  function-template overload mismatches.
- [x] Fix template replay and termination so the 16 reported instantiation
  runaways either complete or identify the real unsupported dependency.
- [x] Close member lookup and declarator handling, including non-class member
  access, out-of-line members, member-function values, pointer inference, and
  initializer/template-argument parsing.
- [x] Complete the shipped-header declarations CL consumes, including the SDL
  endian expression, `_mm_set1_epi32`, `Identity`, and
  `get_buffer_encoding`, with compile-alone coverage where applicable.
- [x] Reach 171/171 direct manifest compiles, retain reduced regressions for
  every mechanism, and keep the required gates and seed green after each
  compiler-source change.
- [x] Exercise the full link graph through build-project: compile all objects,
  produce the resource object and `common.lib`, consume import libraries, and
  produce `Model Viewer.exe` (current 70-unit clipped graph, driven by
  `Modes\PM.exe`).
- [ ] Close the remaining C++17 census headroom: 576 compile rows and 664 link
  rows below the 2183-row CPrime set, grouped by root diagnostic and protected
  by the zero-loss floor.
- [ ] Finish G7.1 by routing compilation through the fused `pm_stmt` pipeline,
  then make the complete `-Gate pedantic` tier pass.
- [ ] Add a replacement acceptance gate that builds and launches CL's output
  under cprime, compares behavior with the CPrime-built program, and records
  compile time and output runtime. Keep `-Gate selfhost` and `-Gate seed`
  green through every compiler change.

## Phase 0 - Bootstrap and gate rig

Pin one C99 host build command, one linker set, and one source input. Provide
the gate runner, line counter, calibration data, stable diagnostics, and a TCC
bootstrap that does not depend on CPrime.

Gates: G0.1-G0.4.

## Phase 1 - Lexer and preprocessor

Implement translation phases 1-7, macro expansion and rescanning, conditional
evaluation, includes, token spelling/location output, and bounded allocation.

Gates: G1.1-G1.4.

## Phase 2 - Objects and C

Implement the x86-64 encoder, PE/COFF object writer, relocations, direct
emission, the C front end, the Microsoft x64 ABI, and the in-memory runner.

Gates: G2.1-G2.5.

## Phase 3 - C++ core

Implement scopes and lookup, classes and layout, references and value
categories, overload/conversion tables, special members, initialization,
operators, diagnostics, and the decision-row oracle.

Gates: G3.1-G3.5.

## Phase 4 - Templates

Implement deduction, specialization, packs and folds, dependent names,
two-phase lookup, SFINAE, token-replay instantiation, and termination limits.

Gates: G4.1-G4.5.

## Phase 5 - C++17 completion

Implement exceptions, RTTI, virtual dispatch, lambdas, `constexpr`, structured
bindings, CTAD, `noexcept`, attributes, alignment, and the complete target
library surface. Keep the clause ledger closed in both directions.

Gates: G5.1-G5.5.

## Phase 6 - Grace and hardening

Remove crashes, hangs, wrong-answer approximations, and unshaped diagnostics.
Run deterministic fuzzing and the full corpus under bounded time.

Gates: G6.1-G6.3.

## Phase 7 - Profiling and optimization

Profile the shared corpus and the compiler's own source. Attribute leaf time,
then fix measured costs one mechanism at a time using paired measurements with
an A/A control. G7.1 requires more than half of leaf time in the designated
statement pipeline and no other single function above one tenth; optimization
must not skip requested work.

Gates: G7.1-G7.4.

## Phase 8 - Self-host and exploration

Build the compiler with itself to a fixpoint, verify the self-built compiler
against the corpus, and run the CPrime census without losing a previously
covered link or introducing a crash.

Gates: G8.1-G8.3.

## Phase 9 - Payload and code-generation library

Ship and verify the header payload, its integrity marker and isolated install,
the `libcprime` API, in-process compilation, callbacks, and output files.

Gates: G9.1-G9.2, plus the seed check G8.2.

## Acceptance

A gate passes only when its command passes. No phase is complete because it is
plausible, because a number improved, or because an earlier surface was moved.
The only acceptable unfinished state is a named blocker with the affected gate
and command.
