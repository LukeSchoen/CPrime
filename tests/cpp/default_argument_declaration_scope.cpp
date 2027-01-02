int global_bias = 2;

int global_default(int value = global_bias) {
  return value;
}

namespace Settings {
  enum Choice { selected = 7 };
  int bias = 10;
  int read_bias() { return bias; }
  int ordinary(int value = selected + read_bias()) { return value; }

  template <class T>
  struct Box {
    T read(T value = selected + read_bias()) { return value; }
  };
}

namespace Caller {
  enum Choice { selected = 99 };
  int read_bias() { return 100; }

  int exercise() {
    int global_bias = 55;
    int selected = 66;
    Settings::Box<int> box;
    if (Settings::ordinary() != 17 || box.read() != 17) return 1;
    if (global_default() != 2) return 2;
    Settings::bias = 20;
    if (Settings::ordinary() != 27 || box.read() != 27) return 3;
    return 0;
  }
}

int main() {
  return Caller::exercise();
}
