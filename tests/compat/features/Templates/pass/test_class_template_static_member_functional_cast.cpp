/* A class template's `static constexpr T value = T{};` member, the shape
   `nlohmann/json.hpp`'s `detail::static_const` uses for its function objects
   and that json.hpp reads through a file-scope `constexpr const auto&`.  The
   member is compiled while the instantiation's body is replayed, and the
   replay can run inside the no-evaluation type inference of the reference's
   initializer: the value-initialized temporary still has to be an
   evaluation-owned object whose zero-filled subobjects are recorded, or the
   member reports `initializer element is not constant`. */
// EXPECT_EXIT: 0

template <typename T>
struct static_const
{
    static constexpr T value = T{};
};

/* The same member with the type named concretely, so only the replay - not a
   dependent argument - is what the member is compiled through. */
struct empty_value
{
    int marker;
};

template <typename T>
struct concrete_const
{
    static constexpr empty_value value = empty_value{};
};

/* A functional cast with an argument, so the recorded value is not the zero
   fill of an empty object. */
struct seeded_value
{
    int marker;
};

template <typename T>
struct seeded_const
{
    static constexpr T value = T{7};
};

constexpr const auto &member = static_const<empty_value>::value;
constexpr auto concrete = concrete_const<int>::value;
constexpr auto seeded = seeded_const<seeded_value>::value;

int main()
{
    if (member.marker != 0)
        return 1;
    if (concrete.marker != 0)
        return 2;
    if (seeded.marker != 7)
        return 3;
    /* The reference names the member itself, so the object has to exist with
       the recorded bytes. */
    if (&member != &static_const<empty_value>::value)
        return 4;
    return 0;
}
