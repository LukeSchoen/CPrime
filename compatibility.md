# cprime C++17 compatibility

The target is the C++17 language and standard-library surface accepted by
CPrime. Built features have a compiler mechanism, a corpus fence, and a gate.
Unsupported C++17 features remain owed as coded, located diagnostics. C++20 and
later features are outside the target and keep explicit rejection fences.

## Linux host and output status

The compiler can be built natively on Linux with `tools/build-linux.sh`.
`-target linux` currently emits static x86-64 ELF executables from one or more
source files when all referenced symbols are defined in those files. It does
not yet provide ELF object output, dynamic/system-library linking, Linux SysV
ABI interoperability, or exception handling. Exception use is rejected with a
located diagnostic. These are platform limitations; they do not reduce the
C++17 language target.

## The clause ledger: what is built

| area | mechanism | current coverage |
|---|---|---|
| preprocessing | token replay and constant evaluation | phases 1-7, macros, conditionals, includes, line control, predefined macros |
| lexical | lexer | full token set, raw strings, UDL suffixes, line splicing, string concatenation |
| declarations | declarator engine | specifiers, aliases, attributes, `alignas`, linkage, storage, static assertions |
| types | one type graph | scalar/pointer/array/function/record/union/enum types, `auto`, `decltype`, CTAD, references, member pointers |
| expressions | direct-emitting expression parser | operators, casts, literals, value categories, placement new, member access, C receiver compatibility |
| statements | statement loop | C++ statements, `if constexpr`, declarations in conditions, try, range-for |
| classes | record and layout tables | members, access, friends, bit-fields, nested types, multiple bases, virtual bases, shared virtual subobjects |
| special members | class-shape table | construction, destruction, copy/move, defaults/deletes, virtual-base construction and destruction |
| overloads | overload case table | function overloads, ranking, ambiguity, template tie-breakers |
| conversions | conversion case table | standard/user conversions, constructor templates, reference and qualification rules |
| initialization | braced/direct initializer table | default, direct, copy, list, aggregate, narrowing, elision, global dynamic initialization |
| namespaces | scope graph | namespaces, aliases, using declarations/directives, unnamed namespaces, imported templates |
| templates | replay and deduction tables | class/function/member/variable templates, packs, folds, specialization, dependent template-ids |
| two-phase lookup | frozen definition scope plus replay scope | dependent names, ADL, definition/instantiation binding |
| SFINAE | substitution failure value | immediate-context candidate removal |
| lambdas | capture plus replay | capture forms and generic lambdas |
| `constexpr` | bounded token evaluator | functions, objects, arrays, pointers, references, memory operations, member calls |
| exceptions | host EH emission | throw, try, catch, cleanup, base and derived exception types |
| RTTI | layout table | `typeid`, pointer/reference `dynamic_cast`, virtual-base and cross-cast paths |
| virtual functions | vtable/layout table | dispatch, override, final, covariance, adjustor thunks |
| `noexcept` | function-type flag | specifier and unevaluated operator |
| structured bindings | hidden object plus bindings | arrays, records, references, bit-fields, tuple protocol forms |
| shipped library | owned headers | complete listed header set below; fenced cases run against oracle goldens |

## The shipped library subset

The following 177 files are the library currently carried in `include/`. The
gates require each to exist, compile alone, and be either fenced by a matching
`tests/cpp` case or explicitly recorded as unfenced. Header behavior must match
the committed oracle goldens.

`<algorithm>`, `<any>`, `<array>`, `<atomic>`, `<bitset>`, `<cctype>`,
`<cerrno>`, `<cfloat>`, `<charconv>`, `<chrono>`, `<cinttypes>`, `<climits>`,
`<clocale>`, `<cmath>`, `<codecvt>`, `<complex>`, `<condition_variable>`,
`<cprime_exception.h>`, `<cstdarg>`, `<cstddef>`, `<cstdint>`, `<cstdio>`,
`<cstdlib>`, `<cstring>`, `<ctime>`, `<ctype.h>`, `<cwchar>`, `<cwctype>`,
`<cxxabi.h>`, `<deque>`, `<exception>`, `<execution>`, `<filesystem>`,
`<float.h>`, `<forward_list>`, `<fstream>`, `<functional>`, `<future>`,
`<initializer_list>`, `<inttypes.h>`, `<iomanip>`, `<ios>`, `<iosfwd>`,
`<iostream>`, `<istream>`, `<iterator>`, `<limits>`, `<limits.h>`, `<list>`,
`<locale>`, `<locale.h>`, `<malloc.h>`, `<map>`, `<math.h>`, `<memory>`,
`<memory_resource>`, `<multimap>`, `<multiset>`, `<mutex>`, `<new>`,
`<numeric>`, `<optional>`, `<ostream>`, `<process.h>`, `<queue>`, `<random>`,
`<regex>`, `<set>`, `<shared_mutex>`, `<sstream>`, `<stack>`, `<stdarg.h>`,
`<stdatomic.h>`, `<stdbool.h>`, `<stddef.h>`, `<stdexcept>`, `<stdint.h>`,
`<stdio.h>`, `<stdlib.h>`, `<streambuf>`, `<string>`, `<string.h>`,
`<string_view>`, `<sys/stat.h>`, `<system_error>`, `<thread>`, `<tuple>`,
`<type_traits>`, `<typeindex>`, `<typeinfo>`, `<unordered_map>`,
`<unordered_set>`, `<utility>`, `<valarray>`, `<variant>`, `<vector>`,
`<wchar.h>`, `<wctype.h>`, `<windows.h>`.

The CPrime runtime and platform headers carried alongside that standard subset
are `<GL/gl.h>`, `<GL/glu.h>`, `<__cpc_hash>`, `<assert.h>`, `<avx2intrin.h>`,
`<avxintrin.h>`, `<basetyps.h>`, `<cassert>`, `<combaseapi.h>`,
`<commdlg.h>`, `<coroutine>`, `<cprime_bit_query.h>`, `<cprime_crt.h>`,
`<cprime_overflow_query.h>`, `<cprime_regex.h>`, `<cprime_rtti.h>`,
`<cprime_thread.h>`, `<cprimedefs.h>`, `<crtdbg.h>`, `<csetjmp>`,
`<csignal>`, `<direct.h>`, `<dirent.h>`, `<emmintrin.h>`, `<errno.h>`,
`<fcntl.h>`, `<gdiplus.h>`, `<guiddef.h>`, `<immintrin.h>`, `<initguid.h>`,
`<intrin.h>`, `<io.h>`, `<memory.h>`, `<nmmintrin.h>`,
`<_mingw.h>`,
`<ntverp.h>`, `<objbase.h>`, `<objidl.h>`, `<pmmintrin.h>`, `<poppack.h>`,
`<psapi.h>`, `<pshpack1.h>`, `<pshpack2.h>`, `<pshpack4.h>`,
`<pshpack8.h>`, `<ratio>`, `<sal.h>`, `<schannel.h>`, `<security.h>`,
`<setjmp.h>`, `<shellapi.h>`, `<shellscalingapi.h>`, `<shlobj.h>`,
`<shlwapi.h>`, `<shobjidl.h>`, `<shtypes.h>`, `<signal.h>`, `<smmintrin.h>`,
`<stdalign.h>`, `<stdnoreturn.h>`, `<tchar.h>`, `<tgmath.h>`, `<time.h>`,
`<tmmintrin.h>`, `<unknwn.h>`, `<varargs.h>`, `<wincodec.h>`, `<wincrypt.h>`,
`<winhttp.h>`, `<winsock2.h>`, `<windowsx.h>`, `<winuser.h>`, `<wtypes.h>`,
`<ws2tcpip.h>`, `<xmllite.h>`, `<xmmintrin.h>`.

The semantic coverage of these headers includes the completed future
promise/shared-future/packaged-task surface, mutex and shared-mutex guards,
thread arity and member-pointer launch forms, `std::invoke`, sequence aliases,
and the C++17 library edge cases exercised by `tests/cpp`.

The accepted C++17 behaviour corpus also fences Windows x64 ABI lowering
(wide entry arguments, small by-value records, nonvolatile scratch registers,
and stack probes), aggregate initialization and elision, branch-fixup rollback,
incomplete template layout completion, by-value copy construction through
lvalue references, enum integer promotion, and translation-unit-local lambda
symbols and template instances across multi-object links. It also fences
default lambda captures
against unrelated visible locals, record conversion in either conditional-arm
order, and Microsoft x64 small-record passing through one-argument converting
constructors.

unfenced: algorithm array bitset cctype cerrno cfloat cinttypes climits cmath complex cprime_exception.h cstddef cstdint cstdio cstdlib cstring ctime ctype.h cwchar cwctype cxxabi.h deque exception execution float.h forward_list functional inttypes.h iomanip ios iosfwd istream iterator limits limits.h list locale.h malloc.h map math.h memory_resource multimap multiset new numeric optional ostream process.h queue set sstream stack stdbool.h stddef.h stdint.h stdio.h stdlib.h streambuf string.h typeindex typeinfo unordered_map unordered_set utility wchar.h wctype.h windows.h sys/stat.h __cpc_hash _mingw.h assert.h avx2intrin.h avxintrin.h basetyps.h cassert combaseapi.h commdlg.h coroutine cprime_bit_query.h cprime_crt.h cprime_overflow_query.h cprime_regex.h cprime_rtti.h cprime_thread.h cprimedefs.h crtdbg.h csetjmp csignal direct.h dirent.h emmintrin.h errno.h fcntl.h gdiplus.h guiddef.h immintrin.h initguid.h intrin.h io.h memory.h nmmintrin.h ntverp.h objbase.h objidl.h pmmintrin.h poppack.h psapi.h pshpack1.h pshpack2.h pshpack4.h pshpack8.h ratio sal.h schannel.h security.h setjmp.h shellapi.h shellscalingapi.h shlobj.h shlwapi.h shobjidl.h shtypes.h signal.h smmintrin.h stdalign.h stdnoreturn.h tchar.h tgmath.h time.h tmmintrin.h unknwn.h varargs.h wincodec.h wincrypt.h winhttp.h winsock2.h windowsx.h winuser.h wtypes.h ws2tcpip.h xmmintrin.h xmllite.h

The fenced headers are `any`, `atomic`, `charconv`, `chrono`, `clocale`,
`codecvt`, `condition_variable`, `cstdarg`, `filesystem`, `fstream`, `future`,
`initializer_list`, `iostream`, `locale`, `memory`, `mutex`, `random`,
`regex`, `shared_mutex`, `stdarg.h`, `stdatomic.h`, `stdexcept`, `string`,
`string_view`, `system_error`, `thread`, `tuple`, `type_traits`, `valarray`,
`variant`, and `vector`.

## Current measured coverage

The compatibility corpus is pending import from an external checkout into
`tests/compat/features` under the contract in `tests/compat/README.md`. The
figures below are the latest recorded results from before that move and remain
historical until `-Gate explore` can run against the in-repository tree.

The raw census has 2183 pass-test rows. The latest recorded raw measurement is
1641 compiles and 1552 counted links, with zero timeouts and zero crashes. Those
raw columns mix several test kinds:

- 22 rows carry `-fcoroutines`; 21 do not compile and one passes. They are
  C++20, outside the C++17 target.
- 59 rows are withheld from the link count: compile-only cases, platform-only
  cases, multi-source companions, and coroutine rows.

After those classifications, the current coverage is:

- C++17 compilation: 1640 of 2161 rows, with 521 remaining.
- Link set not withheld from the raw link count: 1552 of 2124 rows, with 572
  remaining. Of those, 512 are compile failures and 60 compile but fail to
  link. Some of the 60 are provider or entry-less cases whose metadata still
  needs correction before they belong in the link denominator.

The ordered work to close these columns is in `plan.md` under "C++17 coverage
closure". The retained zero-loss baseline is:

- compile column: 1471 translation units.
- link column: 1378 complete programs.
- timeouts: 0.
- crashes: 0.
- entry-less census exclusions: 59, named by `-Gate explore`.

Neither raw column may decrease. `-Gate explore` is the source of current
per-file results; no run history is kept. `tools/cppcensus.ps1` additionally
executes runnable pass rows and compares `EXPECT_EXIT`/`EXPECT_STDOUT`. C++20
coroutine rows and kernel32-incompatible platform-link rows are classified
explicitly. The next accounting change gives the compile and link columns
stable C++17 denominators and links multi-source cases as object sets.

## Current CL replacement probe

The 171-row CL Release x64 manifest now compiles 171/171 translation units
directly through cprime with zero failures and zero crashes. The 17 failures
that remained after the earlier probe were closed through general language,
template, evaluator, linkage, and shipped-header mechanisms.
The current CodeClip-selected Release x64 graph (70 translation units) also
builds and links end to end through `Modes\PM.exe`, producing `common.lib` and
`Model Viewer.exe`. Runtime acceptance of the viewer remains a separate
milestone. These external-project results are acceptance evidence only; reduced
fenced cases under `tests/cl` remain the normal regression surface.

The native OT editor stack now compiles all 48 active C translation units and
links all 46 executable outputs through CPrime with zero failures. Closing that
surface added captureless lambda-to-function-pointer conversion, class-head
`final`, explicit member-template instantiation, conditional function and class
conversion, constructor explicitness, global class-array construction, C-mode
keyword/implicit-declaration compatibility, per-translation-unit scratch-arena
release, symbol ownership across merged objects, and sparse `.bss` storage.

## C++17 work still visible in the census

The closure order and implementation surfaces are in `plan.md`. The largest
current first-diagnostic groups are:

- 30: no overload matches a call.
- 30: expected `;` after a declaration.
- 27: expected an expression.
- 22: failed static assertion.
- 17: expected a constant expression.
- 16: unknown type name.
- 15: no function template or overload matches a call.
- 14: malformed declarator.
- 14: no conversion from a class to the target type.
- 11: no member with that name.
- 9: a type name used in an expression.
- 9: C++20 coroutine constructs outside the C++17 target.
- 8: no conversion to a class type.
- 8: ambiguous overload call.
- 7: no constructor matches an initializer.
- 7: expected `;` after a member declaration.
- 7: expected `)` in a parameter list.
- 7: not a constant operator.
- 7: expected `>` after a template parameter list.
- 6: expected a constant member.
- 6: `sizeof` of an expression is not constant here.
- 5: unresolved `decltype`.
- 5: template arguments do not name a function.

The recorded link diagnostics that are not missing entry points group into:

- static-data members and variable-template values with no emitted storage;
- implicitly defined constructors, destructors, and assignment operators whose
  selected symbols are not defined;
- template instances and explicit member specializations whose bodies arrive
  after the first use;
- closure capture and call-operator symbols;
- block-extern, hidden-friend, and unnamed-namespace linkage symbols.

Named narrow gaps still requiring dedicated mechanisms and fences include:

- function-local `promise`/`packaged_task` thread-exit completion and the wider
  deferred/ready-at-thread-exit state protocol;
- out-of-class member class templates and fully qualified template-id
  declarators;
- remaining folds over value packs and packs read through dependent patterns in
  class-template bodies;
- substitution failure outside immediate deduction for constrained overloads;
- deleting destructors for secondary-base deletion, freeing the complete-object
  address;
- standard stream objects and the remaining stream extraction cases;
- remaining filesystem operations beyond the CPrime path surface, locale-sensitive
  regex forms, and other library overloads recorded in the headers.

`<coroutine>` and concepts/requires are C++20, not missing C++17. They remain
rejected by the explicit out-of-set fences.
