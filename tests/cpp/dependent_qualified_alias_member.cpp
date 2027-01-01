template<class T> struct Holder;

struct Leaf {
  int marker;
  typedef int Value;
  typedef Holder<Leaf> Alias;
};

template<class T> struct Holder {
  typedef Leaf Value;
  typename T::Alias::Value member;
};

struct Wrapper {
  typedef Holder<Leaf> Alias;
};

int main() {
  Holder<Wrapper> value;
  value.member.marker = 7;
  return value.member.marker == 7 ? 0 : 1;
}
