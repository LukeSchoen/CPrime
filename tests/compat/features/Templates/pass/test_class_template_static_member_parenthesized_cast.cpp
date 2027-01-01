/* A class template's `static constexpr T value = T();` member - the
   parenthesized spelling of the shape `nlohmann/json.hpp`'s
   `detail::static_const` uses for its function objects - read through a
   file-scope `constexpr const auto&` or copied into a file-scope
   `constexpr auto`.  The member is compiled while the instantiation's body is
   replayed, and the replay runs inside the no-evaluation type inference of the
   initializer: the value-initialized temporary still has to be an
   evaluation-owned object whose zero-filled subobjects are recorded, or the
   member reports `initializer element is not constant`.  The parenthesized
   cast reaches that through the shared pointer-evaluation predicate, so the
   inherited no-evaluation has to be accepted there while a deeper,
   expression-owned unevaluated operand (the `sizeof` below) stays
   unevaluated. */
// EXPECT_EXIT: 0

struct empty_value
{
    int marker;
};

/* A type whose only constructor is `constexpr`, so the parenthesized cast
   runs a constructor rather than an aggregate zero fill. */
struct counted_value
{
    int marker;
    constexpr counted_value() : marker(0) {}
};

template <typename T>
struct static_const
{
    static constexpr T value = T();
};

constexpr const auto &member = static_const<empty_value>::value;
constexpr auto copied = static_const<empty_value>::value;
constexpr const auto &counted = static_const<counted_value>::value;

/* An unevaluated operand inside a constant initializer owns no object: the
   out-of-bounds element must not be recorded or bounds-checked. */
struct payload
{
    int values[2];
};

constexpr int unevaluated = sizeof(payload{}.values[100]);

int main()
{
    if (member.marker != 0)
        return 1;
    if (&member != &static_const<empty_value>::value)
        return 2;
    if (copied.marker != 0)
        return 3;
    if (counted.marker != 0 || &counted != &static_const<counted_value>::value)
        return 4;
    if (unevaluated != sizeof(int))
        return 5;
    return 0;
}
