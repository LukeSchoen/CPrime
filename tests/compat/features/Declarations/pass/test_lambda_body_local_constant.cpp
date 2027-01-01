/* A captureless lambda may read an enclosing constant expression by value:
   the deferred body reaches its value through the closure's class-lexical
   alias, exactly as a function-local class body does. */
int main()
{
  constexpr int K = 3;
  auto f = []() { return K; };
  return f() == 3 ? 0 : 1;
}
