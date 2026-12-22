template <typename T>
struct RemoveReference {
  typedef T type;
};

template <typename T>
struct RemoveReference<T &> {
  typedef T type;
};

template <typename T>
struct RemoveReference<T &&> {
  typedef T type;
};

template <typename T>
T &&ForwardTo(typename RemoveReference<T>::type &value) {
  return static_cast<T &&>(value);
}

template <typename T>
T &&ForwardTo(typename RemoveReference<T>::type &&value) {
  return static_cast<T &&>(value);
}

template <typename T, typename... Args>
void Construct(T *target, Args &&...args) {
  new (target) T(ForwardTo<Args>(args)...);
}

template <typename T>
class Pool {
public:
  class Iterator {
  public:
    Iterator(Pool *pool, long index) : pool(pool), index(index) {}
    Iterator &operator++() { ++index; return *this; }
    T &operator*() { return pool->data[index]; }
    bool operator!=(const Iterator &other) const {
      return pool != other.pool || index != other.index;
    }

  private:
    Pool *pool;
    long index;
  };

  Pool() : data(0), count(0) {}

  template <typename... Args>
  long Emplace(Args &&...args) {
    long index = count++;
    Construct(data + index, ForwardTo<Args>(args)...);
    return index;
  }

  Iterator begin() { return Iterator(this, 0); }
  Iterator end() { return Iterator(this, count); }

private:
  T *data;
  long count;
};

template <typename Key, typename Value>
struct HashMap {
  struct Entry {
    Entry(Key key, Value value) : key(key), value(value) {}
    Key key;
    Value value;
  };

  auto begin() { return entries.begin(); }
  auto end() { return entries.end(); }

  Pool<Entry> entries;
};

int main() {
  HashMap<int, int> map;
  map.entries.Emplace(1, 2);
  map.entries.Emplace(3, 4);

  int sum = 0;
  for (auto it = map.begin(); it != map.end(); ++it)
    sum += (*it).key + (*it).value;
  return sum == 10 ? 0 : 1;
}
