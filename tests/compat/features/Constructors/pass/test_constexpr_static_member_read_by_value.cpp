/* Copy-initializing a file-scope `constexpr` class object from a class-type
   `static constexpr` member.  The member is a constant object, but the value
   copy took the dynamic-initialization lowering for an `auto`deduced class
   type, so its storage landed in the bss section and the collected constant
   bytes had nowhere to go: `constexpr auto member = holder::value;` reported
   "constexpr variable initializer is not a constant expression".  The
   reference spelling and the aggregate-type shape already worked. */
// EXPECT_EXIT: 0

struct fn
{
    int marker;
    constexpr fn() : marker(7) {}
};

struct holder
{
    static constexpr fn value = fn();
};

template <typename T>
struct static_const
{
    static constexpr T value = T();
};

constexpr auto deduced = holder::value;
constexpr fn explicit_type = holder::value;
constexpr auto from_template = static_const<fn>::value;

int main()
{
    if (deduced.marker != 7)
        return 1;
    if (explicit_type.marker != 7)
        return 2;
    if (from_template.marker != 7)
        return 3;
    if (holder::value.marker != 7)
        return 4;
    if (&deduced == &holder::value)
        return 5;
    return 0;
}
