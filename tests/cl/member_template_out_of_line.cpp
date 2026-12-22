class Reader {
 public:
  template <typename T>
  T Read();
};

template <typename T>
T Reader::Read() {
  return T();
}

int main() {
  Reader reader;
  return reader.Read<int>();
}
