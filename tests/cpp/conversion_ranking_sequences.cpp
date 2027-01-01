struct A {};
struct B : A {};
struct C : B {};

int choose(A&) { return 1; }
int choose(B&) { return 2; }

struct Convertible {
  C value;
  operator C&() { return value; }
};

struct Value { int member; };
struct SafeBool {
  bool valid;
  operator int Value::*() const {
    if (valid) return &Value::member;
    return 0;
  }
};

int accept(bool value) { return value ? 3 : 4; }

int pointer_rank(const char* const*) { return 5; }
int pointer_rank(const void*) { return 6; }

int main() {
  C value;
  Convertible converted;
  char** pointer = 0;
  return choose(value) == 2 && choose(converted) == 2
      && accept(SafeBool{true}) == 3 && accept(SafeBool{false}) == 4
      && pointer_rank(pointer) == 5 ? 0 : 1;
}
