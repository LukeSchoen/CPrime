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
- `-Gate selfhost` proves the checked-in `cpc.exe` builds `cprime1`,
  `cprime2 == cprime3`, and the self-built compiler runs the corpus.
- `-Gate profile` identifies the dominant hot path and enforces the G7.1
  attribution and concentration limits.

## Next work: CL replacement acceptance

Recorded 2026-12-12 against CPrime 0.9.28. The latest CPrime compiler rebuilt
CL Release x64 successfully: 171 translation units, `common.lib`, and
`Model Viewer.exe`, in 28.2 seconds. This is the concrete replacement target.

Current evidence:

- The checked-in Clang/lld `cpc.exe` builds cprime, and `-Gate core`,
  `-Gate explore`, and `-Gate selfhost` pass. A user-provided Clang can also
  build cpc, with byte-identical objects through both host builds.
  `-Gate pedantic` is still owed and is not implemented in this checkout.
- The raw CPrime census has 2183 pass-test rows. The latest recorded run
  compiles 1641 and counts 1552 links, with zero timeouts and zero crashes.
  The C++17 applicability split is detailed under "C++17 coverage closure".
- A direct `-c` sweep using each of CL's 171 manifest command lines compiles
  all 171 units (171/171) with zero failures and zero crashes.
- The native OT editor stack compiles all 48 active C sources and links all 46
  executable targets (48/48 and 46/46) with CPrime, including the Hub, Server
  Control, Maps daemon/server, index/test tools, Tasks, LiveTest, and shared
  tools.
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

- [ ] Move the C++17 compatibility corpus into `tests/compat/features` under
  the migration contract in `tests/compat/README.md`, then restore the full
  in-repository census baseline.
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
  every mechanism, and keep the required gates and self-host green after each
  compiler-source change.
- [x] Compile and link the complete native OT editor graph with CPrime, retaining
  reduced tests for each language, library, object-merge, and storage mechanism
  exposed by that acceptance pass.
- [x] Exercise the full link graph through build-project: compile all objects,
  produce the resource object and `common.lib`, consume import libraries, and
  produce `Model Viewer.exe` (current 70-unit clipped graph, driven by
  `Modes\PM.exe`).
- [ ] Close the C++17 census headroom in the order under "C++17 coverage
  closure": 521 C++17 compile rows remain, together with the link-emission,
  resolution, evaluator, template, and library mechanisms that block them.
  Keep every raw count and the zero-loss floor protected.
- [ ] Finish G7.1 by routing compilation through the fused `cprime_stmt` pipeline,
  then make the complete `-Gate pedantic` tier pass.
- [ ] Add native shared-library emission so `libcprime.dll` is built by CPrime
  itself, then restore the runtime library API gate to `-Gate core`.
- [ ] Add a replacement acceptance gate that builds and launches CL's output
  under cprime, compares behavior with the CPrime-built program, and records
  compile time and output runtime. Keep `-Gate selfhost` green and refresh the
  checked-in `cpc.exe` through every compiler change.

## Linux native target (experimental)

The opt-in Linux host build and static ELF executable path are available through
`tools/build-linux.sh` and `-target linux`. The Linux smoke suite verifies C
and multi-source C++ output, heap allocation, execution, and a located
diagnostic for unsupported exceptions.

- [x] Build and run static x86-64 ELF executables from defined source symbols.
- [ ] Implement the Linux SysV function ABI and system-library/dynamic linking.
- [ ] Add ELF relocatable output and Linux exception handling with corpus tests.

## C++17 coverage closure

The compatibility corpus contains 2183 pass-test rows and is pending import at
`tests/compat/features`. A literal "2183 links" is not the C++17 target: the
tree contains compile-only tests, multi-source companions, and C++20 coroutine
rows. The coverage goal is:

- every C++17 translation unit compiles with `-c`;
- every linkable C++17 test produces a complete program, including
  `EXPECT_SOURCES` tests linked as one object set;
- C++20 coroutine rows, compile-only rows, and platform-compile-only rows are
  reported beside the C++17 columns, never silently removed from the raw
  census.

The current recorded reports show:

- 22 rows carry `-fcoroutines`; 21 fail to compile and one passes. They are
  C++20 and outside the C++17 target.
- 59 rows are withheld from the raw link count by `-Gate explore`.
- The raw columns are 1641 compiles and 1552 counted links.
- On a C++17 basis, 1640 of 2161 rows compile and 521 remain.
- The current non-excluded link set is 2124 rows: 1552 link and 572 remain.
  Of those 572, 512 are compile failures and 60 compile but fail to link.
  Some of the 60 are provider or entry-less rows whose metadata needs to be
  corrected before they can be called link failures.

The compatibility corpus is not imported yet. Its migration target is
`tests/compat/features`, with provenance and layout requirements recorded in
`tests/compat/README.md`. Full `-Gate explore` requires that in-repository tree;
focused sweeps in this repository use the same default through
`tools/cppcensus.ps1`. Do not update the goal image from a partial run.

### 0. Make census accounting honest

Do this before chasing numeric coverage.

1. Make `gate_explore` in `tools/run.cpp` and `tools/cppcensus.ps1` parse the
   same source metadata: `EXPECT_EXIT`, `EXPECT_STDOUT`, `EXPECT_COMPILE_ONLY`,
   `EXPECT_COMPILE_ARGS`, and `EXPECT_SOURCES`.
2. Report explicit buckets: C++17 compile, C++17 linkable, compile-only,
   platform-compile-only, multi-source, and C++20 coroutine. Keep the raw
   2183-row count and zero-loss baseline beside the applicable counts.
3. For `EXPECT_SOURCES`, compile every listed source and link the resulting
   objects as one program. Do not count a provider or companion translation
   unit as a failed standalone link.
4. Review entry-less rows that lack `EXPECT_COMPILE_ONLY` against the CPrime
   test intent and add the missing metadata rather than inferring by filename.
5. Add a `-Mode compile|link|run` switch to `tools/cppcensus.ps1` so one column
   can be swept without running every program.
6. Keep the first three columns of `build/explore-rows.tsv` stable for existing
   readers and append classification metadata. Refresh `tools/status.c` and
   `status.svg` only from a reviewed full run.

Acceptance for this step is an explicit count for each bucket and no change to
the raw zero-loss floor. Multi-source tests become link cases rather than
compile-only notes.

### 1. Close link-only emission failures

Work from the recorded `cannot link:` symbols. Fix symbol emission before
large parser work because each mechanism is independently testable in `-c`
plus link-and-run form.

1. **Static data and variable templates.** Audit
   `cprime_inclass_static_storage`, `cprime_static_member_storage`,
   `cprime_instance_member_def`, and `cprime_ool_data_capture_at` in
   `src/cprime_parse.h`. Whenever a static data member or variable template is
   ODR-used, its final assembler symbol must receive storage, even when an
   earlier read folded to a constant. Cover in-class `static constexpr`,
   inline static members, class-template static members, out-of-line
   definitions seen after first use, and braced/cast initializers.
2. **Implicit and defaulted special members.** Audit
   `cprime_try_defaulted_member`, `gen_ctor`, `gen_ctor_overloads_at`, and the
   implicit-body branches in `src/cprime_parse.h`. Selecting an implicit
   constructor, destructor, or assignment operator must mark that exact symbol
   used and queue a definition under its final assembler name. Cover prvalues,
   placement new, exception objects, virtual destructors, and move-only types.
3. **Late template definitions and specializations.** Audit
   `cprime_instantiate_ex_1`, `cprime_instantiate_member_1`, and
   `cprime_drain_instances`. Merge declaration-only instances with later
   definitions by stable `asm_name`, not only by `CprimeTmpl *`, and propagate
   `selected` to the merged instance. Cover forward declarations whose bodies
   arrive later, member templates after incomplete arguments, explicit member
   specializations, and variable-template values.
4. **Closures and linkage.** Audit `gen_lambda` and the names assigned to
   closure captures and call operators. Cover nested lambdas in template
   instances, block-scope `extern`, hidden friends, unnamed namespaces, and
   static local helpers.

Every fix gets at least one reduced `tests/cpp` or `tests/cl` link-and-run case.
When an emitted object still has an undefined symbol, trace it through
`cprime_link_mark_live` rather than masking it in the linker.

### 2. Close overload, conversion, and member lookup

The recorded first diagnostics contain 30 `no overload matches this call`,
15 `no function template or overload matches this call`, 14 class-to-target
conversion failures, 11 missing members, eight ambiguities, and eight
target-class conversion failures.

1. Make `-why-expr` print every viable candidate's argument rows and the
   elimination reason for rejected candidates. Start in `cprime_pick_overload`
   and `cprime_rank_cand`; update decision goldens only after reviewing the
   rows.
2. Close user-defined conversion ranking through converting constructors and
   conversion operators.
3. Close derived-to-base, conditional-expression, reference-binding, cv
   qualification, and class-to-target conversions.
4. Close function-template deduction, partial ordering, and substitution
   failure outside immediate context.
5. Close dependent member lookup, `using` declarations, base lookup, and
   `operator[]`.

Use reduced cases derived from
`test_const_template_assignment_preserves_implicit_copy`,
`test_enum_integral_promotion_ranking`,
`test_conversion_template_target_deduction`,
`test_derived_argument_selects_converting_constructor_template`, and
`test_tuple_apply`.

### 3. Complete the constant evaluator

The evaluator has 22 failed static assertions, 17 constant-expression
diagnostics, seven unsupported constant operators, and multiple object,
storage, member-call, `sizeof`, and `decltype` failures.

1. Give value parameters concrete evaluator storage in `cprime_ce_body_call`.
   Bind references and pointers to the referenced object address and propagate
   the object type through return values. This removes the "has no storage to
   name" and object-identity failures without weakening `static_assert`.
2. Implement lvalue assignment, compound assignment, `++`/`--`, pointer
   arithmetic, member pointers, reference members, and member calls in the
   evaluator.
3. Complete statement evaluation for declaration conditions, `for`
   init/condition/increment clauses, range-for, `do`/`while`, and multiple
   declarators.
4. Use the unevaluated type paths for `sizeof`, `decltype`, and `noexcept`
   instead of folding them as scalar expressions.
5. Correct aggregate copies and temporaries only when they match the oracle.

Start with fences for reference binding, parameter identity, aggregate
parameter mutation, member-pointer assignment, and `constexpr` loop mutation.

### 4. Complete template and declarator parsing

`Templates` accounts for 267 of the current 542 raw compile failures. The
recorded first diagnostics include 27 expected-expression errors, 25 missing
semicolons, 15 unknown types, and 14 malformed declarators.

1. Remove fixed template and call ceilings. `CprimeTmpl`, `CprimeTmplEnv`,
   `CprimeClassInstance`, `CprimeFuncSpec`, `CprimeTmplInstance`, and
   `CprimePending` use eight-entry arrays in `src/cprime_parse.h`; call setup
   also has a 32-argument ceiling. Replace fixed arrays with arena-owned arrays
   and capacity fields. Do not merely raise a constant.
2. Implement out-of-class member class templates and fully qualified
   template-id declarators.
3. Close dependent member typedef chains, injected class names, alias-template
   packs, default substitutions, and `using` pack expansion.
4. Complete value-pack folds and dependent patterns in class-template bodies.
5. Fix `>>` disambiguation, conversion/member-pointer declarators, and
   function-pointer/template-argument ambiguities.
6. Preserve the two-phase definition/instantiation boundary; do not fix a
   lookup by widening a frozen scope indiscriminately.

Start with declarators for declared member pointers, dependent member-pointer
and value parameters, pack `using` declarations, variadic partial
specialization, and a fold over more than 30 elements.

### 5. Complete headers and remaining named mechanisms

Implement missing declarations and behavior by header, not as test-specific
stubs:

- `<tuple>`: `apply`, `make_from_tuple`, `get` by type, and construction.
- `<memory>`: `make_unique`, `shared_ptr[]`, and `launder`.
- `<algorithm>`: `for_each_n`.
- `<chrono>`: literal suffixes and mixed-period arithmetic.
- `<charconv>`: floating `to_chars`.
- `<optional>`: constexpr calls and copy constructibility.
- `<map>`: node handles.
- C and Windows headers: `UINT32_C`, `HUGE_VAL`, `_ftelli64`,
  `ES_AWAYMODE_REQUIRED`, `<dbghelp.h>`, and the missing COM/shell names.

Then close the named mechanisms in `compatibility.md`: deferred
promise/packaged-task thread-exit completion, secondary-base deleting
destructors, stream objects and extraction, and the remaining filesystem,
locale, and regex overloads. Every added declaration gets compile-alone and
behavior coverage. Run `-Gate lib` and keep the compatibility header list
closed in both directions.

### Verification loop

Run compiler actions serially. Import the compatibility corpus as
`tests/compat/features` before running full `-Gate explore`:

```powershell
.\cpc.exe -o build\cprime.exe src\cprime.c
.\cpc.exe -o build\run.exe tools\run.cpp

powershell -ExecutionPolicy Bypass -File tools\cppcensus.ps1 `
  -CasesRoot 'C:\path\to\CPrime\tests\compat\features' `
  -Filter 'test_constexpr*'

build\run.exe -Gate cpp
build\run.exe -Gate templates
build\run.exe -Gate why
build\run.exe -Gate lib
```

After every compiler-source change, run serially:

```powershell
build\run.exe -Gate core
build\run.exe -Gate explore
build\run.exe -Gate selfhost
```

Run `-Gate clang` when Clang/lld is available. Refresh the checked-in
`cpc.exe` with `tools\build-clang.ps1` after the compiler is green, then commit
and push. Keep one mechanism per commit.

The first three change sets are:

1. Census classification and real multi-source linking in the runner/tools.
2. Static-data and variable-template symbol emission.
3. Constexpr object parameters and lvalue semantics.

G7.1 and `-Gate pedantic` remain a separate track. They do not belong in the
same change set as census correctness fixes.

## Phase 0 - Bootstrap and gate rig

Pin one checked-in compiler build command, one linker set, and one source input.
Provide the gate runner, line counter, calibration data, stable diagnostics, and
a self-host fixpoint.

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

Gates: G8.1-G8.2.

## Phase 9 - Payload and code-generation library

Ship and verify the header payload, its integrity marker and isolated install,
the `libcprime` API, in-process compilation, callbacks, and output files.

Gates: G9.1-G9.2.

## Acceptance

A gate passes only when its command passes. No phase is complete because it is
plausible, because a number improved, or because an earlier surface was moved.
The only acceptable unfinished state is a named blocker with the affected gate
and command.
