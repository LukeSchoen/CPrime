# cprime C++17 compatibility

The target is the C++17 language and standard-library surface accepted by
CPrime. Built features have a compiler mechanism, a corpus fence, and a gate.
Unsupported C++17 constructs remain owed as coded, located diagnostics. C++20
and later stay out of set except where an accepted extension (GNU designated
initializers, constrained templates) is fenced.

## The clause ledger

| area | mechanism | current coverage |
|---|---|---|
| preprocessing | token replay and constant evaluation | phases 1-7, macros, conditionals, includes, line control, predefined macros |
| lexical | lexer | full token set, raw strings, UDL suffixes, line splicing, string concatenation |
| declarations | declarator engine | specifiers, aliases, attributes, `alignas`, linkage, storage, static assertions |
| types | one type graph | scalar/pointer/array/function/record/union/enum, `auto`, `decltype`, CTAD, references, member pointers |
| expressions | direct-emitting parser | operators, casts, literals, value categories, placement new, member access, C receivers |
| statements | statement loop | C++ statements, `if constexpr`, declaration conditions, try, range-for |
| classes | record and layout tables | members, access, friends, bit-fields, nested types, bases, virtual bases |
| special members | class-shape table | construction, destruction, copy/move, defaults/deletes, virtual-base lifecycle |
| overloads | overload case table | function overloads, ranking, ambiguity, template tie-breakers |
| conversions | conversion case table | standard and user conversions, constructor templates, reference and qualification rules |
| initialization | initializer table | default, direct, copy, list, aggregate, narrowing, elision, dynamic initialization |
| namespaces | scope graph | namespaces, aliases, using declarations and directives, unnamed namespaces |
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
| shipped library | owned headers | the 174-file subset below; fenced cases run against oracle goldens |

## The shipped library subset

The following 174 files are the library currently carried in `include/`. The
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
`<csignal>`, `<dbghelp.h>`, `<direct.h>`, `<dirent.h>`, `<emmintrin.h>`, `<errno.h>`,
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

unfenced: algorithm array bitset cctype cerrno cfloat cinttypes climits cmath complex cprime_exception.h cstddef cstdint cstdio cstdlib cstring ctime ctype.h cwchar cwctype cxxabi.h dbghelp.h deque exception execution float.h forward_list functional inttypes.h iomanip ios iosfwd istream iterator limits limits.h list locale.h malloc.h map math.h memory_resource multimap multiset new numeric optional ostream process.h queue set sstream stack stdbool.h stddef.h stdint.h stdio.h stdlib.h streambuf string.h typeindex typeinfo unordered_map unordered_set utility wchar.h wctype.h windows.h sys/stat.h __cpc_hash _mingw.h assert.h avx2intrin.h avxintrin.h basetyps.h cassert combaseapi.h commdlg.h coroutine cprime_bit_query.h cprime_crt.h cprime_overflow_query.h cprime_regex.h cprime_rtti.h cprime_thread.h cprimedefs.h crtdbg.h csetjmp csignal direct.h dirent.h emmintrin.h errno.h fcntl.h gdiplus.h guiddef.h immintrin.h initguid.h intrin.h io.h memory.h nmmintrin.h ntverp.h objbase.h objidl.h pmmintrin.h poppack.h psapi.h pshpack1.h pshpack2.h pshpack4.h pshpack8.h ratio sal.h schannel.h security.h setjmp.h shellapi.h shellscalingapi.h shlobj.h shlwapi.h shobjidl.h shtypes.h signal.h smmintrin.h stdalign.h stdnoreturn.h tchar.h tgmath.h time.h tmmintrin.h unknwn.h varargs.h wincodec.h wincrypt.h winhttp.h winsock2.h windowsx.h winuser.h wtypes.h ws2tcpip.h xmmintrin.h xmllite.h

The fenced headers are `any`, `atomic`, `charconv`, `chrono`, `clocale`,
`codecvt`, `condition_variable`, `cstdarg`, `filesystem`, `fstream`, `future`,
`initializer_list`, `iostream`, `locale`, `memory`, `mutex`, `random`,
`regex`, `shared_mutex`, `stdarg.h`, `stdatomic.h`, `stdexcept`, `string`,
`string_view`, `system_error`, `thread`, `tuple`, `type_traits`, `valarray`,
`variant`, and `vector`.

## Current coverage

The compatibility corpus is vendored at `tests/compat/features` under the
contract and provenance record in `tests/compat/README.md`. The latest serial
run against `build\cprime.exe` measures:

- 2183 raw pass rows, including 22 C++20 coroutine rows (`-fcoroutines`) that
  are classified separately;
- C++17 compile: 2159 / 2161 rows;
- C++17 link set: 2100 / 2102 rows, with 16 compile-only, 18
  platform-compile-only, 25 provider translation units, and 23 multi-source
  rows classified beside the columns;
- 31 explicit `EXPECT_EXIT`/`EXPECT_STDOUT` rows agree in run mode;
- the run column passes 1902 / 2102 rows; 198 rows return a different result
  from the expectation, 38 of them access-violation crashes;
- zero-loss floors: 1471 compile, 1378 link, 0 timeouts, 0 crashes.

The only compile and link failures are
`Namespaces/pass/test_using_overload_address.cpp` and
`Namespaces/pass/test_using_overload_redeclaration.cpp`.

## Remaining gaps

- The two rows above include provider sources from
  `tests/compat/integration/`, which was outside the imported
  `tests/features` tree. They need the providers vendored with provenance;
  no compiler mechanism is known to be missing.
- `std::exception_ptr` ownership and lifetime: a handle does not release the
  exception object when the last `exception_ptr` dies, and
  `current_exception()` still reports the last caught handle after its handler
  ends (`test_standard_exception_ptr_lifetime.cpp` returns 1).
- Run-column divergences: 38 Templates, 29 Constructors, 26 Exceptions, 24
  Expressions, 18 OperatorOverloads, 14 Destructors, 12 Classes, 9 Includes,
  7 Cpp17Gaps, and smaller groups in Declarations, Statements, Namespaces,
  All, MemberFunctions, Abi, StdConcurrency, and GnuExtensions. The detailed
  order lives in `plan.md`.
- Linux target: SysV function ABI, dynamic linking, ELF relocatable output, and
  exception handling; the current `-target linux` path emits static ELF
  executables from defined symbols.
- Native shared-library output: `libcprime.dll` is not emitted yet, so the
  G9.2 runtime library API gate cannot run.
