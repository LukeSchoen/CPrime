// Records: layout, assignment, nesting, arrays of records, bit-fields.
typedef struct Point { int x, y; } Point;
struct Line { Point a, b; };
struct Flags { unsigned int a : 3; unsigned int b : 5; unsigned int c : 8; };
union Word { unsigned int whole; unsigned char part[4]; };

int main() {
  Point p;
  p.x = 3;
  p.y = 4;
  Point q = p;
  q.x = 10;

  struct Line l;
  l.a = p;
  l.b = q;

  Point pts[3];
  pts[0] = p;
  pts[1] = q;
  pts[2].x = 1;
  pts[2].y = 2;

  struct Flags f;
  f.a = 5;
  f.b = 17;
  f.c = 200;

  union Word w;
  w.whole = 0x04030201;

  int total = 0;
  total += q.x + q.y;
  total += l.a.x + l.b.y;
  total += pts[0].x + pts[1].x + pts[2].y;
  total += (int)f.a + (int)f.b + (int)f.c;
  total += (int)w.part[0] + (int)w.part[3];
  total += (int)sizeof(Point);
  return total % 251;
}
