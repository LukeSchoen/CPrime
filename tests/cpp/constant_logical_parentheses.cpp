constexpr bool first = '1' == '1' && (unsigned char)'2' == 0x32;
static_assert(first);
constexpr bool second = ('1' == '2') || (2);
static_assert(second);

int main() { return first && second ? 0 : 1; }
