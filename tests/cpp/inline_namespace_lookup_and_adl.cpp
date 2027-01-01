namespace api {
  inline namespace v1 {
    int call(int) { return 1; }
    struct Value {};
    int inspect(Value) { return 4; }
  }
  int call(double) { return 2; }
}

using namespace api;

int main() {
  api::Value value;
  return call(1) == 1 && api::call(1.0) == 2 && inspect(value) == 4 ? 0 : 1;
}
