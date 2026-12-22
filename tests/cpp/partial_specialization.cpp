// Partial specializations - the shape `<type_traits>` (and `<type_traits>`
// traits like `remove_pointer`, `is_pointer`) is built from.  A partial
// specialization keeps the primary's placeholders in its argument list; when a
// use matches that pattern the partial's body is used instead of the primary's.
extern "C" int printf(const char*, ...);

template <class T>
struct IsPtr { static const int value = 0; };
template <class T>
struct IsPtr<T*> { static const int value = 1; };

template <class T, class U>
struct Same { static const int value = 0; };
template <class T>
struct Same<T, T> { static const int value = 1; };

// A partial that both constrains the shape and extracts a piece of it: `Elem`
// names the element type of a pointer.
template <class T>
struct Elem { static const int value = 0; };
template <class T>
struct Elem<T*> { static const int value = sizeof(T); };

static_assert(IsPtr<int>::value == 0, "int is not a pointer");
static_assert(IsPtr<int*>::value == 1, "int* is a pointer");
static_assert(Same<int, int>::value == 1, "same types match");
static_assert(Same<int, char>::value == 0, "different types do not");
static_assert(Elem<char*>::value == 1, "char element");
static_assert(Elem<double*>::value == 8, "double element");

// The most-specialized match wins: `Same<T,T>` beats the primary for `Same<int,int>`
// even though both are viable.
int marker[Same<int, int>::value == 1 ? 2 : 1];

int main() {
  printf("%d %d %d %d\n", IsPtr<int>::value, IsPtr<int*>::value,
         Same<int, int>::value, Same<int, char>::value);
  printf("%d %d\n", Elem<char*>::value, Elem<double*>::value);
  printf("%d\n", (int)(sizeof(marker) / sizeof(marker[0])));
  return IsPtr<int*>::value + Same<int, int>::value;
}
