// The shipped `<any>`: a type-erased holder that reports its dynamic type and
// rejects a cast to a type it does not hold.  The object lives on the heap and
// the `any` carries the function pointers that know its type, so `any_cast<T>`
// is a `type_info` comparison and a cast.
#include <any>
#include <string>
#include <cstdio>

int main() {
  std::any empty;
  std::printf("%d %d %d\n", (int)empty.has_value(),
              (int)(empty.type() == typeid(void)),
              (int)(std::any_cast<int>(&empty) == 0));

  std::any number = 5;
  std::printf("%d %d\n", (int)(number.type() == typeid(int)),
              std::any_cast<int>(number));
  // A cast to the wrong type answers null in the pointer form.
  std::printf("%d\n", (int)(std::any_cast<char>(&number) == 0));

  std::any copy = number;
  std::printf("%d\n", std::any_cast<int>(copy));

  std::any text = std::make_any<std::string>("hi");
  std::printf("%d\n", (int)(text.type() == typeid(std::string)));
  std::string* p = std::any_cast<std::string>(&text);
  if (!p) return 1;
  *p = "yo";
  const std::any* constant = &text;
  std::printf("%s\n", std::any_cast<std::string>(constant)->c_str());

  std::any other;
  other.swap(text);
  std::printf("%d %d\n", (int)text.has_value(), (int)other.has_value());
  int& slot = other.emplace<int>(42);
  std::printf("%d %d\n", slot, std::any_cast<int>(other));
  other = std::string("z");
  std::printf("%s\n", std::any_cast<std::string>(&other)->c_str());
  return 0;
}
