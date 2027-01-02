struct small_type { char byte; };
struct large_type { char bytes[2]; };

template<class T>
struct has_member {
  template<int T::*> struct probe;
  template<class U> static small_type check(probe<&U::value>*);
  template<class U> static large_type check(...);
  static const bool value = sizeof(check<T>(0)) == sizeof(small_type);
};

struct Member { int value; };
struct Static { static int value; };
int Static::value = 0;

int main() {
  if (!has_member<Member>::value) return 1;
  if (has_member<Static>::value) return 2;
  return 0;
}
