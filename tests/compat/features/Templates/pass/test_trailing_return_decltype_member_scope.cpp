// EXPECT_EXIT: 0
// A member declaration's trailing return type is parsed at class scope, so an
// unqualified member name or `this->member` in its `decltype` operand names a
// field of the class being defined, not an undeclared identifier.
struct Point {
    int x;
    int y;
    auto Area() const -> decltype(x * y) { return x * y; }
    auto Sum() const -> decltype(this->x + this->y) { return x + y; }
    auto Shift() -> decltype(this->x) { return x; }
};

template<class T> struct Vector2 {
    T x;
    T y;
    struct Depth {
        T z;
        auto Cube() const -> decltype(z * z * z) { return z * z * z; }
    };
    auto Area() const -> decltype(x * y) { return x * y; }
    auto Sum() const -> decltype(this->x + this->y) { return x + y; }
    template<class U> auto Shifted(const U &v) const -> decltype(x >> v)
    { return x >> v; }
};

int main() {
    Point point = {3, 4};
    if (point.Area() != 12) return 1;
    if (point.Sum() != 7) return 2;
    if (point.Shift() != 3) return 7;

    Vector2<int> vector = {5, 6};
    if (vector.Area() != 30) return 3;
    if (vector.Sum() != 11) return 4;
    if (vector.Shifted(1) != 2) return 5;

    Vector2<int>::Depth depth = {3};
    if (depth.Cube() != 27) return 6;
    return 0;
}
