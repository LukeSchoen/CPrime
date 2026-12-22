// An instance declared beside its primary shares the language name.  A later
// member-body replay must still recover the primary for a written `Array<T>`.
extern "C" int printf(const char*, ...);

template <class T>
struct Array {
  T value;
  Array Replace() const {
    Array<T> result = *this;
    return result;
  }
};

int main() {
  Array<int> source;
  source.value = 7;
  printf("%d\n", source.Replace().value);
  return 0;
}
