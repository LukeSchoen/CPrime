// A function-like attribute macro in front of a class member's declarator:
// nlohmann/json.hpp:6123 writes
//
//     JSON_HEDLEY_NON_NULL(2)
//     explicit file_input_adapter(std::FILE* f) noexcept
//
// which expands to `__attribute__((__nonnull__(2)))` for this compiler.  The
// in-class lifecycle probe consumed attributes and inline/constexpr/virtual
// specifiers before a constructor or destructor name but stopped at
// `explicit`, so the ordinary member parser read the attribute as the whole
// declaration and reported `';' expected (got 'explicit')`.
//
// The probe now consumes `explicit` too, and it recognizes the C++11
// `[[...]]` attribute spelling it previously skipped over, so an attribute in
// front of any lifecycle declarator parses and the constructor stays
// explicit: an implicit conversion still finds no viable constructor.

#define NON_NULL(...) __attribute__((__nonnull__(__VA_ARGS__)))

struct adapter
{
    NON_NULL(2)
    explicit adapter(int *f) noexcept : m_file(f) {}

    int *m_file;
};

struct marked
{
    [[nodiscard]]
    explicit marked(int *f) noexcept : m_file(f) {}

    NON_NULL(1)
    explicit operator bool() const { return m_file != 0; }

    int *m_file;
};

// The controls: an attribute before a non-explicit constructor and before an
// ordinary member function keep working.
struct control
{
    NON_NULL(2)
    control(int *f) noexcept : m_file(f) {}

    NON_NULL(1)
    static int deref(int *p) { return p != 0; }

    int *m_file;
};

int main()
{
    int x = 0;

    adapter a(&x);
    if (a.m_file != &x)
        return 1;

    marked m(&x);
    if (!static_cast<bool>(m))
        return 2;

    control c(&x);
    if (c.m_file != &x)
        return 3;
    if (!control::deref(&x))
        return 4;
    if (control::deref(0))
        return 5;

    return 0;
}
