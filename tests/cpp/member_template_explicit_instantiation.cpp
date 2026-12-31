// Explicit instantiation of overloaded member function templates must select
// the overload named by the instantiation's parameter list.
struct Loader {
  template <class T>
  int read(T &value) { return (int)value + 1; }

  template <class T>
  int read(T *value, int bias) { return (int)*value + bias; }
};

template int Loader::read<int>(int &value);
template int Loader::read<int>(int *value, int bias);

int main()
{
  Loader loader;
  int value = 4;
  int total = loader.read(value);
  total += loader.read(&value, 7);
  return total == 16 ? 0 : 1;
}
