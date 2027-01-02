template <class T>
concept Addable = requires(T& value) { value + 0; };

template <class T>
concept FitsInt = sizeof(T) <= sizeof(int);

template <Addable T>
T twice(T value) { return value + value; }

template <FitsInt T>
int width_of() { return (int)sizeof(T); }

int main() {
  if (twice(3) != 6) return 1;
  if (width_of<int>() != 4) return 2;
  return 0;
}
