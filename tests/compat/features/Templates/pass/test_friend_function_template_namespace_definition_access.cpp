/* A function template declared as a friend inside a class and then defined at
   namespace scope is the same template.  The namespace-scope definition makes
   it visible to ordinary lookup, but the template keeps its friendship with
   the declaring class, so a specialization's body may name that class's
   private members.  The compiler used to drop the friendship together with
   the ADL-only visibility when the two declarations merged, so the body of
   `access` reported `member function 'read' is inaccessible`. */
// EXPECT_EXIT: 0

struct Source
{
private:
  template<class T> static int read(T v) { return (int)v; }
  template<class T> friend int access(T);
};

template<class T> int access(T v) { return Source::read(v); }

int main()
{
  if (access(0) != 0) return 1;
  if (access(7) != 7) return 2;
  return 0;
}
