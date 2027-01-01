struct Reference {
  int *pointer;
  explicit Reference(int& value) : pointer(&value) {}
  operator int&() const { return *pointer; }
};

struct Wide {
  operator long() const { return 23; }
};

int read(const int& value) { return value; }

int main() {
  int value = 9;
  Reference reference(value);
  int copy = reference;
  if (copy != 9 || read(reference) != 9) return 1;
  Wide wide;
  int converted = wide;
  return converted != 23 || read(wide) != 23;
}
