using i64 = long long;

struct Writer {
  i64 bytes;
};

template <typename T>
struct Box {
  T *values;

  T *Data() { return values; }
  i64 Size() const { return 1; }
};

template <typename T>
i64 StreamWrite(const T *values, i64 count, Writer *writer)
{
  static_assert(false, "StreamWrite is not defined for this type.");
}

inline i64 StreamWrite(const int *values, i64 count, Writer *writer)
{
  writer->bytes += count * sizeof(int);
  return count;
}

struct Value {
  int value;

  friend i64 StreamWrite(const Value *values, i64 count, Writer *writer);
};

template <typename T>
inline i64 StreamWrite(const Box<T> *boxes, i64 count, Writer *writer)
{
  i64 done = 0;
  for (i64 i = 0; i < count; ++i)
    done += StreamWrite(boxes[i].Data(), boxes[i].Size(), writer);
  return done;
}

i64 StreamWrite(const Value *values, i64 count, Writer *writer)
{
  writer->bytes += count * sizeof(Value);
  return count;
}

int main()
{
  int values[2] = {3, 5};
  Value value = {7};
  Box<int> ints = {values};
  Box<Value> wrapped = {&value};
  Writer writer = {0};
  if (StreamWrite(values, 2, &writer) != 2) return 1;
  if (StreamWrite(&ints, 1, &writer) != 1) return 2;
  if (StreamWrite(&wrapped, 1, &writer) != 1) return 3;
  return writer.bytes == 16 ? 0 : 4;
}
