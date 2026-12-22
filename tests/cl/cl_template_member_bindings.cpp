#define clCPC 1

template <typename T>
struct Box
{
  T *Data();
  const T *Data() const;
  T *begin();
  const T *begin() const;
};

template <typename T>
T *Box<T>::Data() { return 0; }
template <typename T>
const T *Box<T>::Data() const { return 0; }
template <typename T>
T *Box<T>::begin() { return 0; }
template <typename T>
const T *Box<T>::begin() const { return 0; }

template <typename T>
struct Reversed
{
  T *begin();
  const T *begin() const;
};
template <typename T>
const T *Reversed<T>::begin() const { return 0; }
template <typename T>
T *Reversed<T>::begin() { return 0; }

template <long N>
constexpr long log2_static() { static_assert(N > 0, "positive"); return 1 + log2_static<(N >> 1)>(); }
template <>
constexpr long log2_static<1>() { return 0; }

template <long N>
constexpr long half_log2() { return N > 1 ? 1 + half_log2<(N >> 1)>() : 0; }

template <long N>
constexpr long twice_static() { return N * 2; }

static_assert(twice_static<3>() == 6, "constexpr template");
static_assert(log2_static<8>() == 3, "constexpr template specialization");
static_assert(half_log2<8>() == 3, "conditional recursive template");

struct Bits
{
  static const long width = 64;
  static const long shift = log2_static<width>();
  long address(long index) { return index >> shift; }
};

int main()
{
  Box<int> box;
  const Box<int> &view = box;
  int *a = box.Data();
  const int *b = view.Data();
  int *c = box.begin();
  const int *d = view.begin();
  Reversed<int> reversed;
  int *e = reversed.begin();
  const Reversed<int> &reversed_view = reversed;
  const int *f = reversed_view.begin();
  return a == b && b == c && c == d && d == e && e == f
         && Bits::shift == 6 && Bits().address(64) == 1 ? 0 : 1;
}
