template<class T>
struct Ref {
  T& value;
};

struct Object {
  int value;
  int read() const { return value; }
};

template<class R, class C, class... Args>
int select(R (C::*)(Args...) const, Ref<const C>, Args...) {
  return 1;
}

template<class R, class C, class O>
int select(R C::*, Ref<O>) {
  return 2;
}

int main() {
  Object object = {7};
  return select(&Object::read, Ref<const Object>{object}) != 1;
}
