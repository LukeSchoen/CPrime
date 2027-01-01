// EXPECT_COMPILE_ARGS: -std=c++17
// An out-of-line conversion-function definition has no decl-specifier-seq, so
// it opens with the class name and used to trip the "unknown type name"
// diagnostic with the class as the offending token.  The same class's
// out-of-line constructor and ordinary member definitions in the reopened
// namespace block already compiled.

namespace pugi
{

class xml_attribute
{
public:
  typedef void (xml_attribute::*unspecified_bool_type)() const;
  void present() const {}

  operator bool() const;
  operator unspecified_bool_type() const;
};

}

namespace pugi
{

inline xml_attribute::operator bool() const
{
  return true;
}

xml_attribute::operator xml_attribute::unspecified_bool_type() const
{
  return &xml_attribute::present;
}

}

int main()
{
  pugi::xml_attribute attribute;
  bool truthy = attribute;
  pugi::xml_attribute::unspecified_bool_type member = attribute;
  return truthy && member == &pugi::xml_attribute::present ? 0 : 1;
}
