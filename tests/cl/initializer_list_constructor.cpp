namespace std {
template <typename T>
class initializer_list {
public:
  const T *begin;
  unsigned long long size;
};
}

template <typename T>
class List {
public:
  List();
  List(const std::initializer_list<T> &values);
};

void AddRows(std::initializer_list<List<unsigned char>> rows);

int main()
{
  List<const char *> words =
      {"is", "am", "are", "was", "were", "be", "being", "been"};
  AddRows({
      {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
      {0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0},
      {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}});
  return 0;
}
