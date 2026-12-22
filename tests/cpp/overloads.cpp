// Overload resolution: the ranking ladder decides which declaration a call
// means, for free functions and for member functions (G3.2).
extern "C" int printf(const char*, ...);

int pick(int)            { return 1; }
int pick(long)           { return 2; }
int pick(double)         { return 3; }
int pick(const char*)    { return 4; }
int pick(char)           { return 5; }

struct Box {
  int v;
  Box() { v = 0; }
  int get(int) const     { return 10; }
  int get(double) const  { return 20; }
  int get(const char*) const { return 30; }
};

int main() {
  short s = 3;
  long L = 4;
  float f = 1.5f;
  Box b;
  // int -> exact, long -> exact, double -> exact, char* -> exact, char -> promotion
  printf("%d %d %d %d\n", pick(1), pick(L), pick(2.5), pick("x"));
  printf("%d %d %d %d\n", pick('a'), pick(s), pick(f), pick((short)1));
  printf("%d %d %d\n", b.get(1), b.get(2.5), b.get("y"));
  return pick(7) + b.get(1);
}
