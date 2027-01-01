/* `new` cannot be a declarator-id, so a parenthesized list that reaches it
   where a parameter's name belongs cannot be a parameter declaration:
   `W w(W(new int()));` defines an object and initializes it with a functional
   cast over the new-expression.  The declaration probe only recognized an
   initializer operand from a value token or an operator, so the empty
   new-initializer (`new int()`, where `new int(3)` was already accepted) fell
   through to the parameter-list parse and reported `')' expected (got 'int')`.
   The local object definition and the file-scope one are the two caller sites
   of that probe.  boost's scoped-auto_ptr construction
   (`scoped<T> holder(std::auto_ptr<T>(new T()));`) is the real-world shape. */
// EXPECT_EXIT: 0

struct W
{
  explicit W(int *p) : m(p) {}
  int *m;
};

W file_scope(W(new int()));

int main()
{
  W local(W(new int()));
  return local.m != 0 && file_scope.m != 0 ? 0 : 1;
}
