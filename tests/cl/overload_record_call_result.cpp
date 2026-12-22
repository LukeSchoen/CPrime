// An overloaded call whose chosen arm returns a record still carries that
// record type into member access on the temporary result.
namespace {

struct Result {
  int *item = nullptr;
};

void find(int *item, int &count)
{
  if (item) ++count;
}

Result find(int *item)
{
  Result result;
  result.item = item;
  return result;
}

}

int main()
{
  return !find(0).item ? 0 : 1;
}
