struct Value {};

class Owner {
 public:
  void Plain();
  void Owner::Qualified(const Value& value = Value());
};
