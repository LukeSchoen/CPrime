// cprime's shipped <cxxabi.h> - the Itanium C++ ABI's type-descriptor names.
//
// The header is declared, not implemented: the descriptors below carry the
// masks and the spellings code names without claiming the compiler's own
// `type_info` objects have this layout.  The Itanium descriptors derive from
// `std::type_info`; here they deliberately do not, so a `static_cast` from a
// `typeid` result to one of them is *refused* rather than reading a layout this
// target does not use.  The demangler entry point is declared for the same
// reason - naming it must compile - and it is not defined: this ABI mangles
// with the Microsoft scheme, so nothing it is handed ever demangles.
#ifndef CPRIME_CXXABI_H
#define CPRIME_CXXABI_H

#include <cstddef>

namespace __cxxabiv1 {

class __class_type_info {
 public:
  const char* __name;
};

class __pbase_type_info : public __class_type_info {
 public:
  enum {
    __const_mask = 0x1,
    __volatile_mask = 0x2,
    __restrict_mask = 0x4,
    __incomplete_class_mask = 0x10,
    __transaction_safe_mask = 0x20
  };
  unsigned int __flags;
};

class __pointer_type_info : public __pbase_type_info {
 public:
  const void* __pointee;
};

class __vmi_class_type_info : public __class_type_info {
 public:
  unsigned int __flags;
};

class __si_class_type_info : public __class_type_info {
 public:
  const __class_type_info* __base_type;
};

// The demangler entry point.  C linkage, declared inside the ABI namespace so
// `abi::__cxa_demangle` names the same symbol a C declaration would.
extern "C" char* __cxa_demangle(const char*, char*, std::size_t*, int*);

}  // namespace __cxxabiv1

namespace abi = __cxxabiv1;

#endif
