// The shipped <filesystem> fence: the two CPrime named filesystem rows over one
// fixed path.  The golden is recorded from CPrime.
#include <filesystem>
#include <cstdio>

int main() {
  std::filesystem::path file("dir/name.txt");
  printf("%d %d %d\n", (int)file.empty(), (int)!file.empty(),
         (int)(file.c_str()[0] == 'd'));
  printf("%s %s %s\n", file.extension().c_str(), file.filename().c_str(),
         file.parent_path().c_str());

  std::filesystem::path joined = std::filesystem::path("dir") / "name.txt";
  printf("joined %d\n", (int)(joined == file));
  printf("parent %d\n",
         (int)(file.parent_path() == std::filesystem::path("dir")));

  std::filesystem::path punctuation(".");
  std::filesystem::path parent("..");
  printf("special %d %d\n", (int)punctuation.extension().empty(),
         (int)parent.filename().extension().empty());

  if (file.extension() != ".txt") return 1;
  if (file.filename() != "name.txt") return 2;
  if (file.parent_path() != std::filesystem::path("dir")) return 3;
  if (!(joined == file)) return 4;

  std::filesystem::path here(".");
  if (here.empty()) return 5;
  if (!std::filesystem::exists(here)) return 6;
  return 0;
}
