// A constructor initializer naming an implicit derived copy or move must walk
// the derived class's non-trivial base instead of raw-copying its bytes.
// Raw copies duplicate the base's owning pointer and free it twice.
extern "C" int printf(const char *, ...);

struct Buffer {
  int *p;
  Buffer() : p(new int(0)) {}
  Buffer(const Buffer &o) : p(new int(*o.p)) {}
  Buffer(Buffer &&o) : p(o.p) { o.p = nullptr; }
  ~Buffer() { delete p; }
};

struct Image : Buffer {};

struct Draw {
  Image image;
  Draw() : image() {}
  Draw(const Draw &o) : image(o.image) {}
  Draw(Draw &&o) : image(static_cast<Image &&>(o.image)) {}
};

int main() {
  Draw original;
  *original.image.p = 41;
  Draw copied = original;
  *copied.image.p = 7;
  Draw moved = static_cast<Draw &&>(copied);

  printf("%d %d %d\n",
         *original.image.p,
         copied.image.p ? 1 : 0,
         *moved.image.p);
  return 0;
}
