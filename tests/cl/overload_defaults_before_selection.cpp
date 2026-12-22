// Default arguments belong to the overload selected from the written
// arguments.  The mutable overload's trailing defaults must not make the exact
// const-pointer overload look like a four-argument mismatch.
struct List
{
  int selected;

  char *Insert(long index, char *values, long count = 1, bool moveValues = false)
  {
    selected = 1;
    return 0;
  }

  int Insert(long index, const char *values, long count)
  {
    selected = 2;
    return selected;
  }

  int Run(const char *values)
  {
    int chosen = Insert(0, values, 1);
    return chosen == 2 && selected == 2 ? 0 : 1;
  }
};

int main()
{
  char value = 0;
  List list = {};
  return list.Run(&value);
}
