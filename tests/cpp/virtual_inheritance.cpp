// A virtual base is one shared subobject.  Pointer conversions and exception
// pointer handlers must use that subobject, keep null null, and reject an
// ambiguous base.
struct Base { int value; };
struct Hidden : private virtual Base {};
struct Public : virtual Base {};
struct Other : virtual Base {};
struct Object : Hidden, Public, private Other {};

int check(Object* object) {
  Base* expected = static_cast<Base*>(object);
  try {
    throw object;
  } catch (Base* base) {
    if (base != expected) return 1;
  } catch (...) {
    return 2;
  }
  try {
    throw object;
  } catch (Other*) {
    return 3;
  } catch (...) {
  }
  return 0;
}

struct Left : Base {};
struct Right : Base {};
struct Ambiguous : Left, Right {};

// A constructing virtual base is shared and controlled by the most-derived
// constructor.  Intermediate initializers are ignored and the subobject is
// constructed exactly once.
int constructed;
int constructed_value;

struct Measure {
  int value;
  Measure(int v) : value(v) { ++constructed; constructed_value = v; }
};

struct VirtualLeft : virtual Measure {
  int left;
  VirtualLeft() : Measure(2) { left = 3; }
};

struct VirtualRight : virtual Measure {
  int right;
  VirtualRight() : Measure(4) { right = 5; }
};

struct Complete : VirtualLeft, VirtualRight {
  int complete;
  Complete() : Measure(7) { complete = 9; }
};

// Virtual bases are destroyed after the non-virtual hierarchy, once each, in
// reverse construction order.
int destroyed;
int destroy_order[4];
struct Part {
  int value;
  Part(int v) : value(v) {}
  ~Part() { destroy_order[destroyed++] = value; }
};
struct PartLeft : Part { PartLeft(int v) : Part(v) {} };
struct PartRight : Part { PartRight(int v) : Part(v) {} };
struct PartVirtualLeft : Part { PartVirtualLeft(int v) : Part(v) {} };
struct PartVirtualRight : Part { PartVirtualRight(int v) : Part(v) {} };
struct PartComplete : PartLeft, PartRight, virtual PartVirtualLeft,
                      virtual PartVirtualRight {
  PartComplete()
      : PartVirtualLeft(0), PartVirtualRight(1), PartLeft(2), PartRight(3) {}
};

// A virtual base's polymorphic table is still the complete object's table.
struct Root { int value; virtual ~Root() {} };
struct RootLeft : virtual Root {};
struct RootRight : virtual Root {};
struct RootObject : RootLeft, RootRight {};

int qualified_calls;
struct MethodBase { virtual void method(int n) { qualified_calls += n; } };
struct MethodPath : virtual MethodBase {};
struct MethodLeaf : MethodPath {
  virtual void method(int n) { MethodBase::method(n); MethodPath::MethodBase::method(n); }
};

int main() {
  Object object;
  if (check(&object) || check(0)) return 1;
  Ambiguous ambiguous;
  try {
    throw &ambiguous;
  } catch (Base*) {
    return 2;
  } catch (...) {
  }
  constructed = 0;
  {
    Complete complete;
    if (complete.value != 7 || complete.left != 3 || complete.right != 5
        || complete.complete != 9) return 4;
    if (constructed != 1 || constructed_value != 7) return 5;
  }
  destroyed = 0;
  {
    PartComplete part;
  }
  if (destroyed != 4 || destroy_order[0] != 3 || destroy_order[1] != 2
      || destroy_order[2] != 1 || destroy_order[3] != 0) return 6;
  RootObject root_object;
  RootLeft* root_left = &root_object;
  RootRight* root_right = &root_object;
  Root* root_a = root_left;
  Root* root_b = root_right;
  if (root_a != root_b || dynamic_cast<RootObject*>(root_b) != &root_object)
    return 7;
  MethodLeaf leaf;
  leaf.method(2);
  if (qualified_calls != 4) return 8;
  return 0;
}
