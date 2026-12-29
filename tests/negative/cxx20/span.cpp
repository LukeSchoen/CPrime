// `std::span` is explicitly out of set (compatibility.md).  cprime does not ship
// the header, so this must be a located diagnostic and not a silent success.
#include <span>

int main() { return 0; }
