// CL's clUnused uses a variadic template that forwards the remaining pack back
// through the same overload set.  The empty and one-element tails must select
// the fixed overload without failing deduction.

static int calls;

template <class T>
inline void consume(const T&);

template <class T, class... Args>
inline void consume(const T first, Args... args);

template <class T>
inline void consume(const T&)
{
  ++calls;
}

template <class T, class... Args>
inline void consume(const T first, Args... args)
{
  (void)first;
  consume(args...);
}

int main()
{
  consume(1, 2, 3);
  return calls == 1 ? 0 : 1;
}
