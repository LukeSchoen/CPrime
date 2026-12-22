#include <chrono>

struct Editor
{
  long long elapsed();
};

long long Editor::elapsed()
{
  while (true)
  {
    if (true)
    {
      static auto start = std::chrono::system_clock::now();
      auto end = std::chrono::system_clock::now();
      auto diff = end - start;
      start = end;
      return std::chrono::duration_cast<std::chrono::milliseconds>(diff).count();
    }
  }
}

int main()
{
  Editor editor;
  return editor.elapsed() >= 0 ? 0 : 1;
}
