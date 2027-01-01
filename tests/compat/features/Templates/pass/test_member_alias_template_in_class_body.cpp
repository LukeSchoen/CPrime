/* A member alias template is usable unqualified inside the class body that
   declares it.  The class-body declaration path reached `Ptr<int> value;`
   with the alias's plain name and nothing there mapped it to the class
   scope, so the type was read as a declarator and stopped at the name
   ("';' expected (got 'Ptr')"); the same name in a member function body or a
   member initializer was "'Ptr' undeclared".  A qualified use
   (`Holder::Ptr<int>` outside), a plain member alias and a member class
   template already worked.  The class-template spelling beside
   `template<class... Inner> using Fn = ...;` is covered too. */
// EXPECT_EXIT: 0
struct Holder {
  template <class T> using Ptr = T *;
  Ptr<int> value;
  int width = sizeof(Ptr<int>);
  int probe() {
    Ptr<int> local = nullptr;
    return local ? 1 : 0;
  }
};

/* The alias is instantiated with the enclosing pack, inside the class body. */
template <class... Args>
struct AliasMember {
  template <class... Inner> using Fn = int (*)(Inner...);
  Fn<Args...> handler;
};

/* Controls that already worked: the same alias used from outside the class,
   a plain (non-template) member alias, and a member class template. */
struct Plain {
  using Value = int;
  Value v;
};

struct Nested {
  template <class T> struct Box { T value; };
  Box<int> box;
};

struct OutsideOnly {
  template <class T> using Ptr = T *;
};
OutsideOnly::Ptr<int> outside;

int main() {
  Holder h;
  h.value = nullptr;
  if (h.probe() != 0) return 1;
  if (h.width != (int)sizeof(void *)) return 2;
  Plain p;
  p.v = 3;
  if (p.v != 3) return 3;
  Nested n;
  n.box.value = 4;
  if (n.box.value != 4) return 4;
  outside = nullptr;
  AliasMember<int, float> alias;
  alias.handler = nullptr;
  return 0;
}
