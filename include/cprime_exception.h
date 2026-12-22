// Compatibility bridge for CPrime's exception runtime header.  The pmini
// runtime keeps the same observable handles; these inline names let source
// written against CPrime's __cpc_eh_* API use pmini's <exception> state.
#ifndef PMINI_CPRIME_EXCEPTION_H
#define PMINI_CPRIME_EXCEPTION_H

#include <exception>

extern "C" {

static inline int __cpc_eh_uncaught_exceptions() {
  return std::uncaught_exceptions();
}

static inline void* __cpc_eh_current_exception() {
  std::exception_ptr value = std::current_exception();
  return value.raw_;
}

void _pm_eh_retain_exception(void*);
void _pm_eh_release_exception(void*);
static inline void __cpc_eh_retain_exception(void* handle) {
  _pm_eh_retain_exception(handle);
}
static inline void __cpc_eh_release_exception(void* handle) {
  _pm_eh_release_exception(handle);
}

static inline void __cpc_eh_rethrow_exception(void* handle) {
  std::exception_ptr value;
  value.raw_ = handle;
  std::rethrow_exception(value);
}

}

#endif
