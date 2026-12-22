// CPrime's *implicit free-function receiver*, a C-language extension: an
// object-qualified call that names no member calls the free function whose
// first parameter takes the receiver, passing the receiver's address as its
// first argument.  `Point p; p.length_sq()` is `length_sq(&p)`, and
// `p.translate(4, 5)` is `translate(&p, 4, 5)`.
//
// The extension is language-gated, and this file is the reason to write it down:
// the identical text in a `.cpp` translation unit is refused by cpc
// (`no matching member function 'Point::length_sq'`), so a compiler that
// accepted it everywhere would accept a program CPrime rejects.
typedef struct { int x; int y; } Point;

int length_sq(const Point *p) { return p->x * p->x + p->y * p->y; }

void translate(Point *p, int dx, int dy) {
  p->x += dx;
  p->y += dy;
}

extern "C" int printf(const char*, ...);

int main(void) {
  Point p = {1, 2};
  if (length_sq(&p) != 5) return 1;      /* the ordinary call, unchanged */
  if (p.length_sq() != 5) return 2;      /* const Point* receiver, no arguments */
  p.translate(4, 5);                     /* Point* receiver, two arguments */
  if (p.x != 5 || p.y != 7) return 3;
  const Point q = {3, 4};
  if (q.length_sq() != 25) return 4;     /* a const receiver still binds */
  printf("%d\n", p.x + p.y + q.x);
  return 0;
}
