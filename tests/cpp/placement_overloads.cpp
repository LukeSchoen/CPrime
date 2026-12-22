#include <cstdio>

int evaluated;
int defaults;
int released;
int converted;
int constructed;

int default_argument() { ++defaults; return 11; }

void* operator new(unsigned long long size, int, int = default_argument()) {
  return ::operator new(size);
}
void operator delete(void* pointer, int first, int second) {
  if (first == 1 && second == 11) ++released;
  ::operator delete(pointer);
}

struct Tag { int value; } tag = {13};
struct Convert { operator Tag&() { ++converted; return tag; } };

void* operator new(unsigned long long size, Tag& argument, double value) {
  if (&argument != &tag || value != 2.5) throw 1;
  return ::operator new(size);
}
void operator delete(void* pointer, Tag& argument, double value) {
  if (&argument == &tag && value == 2.5) ++released;
  ::operator delete(pointer);
}

void* operator new(unsigned long long, int*) noexcept { return 0; }
void operator delete(void*, int*) noexcept { released += 100; }

struct Value {
  Value(int fail) {
    ++constructed;
    if (fail) throw 7;
  }
};

int argument() { return ++evaluated; }

int main() {
  try { new (argument()) Value(1); }
  catch (int code) { if (code != 7) return 1; }
  if (evaluated != 1 || defaults != 1 || released != 1 || constructed != 1)
    return 2;
  try { new (Convert(), 2.5) Value(1); }
  catch (int code) { if (code != 7) return 3; }
  if (converted != 1 || released != 2 || constructed != 2) return 4;
  Value* success = new (Convert(), 2.5) Value(0);
  if (converted != 2 || released != 2 || constructed != 3) return 5;
  delete success;
  Value* missing = new ((int*)0) Value(1);
  if (missing || released != 2 || constructed != 3) return 6;
  std::printf("ok %d %d %d\n", evaluated, defaults, converted);
  return 0;
}
