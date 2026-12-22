#include <algorithm>
#include <map>

int main()
{
  std::map<int, int> values;
  values[1] = 2;
  return values[1] == 2 ? 0 : 1;
}
