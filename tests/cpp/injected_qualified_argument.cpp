// Inside a class body, a qualified reference to one of its own member types is
// still a type argument: `List<Owner::Atom>`.
template <class T>
class List {
public:
  List() : value(0) {}
  T value;
};

struct Owner {
  typedef int Atom;
  List<Owner::Atom> Values();
};

List<Owner::Atom> Owner::Values() {
  return List<Owner::Atom>();
}

int main() {
  Owner owner;
  return owner.Values().value;
}
