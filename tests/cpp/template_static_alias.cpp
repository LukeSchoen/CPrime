// A typedef naming a class-template instance still reaches the out-of-line
// definition of that instance's static data member.
extern "C" int printf(const char*, ...);

template<typename T>
struct Holder {
  static int value;
};

template<typename T>
int Holder<T>::value = 7;

typedef Holder<int> IntHolder;

int main() {
  printf("%d\n", IntHolder::value);
  return IntHolder::value;
}
