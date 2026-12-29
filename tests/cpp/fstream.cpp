#include <fstream>

int main() {
  const char* path = "cprime_fstream.tmp";
  {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out.is_open() || !out.good()) return 1;
    out.write("a\0b", 3);
    out.close();
  }
  {
    std::ofstream out(path, std::ios::app | std::ios::binary);
    out << "c";
  }
  {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (in.tellg() != 4) return 2;
    in.seekg(0);
    char data[5] = {};
    in.read(data, 5);
    if (in.gcount() != 4 || !in.eof()) return 3;
    if (data[0] != 'a' || data[1] != 0 || data[2] != 'b' || data[3] != 'c') return 4;
  }
  {
    std::ofstream closed;
    closed << 7;
    if (!closed.bad()) return 5;
  }
  remove(path);
  return 0;
}
