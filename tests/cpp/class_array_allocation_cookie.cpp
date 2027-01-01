static unsigned long long allocated, released;

struct Element {
  int value;
  static void* operator new[](unsigned long long size) {
    allocated = size;
    return ::operator new[](size);
  }
  static void operator delete[](void* pointer, unsigned long long size) {
    released = size;
    ::operator delete[](pointer);
  }
};

int main() {
  Element* array = new Element[3];
  delete[] array;
  return allocated != 0 && allocated == released ? 0 : 1;
}
