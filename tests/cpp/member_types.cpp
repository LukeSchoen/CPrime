// The types a class declares for itself.  A nested `typedef` is a *member*, and
// the members written after it have to see it: `typedef T value_type; value_type*
// begin_;` is how a real class is written, and a `typedef` whose type is another
// nested `typedef` (`typedef const_iterator iterator;`) is the same rule twice.
//
// The class's own member list is not published until its body ends, so the name
// is bound in the class scope as it is declared - which is what this proves.
#include <cstdio>

struct Buffer {
  typedef char value_type;
  typedef value_type* pointer;
  typedef const value_type* const_pointer;
  typedef const_pointer const_iterator;
  typedef const_iterator iterator;

  struct Cursor {
    int at;
    Cursor() : at(0) {}
  };

  // Members declared *after* the typedefs use them: a pointer to the element, the
  // iterator type twice removed, and one of the class's own nested classes.
  pointer data;
  const_iterator begin;
  int size;
  Cursor cursor;

  Buffer() : data(0), begin(0), size(0) {}

  // A `static const` member whose initializer is a *cast* - the way every header
  // writes the largest value of a size type - has to fold to a constant, and a
  // default argument that names it has to resolve when a call site replays it.
  static const unsigned long long npos = (unsigned long long)-1;
  static const unsigned char narrow = (unsigned char)300;
  int width(unsigned long long count = npos) const {
    return count == npos ? -1 : (int)count;
  }

  // A member function uses the nested names too.
  value_type first() const { return data[0]; }
  const_iterator finish() const { return begin + size; }
};

int main() {
  char bytes[4];
  bytes[0] = 'a';
  bytes[1] = 'b';
  bytes[2] = 'c';
  bytes[3] = 0;

  Buffer b;
  b.data = bytes;
  b.begin = bytes;
  b.size = 3;

  printf("%c %c %d\n", b.first(), b.data[2], (int)(b.finish() - b.begin));
  printf("%d %d %d\n", (int)sizeof(Buffer::value_type),
         (int)sizeof(Buffer::pointer), (int)sizeof(Buffer::iterator));
  printf("%d\n", b.cursor.at);
  printf("%d %d %d\n", b.width(), b.width(4), (int)Buffer::narrow);
  return 0;
}
