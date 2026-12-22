using i64 = long long;

struct Writer {
  i64 bytes;
};

template <typename T>
i64 StreamWrite(const T *values, i64 count, Writer *writer)
{
  static_assert(false, "StreamWrite is not defined for this type.");
}

struct Unsupported {
  int value;
};

int main()
{
  Unsupported value = {1};
  Writer writer = {0};
  return StreamWrite(&value, 1, &writer);
}
