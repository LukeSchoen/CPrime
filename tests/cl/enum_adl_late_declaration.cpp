enum Colour {
  Red
};

template <typename T>
int Hash(const T &value) {
  return -1;
}

template <typename T>
struct Hasher {
  int operator()(const T &value) const {
    return Hash(value);
  }
};

int Hash(const Colour &value) {
  return 7;
}

int main() {
  Hasher<Colour> colourHasher;
  return colourHasher(Red) == 7 ? 0 : 1;
}
