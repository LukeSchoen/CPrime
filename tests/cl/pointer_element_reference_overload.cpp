using i64 = long long;

struct Entity
{
  int value;
};

int selected;
Entity *stored;

template <typename T>
class List
{
public:
  void PushBack(T &&value);
  void PushBack(const T &value);
  void PushBack(const T *pValues, i64 count = 1);
  void PushBack(T *pValues, i64 count, bool moveValues = false);

  void Insert(i64 index, T &&value);
  void Insert(i64 index, const T &value);
  void Insert(i64 index, const T *pValues, i64 count);
  void Insert(i64 index, T *pValues, i64 count = 1, bool moveValues = false);

  i64 size;
};

template <typename T>
void List<T>::PushBack(T &&value)
{
  Insert(size, static_cast<T &&>(value));
}

template <typename T>
void List<T>::PushBack(const T &value)
{
  Insert(size, value);
}

template <typename T>
void List<T>::PushBack(const T *pValues, i64 count)
{
  Insert(size, pValues, count);
}

template <typename T>
void List<T>::PushBack(T *pValues, i64 count, bool moveValues)
{
  Insert(size, pValues, count, moveValues);
}

template <typename T>
void List<T>::Insert(i64 index, T &&value)
{
  selected = 1;
  stored = value;
  size++;
}

template <typename T>
void List<T>::Insert(i64 index, const T &value)
{
  selected = 2;
  Insert(index, &value, 1);
}

template <typename T>
void List<T>::Insert(i64 index, const T *pValues, i64 count)
{
  selected = 3;
  stored = pValues[0];
  size += count;
}

template <typename T>
void List<T>::Insert(i64 index, T *pValues, i64 count, bool moveValues)
{
  selected = 4;
  stored = pValues[0];
  size += count;
}

int main()
{
  Entity entity = { 7 };
  Entity *pointer = &entity;
  List<Entity *> list;
  list.size = 0;
  list.PushBack(pointer);
  return selected == 3 && stored == pointer && list.size == 1 ? 0 : 1;
}
