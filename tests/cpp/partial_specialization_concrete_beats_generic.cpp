template<unsigned N, class T> struct element;
template<class T> struct element<0, T> { typedef int type; };
template<unsigned N, class T> struct element<N, T> { typedef long type; };

int main() {
  return sizeof(element<0, char>::type) != sizeof(int)
      || sizeof(element<1, char>::type) != sizeof(long);
}
