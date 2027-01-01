struct Reader {
  typedef int& reference;
  int value;
  int& read() const { return const_cast<int&>(value); }
};

template<class U, typename U::reference (U::*Pointer)() const>
struct Signature;

int main() {
  return sizeof(Reader) == sizeof(int) ? 0 : 1;
}
