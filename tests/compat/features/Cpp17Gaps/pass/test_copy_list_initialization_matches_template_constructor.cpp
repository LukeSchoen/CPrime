// EXPECT_COMPILE_ARGS: -std=c++17
// Copy-list-initialization `m_verts({a, b, c, d})` has to match the explicit
// four-argument template constructor of `Vec4<Vec3>`; it used to report "no
// matching constructor ... with 4 list-initializer elements" while the
// direct-initialization spelling compiled.

struct Vec3
{
  int value;
  Vec3(int v) : value(v) {}
};

template<class T>
struct Vec4
{
  T a, b, c, d;

  template<class A, class B, class C, class D>
  explicit Vec4(A x, B y, C z, D w) : a(x), b(y), c(z), d(w) {}
};

struct Quad
{
  Vec4<Vec3> m_verts;
  Quad(Vec3 a, Vec3 b, Vec3 c, Vec3 d) : m_verts({a, b, c, d}) {}
};

int main()
{
  Quad quad(Vec3(1), Vec3(2), Vec3(3), Vec3(4));
  return quad.m_verts.a.value == 1 && quad.m_verts.d.value == 4 ? 0 : 1;
}
