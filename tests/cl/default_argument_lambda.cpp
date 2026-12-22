// CL schedules a callable after `clOTTime() + 60`.  Deduction must complete
// before the trailing-return lambda becomes the next argument.

long clock_value(bool apply_rate = true)
{
  return apply_rate ? 1 : 2;
}

template <class Callable>
long schedule(long when, Callable const &)
{
  return when;
}

long connect()
{
  return schedule(clock_value() + 60, [=]() -> void {});
}

int main()
{
  return connect() == 61 ? 0 : 1;
}
