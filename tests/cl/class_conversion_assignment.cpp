struct clString {
  const char *data;
};

struct clPath {
  clPath(const char *path);
  clPath(const clString &path);
  clPath(clString &&path);
  clPath Resolve() const;
};

struct clVec2I {
  int x;
  int y;
  clVec2I(const int &value);
};

void probe(const clString &text) {
  clPath path = clPath(text).Resolve();
  clVec2I size(1);
  size = 0;
}
