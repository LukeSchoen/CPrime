// The nlohmann/json.hpp:3197-3201 member and its use at json.hpp:5051: a class
// template's `static JSON_INLINE_VARIABLE constexpr T value{};` member,
// instantiated through a namespace-scope `constexpr const auto&` reference.
//
// Before the repair the member reported `',' expected (got '{')` because a
// braced-init-list in a static data member was read as a declarator list, and
// the reference used to report `constexpr variable initializer is not a
// constant expression` because a reference binding had to be a class-object
// constant.  A braced-initialized const integral member keeps its constant
// value, and the member's address is the reference's referent.

namespace detail {

template <typename T>
struct static_const
{
    static constexpr T value{};
};

// The same member spelled with an explicit `inline`, and with `= {}`, which
// are the other two forms json.hpp's macro expands to.
template <typename T>
struct static_const_inline
{
    static inline constexpr T value{};
};

template <typename T>
struct static_const_equal
{
    static constexpr T value = {};
};

struct from_json_fn
{
    int operator()(int x) const { return x + 1; }
};

constexpr const auto& from_json = static_const<from_json_fn>::value;

}  // namespace detail

// A static data member's braced initializer is also a constant for a const
// integral type, whether or not it has an explicit `inline`.
struct limits
{
    static constexpr int max{7};
    static constexpr int zero{};
    static const int min{2};
};

int main()
{
    if (detail::from_json(41) != 42)
        return 1;
    if (&detail::from_json != &detail::static_const<detail::from_json_fn>::value)
        return 2;
    if (&detail::static_const_inline<detail::from_json_fn>::value
        == &detail::static_const_equal<detail::from_json_fn>::value)
        return 3;

    int table[limits::max];
    if (sizeof(table) / sizeof(table[0]) != 7)
        return 4;
    switch (limits::min)
    {
    case 2:
        break;
    default:
        return 5;
    }
    return limits::zero;
}
