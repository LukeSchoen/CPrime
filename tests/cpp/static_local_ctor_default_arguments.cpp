// A block-scope static object's one-time constructor call must still evaluate
// omitted default arguments instead of using whatever its parameter registers
// happened to hold.
extern "C" int printf(const char *, ...);

struct Camera {
  int fieldOfView;
  Camera(int value = 60) : fieldOfView(value) {}
};

int main() {
  static Camera camera;
  printf("%d\n", camera.fieldOfView);
  return camera.fieldOfView == 60 ? 0 : 1;
}
