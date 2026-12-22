// Special members may be declared in the class and defaulted at the
// out-of-line definition.  Constructors/destructors still need synthesized
// bodies, while assignment uses the memberwise path.
struct Value {
  int number;
  Value() : number(7) {}
};

struct Owner {
  Value value;
  Owner();
  Owner(const Owner &other);
  Owner(Owner &&other);
  ~Owner();
  Owner &operator=(const Owner &other);
  Owner &operator=(Owner &&other);
};

Owner::Owner() = default;
Owner::Owner(const Owner &other) = default;
Owner::Owner(Owner &&other) = default;
Owner::~Owner() = default;
Owner &Owner::operator=(const Owner &other) = default;
Owner &Owner::operator=(Owner &&other) = default;

int main()
{
  Owner first;
  Owner second(first);
  second = first;
  Owner third(static_cast<Owner &&>(second));
  return third.value.number == 7 ? 0 : 1;
}
