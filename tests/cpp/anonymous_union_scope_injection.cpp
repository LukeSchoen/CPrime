static union {
  int global_value;
  unsigned global_bits;
};

template <typename T>
int nested_block_scope(T value) {
  union {
    union { T stored; };
  };
  stored = value;
  return stored == value ? 1 : 0;
}

struct Holder {
  struct {
    union { int value; };
  };
};

int main() {
  union {
    int value;
    unsigned bits;
  };
  value = 37;
  global_value = 19;
  if (bits != 37 || global_bits != 19)
    return 1;
  Holder holder;
  holder.value = 9;
  if (holder.value != 9 || !nested_block_scope(11))
    return 2;
  return 0;
}
