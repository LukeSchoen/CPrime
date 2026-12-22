#include <clocale>

int main() {
  const std::lconv* locale = std::localeconv();
  if (!locale || !locale->decimal_point) return 1;
  if (!std::setlocale(LC_ALL, "C")) return 2;
  return std::localeconv != ::localeconv || std::setlocale != ::setlocale;
}
