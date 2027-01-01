template<class... T> struct box {};

template<class T> struct head;
template<class A, class... Rest>
struct head<box<A, Rest...> > {
  typedef A type;
};

int main() {
  return sizeof(head<box<char, int> >::type) != sizeof(char);
}
