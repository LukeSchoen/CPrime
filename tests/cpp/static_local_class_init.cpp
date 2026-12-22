#include <cstdio>

static int constructions = 0;

struct Text
{
  int first;
  Text(const char *text) : first(text[0]) { constructions++; }
};

static int read_static()
{
  static Text text = "Q";
  return text.first;
}

int main()
{
  int first = read_static();
  int second = read_static();
  printf("%d %d %d\n", first, second, constructions);
  return first == 'Q' && second == 'Q' && constructions == 1 ? 0 : 1;
}
