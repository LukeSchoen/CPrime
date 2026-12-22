// An unscoped enumerator declared in a class is a constant member.  Reading
// `obj.Count` or `ptr->Count` must fold to the enumerator value and never load
// the object's first bytes, for plain and instantiated class types alike.
extern "C" int printf(const char*, ...);

struct Plain
{
  int first;
  int second;
  enum { ElementCount = 2 };
};

template<typename T>
struct Templated
{
  T first;
  T second;
  enum { ElementCount = 3 };
};

int main()
{
  Plain plain = {};
  plain.first = 7;
  Plain* ptr = &plain;

  Templated<float> templated = {};
  templated.first = 9.0f;

  printf("%d %d %d\n", plain.ElementCount, ptr->ElementCount,
         templated.ElementCount);
  return 0;
}
