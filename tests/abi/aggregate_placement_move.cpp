extern "C" void *malloc(unsigned long long);
extern "C" void free(void *);

struct Key
{
  char *data;
  Key() : data(nullptr) {}
  Key(Key &&other) : data(other.data) { other.data = nullptr; }
  ~Key() { free(data); }
};

struct Entry
{
  Key key;
  int value;
};

template <typename T, typename... Args>
void construct(T *target, Args &&...args)
{
  new(target) T(static_cast<Args &&>(args)...);
}

int main()
{
  Entry old;
  old.value = 7;
  old.key.data = (char *)malloc(8);
  Entry *pool = (Entry *)malloc(sizeof(Entry));
  if (!pool) return 1;
  construct(pool, static_cast<Entry &&>(old));
  int ok = old.key.data == nullptr && pool->key.data != nullptr &&
           pool->value == 7;
  pool->~Entry();
  free(pool);
  return ok ? 0 : 2;
}
