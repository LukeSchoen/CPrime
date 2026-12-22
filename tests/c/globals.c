// Storage duration: globals, internal statics, and the initializers they take.
int counter = 7;
static int hidden = 11;
int table[4] = {1, 2, 3, 4};
const char* names[3] = {"one", "two", "three"};
char greeting[] = "hi";
enum Colour { RED = 3, GREEN, BLUE = 10 };

static int bump() { return ++counter; }

int main() {
  int total = counter + hidden;
  total += table[0] + table[3];
  total += (int)(names[1][0] + names[2][0]);
  total += (int)greeting[0];
  total += GREEN + BLUE + RED;
  total += bump() + bump();
  static int local_static = 5;
  local_static += 2;
  total += local_static;
  return total % 251;
}
