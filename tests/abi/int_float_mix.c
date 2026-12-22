// The Windows x64 ABI assigns register slots by argument position: slots 0-3
// pair RCX/RDX/R8/R9 with XMM0-XMM3, and everything after the fourth argument
// travels on the stack in declaration order.  A small struct travels in the
// registers its *members* classify into, not as one blob.  A wrong row here
// shows up as a wrong *value*, which is why every call prints what it got.
int printf(const char*, ...);

struct S1 { char a; };
struct S2 { short a; short b; };
struct S4 { int a; };
struct S8 { int a; int b; };
struct S12 { int a; int b; int c; };      // larger than 8 bytes: by address
struct F1 { float x; };
struct F2 { float x; float y; };
struct D1 { double x; };
struct Mix { int i; float f; };           // 8 bytes: one integer register

int take1(struct S1 s) { return s.a; }
int take2(struct S2 s) { return s.a + s.b; }
int take4(struct S4 s) { return s.a; }
int take8(struct S8 s) { return s.a * 100 + s.b; }
int take12(struct S12 s) { return s.a * 100 + s.b * 10 + s.c; }
float takef1(struct F1 s) { return s.x; }
float takef2(struct F2 s) { return s.x + s.y; }
double taked1(struct D1 s) { return s.x; }
float takemix(struct Mix s) { return (float)s.i + s.f; }

struct S8 make8(int a, int b) {
  struct S8 s;
  s.a = a;
  s.b = b;
  return s;
}

int many_i(int a, int b, int c, int d, int e, int f, int g, int h) {
  return a + b * 2 + c * 3 + d * 4 + e * 5 + f * 6 + g * 7 + h * 8;
}

double many_f(double a, double b, double c, double d, double e, double f) {
  return a + b * 2 + c * 3 + d * 4 + e * 5 + f * 6;
}

double mixed(int a, double b, int c, double d, int e, double f, int g, double h) {
  return a + b * 2 + c * 3 + d * 4 + e * 5 + f * 6 + g * 7 + h * 8;
}

int main() {
  struct S1 s1;
  struct S2 s2;
  struct S4 s4;
  struct S8 s8;
  struct S12 s12;
  struct F1 f1;
  struct F2 f2;
  struct D1 d1;
  struct Mix mx;
  s1.a = 1;
  s2.a = 2; s2.b = 3;
  s4.a = 4;
  s8.a = 5; s8.b = 6;
  s12.a = 7; s12.b = 8; s12.c = 9;
  f1.x = 1.5f;
  f2.x = 2.5f; f2.y = 3.25f;
  d1.x = 4.75;
  mx.i = 10; mx.f = 0.5f;

  printf("%d %d %d %d %d\n", take1(s1), take2(s2), take4(s4), take8(s8), take12(s12));
  printf("%d %d %d\n", (int)(takef1(f1) * 2.0f), (int)(takef2(f2) * 4.0f),
         (int)(taked1(d1) * 4.0));
  printf("%d\n", (int)(takemix(mx) * 2.0f));
  printf("%d %d\n", make8(1, 2).a, make8(3, 4).b);
  printf("%d\n", many_i(1, 2, 3, 4, 5, 6, 7, 8));
  printf("%d\n", (int)(many_f(1, 2, 3, 4, 5, 6) * 2.0));
  printf("%d\n", (int)(mixed(1, 2, 3, 4, 5, 6, 7, 8) * 2.0));
  printf("%d %f %d %s\n", 42, 1.5, 7, "tail");   // varargs: the same registers
  // A variadic call with more floating arguments than XMM registers: the fifth
  // and later go on the stack, and the integer "shadow" of an argument that
  // travelled in a register must not be emitted for one that did not (a sixth
  // double used to be read from the fifth's shadow).
  printf("%f %f %f %f %f %f\n", many_f(1, 2, 3, 4, 5, 6), 2.5, 3.5, 4.5, 5.5, 6.5);
  return 0;
}
