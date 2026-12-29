// cprime's <stdarg.h> - a va_list is the byte cursor into the Microsoft x64
// eight-byte argument slots; the compiler builtins spill and advance it.
#ifndef CPRIME_STDARG_H
#define CPRIME_STDARG_H

typedef char* __builtin_va_list;
typedef char* va_list;

#define va_start(ap, last) __builtin_va_start(ap, last)
#define va_arg(ap, type)   __builtin_va_arg(ap, type)
#define va_copy(dst, src)  __builtin_va_copy(dst, src)
#define va_end(ap)         __builtin_va_end(ap)

#endif
