#include <cstring>

int main() {
  if (_stricmp("Prime", "PRIME") != 0) return 1;
  if (_strnicmp("PrimeTask", "primetool", 5) != 0) return 2;
  return 0;
}
