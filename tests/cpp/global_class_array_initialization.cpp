// A namespace-scope array of class objects runs every element's constructor
// before main, in element order.
static int constructed;

struct Element {
  int order;
  Element() : order(++constructed) {}
};

Element elements[3];

int main()
{
  return constructed == 3 && elements[0].order == 1 && elements[1].order == 2
             && elements[2].order == 3
         ? 0 : 1;
}
