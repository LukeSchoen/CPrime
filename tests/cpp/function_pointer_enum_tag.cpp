// A function-pointer typedef writes `enum Level` while a compatible callback
// definition writes the injected enum name `Level`.  Both spellings are the
// same parameter type and must form an exact function-signature match.
#include <cstdio>

enum Level {
  LevelInfo = 2
};

typedef void (*Callback)(enum Level level, const char *text, void *user);

static void Logger(Level level, const char *text, void *) {
  printf("%d %s\n", (int)level, text);
}

static void Install(Callback callback) {
  callback(LevelInfo, "ok", 0);
}

int main() {
  Install(Logger);
  return 0;
}
