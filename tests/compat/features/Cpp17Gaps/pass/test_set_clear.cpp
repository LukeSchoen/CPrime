#include <set>
#include <string>

int main()
{
  std::set<std::string> values;
  values.insert("value");
  values.clear();
  return values.empty() ? 0 : 1;
}
