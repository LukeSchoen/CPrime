/* A file-scope `constexpr double`/`float` is a constant expression whose
   value the constant probe can read.  Only the integral spellings recorded a
   value on the symbol, so `static_assert(scale > 2.0, ...)` on a
   floating-point scalar stopped at "constant expression expected" for the
   explicit type, the `auto` spelling, a class `static constexpr` member and a
   block-scope constant.  The declaration now records the floating value the
   same way an integral one does, and the reader supplies it in every constant
   context (static assertion, array bound and template argument). */
// EXPECT_EXIT: 0

constexpr double scale = 2.5;
constexpr float ratio = 1.5f;
constexpr auto deduced = 4.5;
constexpr int integer_control = 4;

static_assert(scale > 2.0, "double");
static_assert(ratio > 1.0f, "float");
static_assert(deduced > 4.0, "auto");

struct Holder {
    static constexpr double value = 0.25;
};
static_assert(Holder::value < 1.0, "class static member");

int table[(int)(scale * 2.0)];

template <int N>
struct box {
    static const int value = N;
};
static_assert(box<(int)(ratio * 2.0f)>::value == 3, "template argument");

int main()
{
    constexpr double local = 3.5;
    static_assert(local > 3.0, "block scope");
    if (scale + ratio + deduced + Holder::value != 8.75) return 1;
    if (integer_control != 4) return 2;
    return sizeof(table) / sizeof(table[0]) == 5 ? 0 : 3;
}
