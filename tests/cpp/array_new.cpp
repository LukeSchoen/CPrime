// The extent of a new-expression is an ordinary expression, not a constant:
// `new int[n]` with a run-time `n` allocates, and the storage it hands back is
// read and written.  A `new T[n]` inside a class template - the element type is
// the template's own parameter - is the allocation every container's growth
// step is written with, and `new int[rows][4]` is the shape where the extent
// comes *before* the element type's own suffix (so the extent is the
// expression's and `[4]` belongs to the type).
extern "C" int printf(const char*, ...);

static int fill(int* p, int n) {
  for (int i = 0; i < n; i++) p[i] = i * i;
  return p[n - 1];
}

template <class T>
struct Buffer {
  T*  data;
  int count;
  Buffer(int n) : data(new T[n]), count(n) {
    for (int i = 0; i < n; i++) data[i] = T();
  }
  ~Buffer() { delete[] data; }
  T& operator[](int i) { return data[i]; }
};

int main() {
  int n = 5;
  int* squares = new int[n];
  if (fill(squares, n) != 16) return 1;
  int total = 0;
  for (int i = 0; i < n; i++) total += squares[i];
  delete[] squares;
  printf("%d\n", total);

  int m = 4;
  Buffer<int> b(m);
  for (int i = 0; i < m; i++) b[i] = i + 10;
  int sum = 0;
  for (int i = 0; i < m; i++) sum += b[i];
  printf("%d\n", sum);

  int rows = 3;
  int (*grid)[4] = new int[rows][4];
  for (int r = 0; r < rows; r++)
    for (int c = 0; c < 4; c++) grid[r][c] = r * 4 + c;
  printf("%d %d\n", grid[2][3], grid[1][0]);
  delete[] grid;
  return 0;
}
