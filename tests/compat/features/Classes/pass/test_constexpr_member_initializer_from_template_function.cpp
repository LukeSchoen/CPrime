// EXPECT_EXIT: 0
#include <cstdint>
template<typename T> constexpr auto clMaxValue() { return T(9223372036854775807LL); }
struct S { static const int64_t TRIGGER = clMaxValue<int64_t>(); };
int main() { return S::TRIGGER == 9223372036854775807LL ? 0 : 1; }
