#include "pragma_once_before.h"
#include "pragma_once_after.h"
#include "pragma_once_before.h"

int main() {
  OnceBefore before = {20};
  OnceAfter after = {22};
  return before.value + after.value == 42 ? 0 : 1;
}
