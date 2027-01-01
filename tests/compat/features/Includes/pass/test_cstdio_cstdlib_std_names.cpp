// EXPECT_EXIT: 0
// The [cstdio.syn] and [cstdlib.syn] surfaces put their names in namespace std
// as well as in the global namespace, and real code relies on it:
// nlohmann/json.hpp calls std::snprintf, std::fgetc, std::strtof, std::strtod,
// std::strtold, std::strtoll and std::strtoull, CL's clFolder.cpp calls
// std::qsort, CL's glm random.inl calls std::rand, CL's clFile.cpp calls
// std::tmpfile, and Assimp's scene.h calls std::atoi.
#include <cstdio>
#include <cstdlib>

static int compare_ints(const void* left, const void* right)
{
  int a = *(const int*)left;
  int b = *(const int*)right;
  return (a > b) - (a < b);
}

int main()
{
  // <cstdio>
  std::FILE* file = std::tmpfile();
  if (!file) return 1;
  char buffer[32];
  int written = std::snprintf(buffer, sizeof buffer, "%.4X", 12u);
  if (written != 4 || buffer[0] != '0' || buffer[3] != 'C') return 2;
  if (std::fputs(buffer, file) < 0) return 3;
  std::rewind(file);
  if (std::fgetc(file) != '0') return 4;
  std::fpos_t position;
  if (std::fgetpos(file, &position) != 0) return 5;
  if (std::fclose(file) != 0) return 6;
  if (std::remove("cpc-no-such-file-for-std-names.txt") == 0) return 7;
  int (*standard_close)(std::FILE*) = std::fclose;
  int (*global_close)(FILE*) = ::fclose;
  if (standard_close != global_close) return 8;

  // <cstdlib>
  char* end = 0;
  if (std::atoi("12") != 12) return 9;
  if (std::strtol("34", &end, 10) != 34 || *end != 0) return 10;
  if (std::strtod("1.5", &end) != 1.5) return 11;
  if (std::strtof("2.5", &end) != 2.5f) return 12;
  if (std::strtold("3.5", &end) != 3.5L) return 13;
  if (std::strtoull("42", &end, 10) != 42ull) return 14;
  if (std::strtoll("-42", &end, 10) != -42ll) return 15;
  if (std::atoll("-7") != -7ll) return 16;
  int values[3] = {3, 1, 2};
  std::qsort(values, 3, sizeof(int), compare_ints);
  if (values[0] != 1 || values[1] != 2 || values[2] != 3) return 17;
  std::srand(1);
  if (std::rand() < 0) return 18;
  void (*standard_qsort)(void*, size_t, size_t,
                         int (*)(const void*, const void*)) = std::qsort;
  void (*global_qsort)(void*, size_t, size_t,
                       int (*)(const void*, const void*)) = ::qsort;
  if (standard_qsort != global_qsort) return 19;
  div_t parts = std::div(7, 2);
  ldiv_t long_parts = std::ldiv(7L, 2L);
  lldiv_t wide_parts = std::lldiv(7ll, 2ll);
  if (parts.quot != 3 || parts.rem != 1) return 20;
  if (long_parts.quot != 3 || long_parts.rem != 1) return 21;
  if (wide_parts.quot != 3 || wide_parts.rem != 1) return 22;
  return 0;
}
