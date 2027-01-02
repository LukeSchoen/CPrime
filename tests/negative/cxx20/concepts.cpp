// Constraints are evaluated when a template is instantiated.  A violated
// constraint remains a located rejection (G3.3), not a parse-and-ignore.
template <class T>
concept Small = sizeof(T) <= 4;

template <Small T>
struct Holder {};

Holder<double> value;

int main() { return 0; }
