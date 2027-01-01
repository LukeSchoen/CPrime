#include <map>
#include <string>

int main() {
  std::map<int, std::string> source;
  source.try_emplace(1, "one");
  source.insert_or_assign(1, "uno");
  auto handle = source.extract(1);
  std::map<int, std::string> target;
  target.insert(std::move(handle));
  return target.at(1) == "uno" && source.empty() ? 0 : 1;
}
