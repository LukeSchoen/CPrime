#define QUERY_ATTRIBUTE unused
#if !defined(__has_feature) || !defined(__has_extension) || !defined(__has_builtin)
#error capability macros missing
#endif
#if !__has_attribute(gnu::QUERY_ATTRIBUTE) || __has_attribute(other::unused)
#error scoped attribute query failed
#endif
#if !__has_builtin(__builtin_expect) || __has_builtin(__builtin_unknown_query)
#error builtin query failed
#endif
#if !__has_feature(cxx_lambdas) || !__has_extension(cxx_alias_templates)
#error C++ feature query failed
#endif
#if __has_feature(gnu_asm_goto_with_outputs)
#error extension-only feature reported as feature
#endif

#include <type_traits>

static_assert(std::is_same<decltype(__is_same(int, int)), bool>::value);
static_assert(__is_same(int, int));
static_assert(!__is_same(int&, int&&));

int main() {
  return __builtin_expect(42, 42) == 42 ? 0 : 1;
}
