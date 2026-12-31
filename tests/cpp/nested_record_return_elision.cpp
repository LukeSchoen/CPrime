// The destination of `Result result = make(path_text().c_str())` belongs only
// to the outer call.  A nested record-returning call in its argument must use
// its own temporary instead of consuming the outer result's elision target.
#include <cstdio>
#include <cstring>

struct Text {
  char data[32];

  explicit Text(const char *value) {
    std::memset(data, 0, sizeof(data));
    std::strcpy(data, value);
  }

  const char *c_str() const { return data; }
};

struct PathValue {
  char data[32];

  PathValue(const char *value) {
    std::memset(data, 0, sizeof(data));
    std::strcpy(data, value);
  }
};

struct Result {
  char data[32];
};

static Result make_result(PathValue path) {
  Result result = {};
  std::strcpy(result.data, "made:");
  std::strcat(result.data, path.data);
  return result;
}

int main() {
  Result result = make_result(Text("nested").c_str());
  printf("%s\n", result.data);
  return std::strcmp(result.data, "made:nested") == 0 ? 0 : 1;
}
