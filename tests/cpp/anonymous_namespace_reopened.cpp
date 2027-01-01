// Unqualified lookup must retain unnamed-namespace injection across reopened
// namespaces and frozen template scopes.
extern "C" int printf(const char*, ...);

namespace {
int hidden = 4;
}
namespace {
int adjust(int value) { return value + hidden; }
}

template <class T>
int from_scope(T value) {
  return adjust(value) + hidden;
}

namespace outer {
namespace {
int secret = 7;
}
int first() { return secret; }
}

namespace outer {
namespace {
int other = 3;
}
int second() { return secret + other; }
}

int main() {
  printf("%d %d %d\n", from_scope(5), outer::first(), outer::second());
  return 0;
}
