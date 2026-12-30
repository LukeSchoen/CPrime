// cprime - freestanding support for compiler hosts that lower common loops.
//
// cprime has no C/C++ runtime underneath it.  CPrime leaves the small compiler
// idioms in cprime's source as loops, but LLVM may lower those idioms to the
// conventional support symbols.  This file supplies only that tiny surface so
// a Clang-built cprime still links against kernel32 alone.

#ifndef CPRIME_CLANG_RT_H
#define CPRIME_CLANG_RT_H

// Clang and CPrime's TCC-compatible front end both lower some loop-shaped
// operations to these names.  Supplying them in the single translation unit
// keeps self-hosted and Clang host builds on the same link contract.
#if defined(__clang__) || defined(__TINYC__)

#if defined(__has_attribute)
#if __has_attribute(optnone)
#define CPRIME_CLANG_RT_NO_OPT __attribute__((optnone))
#else
#define CPRIME_CLANG_RT_NO_OPT
#endif
#else
#define CPRIME_CLANG_RT_NO_OPT
#endif

CPRIME_EXTERN_C_BEGIN

// MSVC-target Clang references `_fltused` when a translation unit uses
// floating-point operations, even when no CRT startup exists to define it.
int _fltused = 1;

CPRIME_CLANG_RT_NO_OPT void* memcpy(void* dst, const void* src, u64 n) {
  u8* d = (u8*)dst;
  const u8* s = (const u8*)src;
  while (n) {
    *d++ = *s++;
    n--;
  }
  return dst;
}

CPRIME_CLANG_RT_NO_OPT void* memmove(void* dst, const void* src, u64 n) {
  u8* d = (u8*)dst;
  const u8* s = (const u8*)src;
  if (d < s) {
    while (n) {
      *d++ = *s++;
      n--;
    }
  } else if (d > s) {
    d += n;
    s += n;
    while (n) {
      *--d = *--s;
      n--;
    }
  }
  return dst;
}

CPRIME_CLANG_RT_NO_OPT void* memset(void* dst, int value, u64 n) {
  u8* d = (u8*)dst;
  while (n) {
    *d++ = (u8)value;
    n--;
  }
  return dst;
}

CPRIME_CLANG_RT_NO_OPT int memcmp(const void* lhs, const void* rhs, u64 n) {
  const u8* a = (const u8*)lhs;
  const u8* b = (const u8*)rhs;
  while (n) {
    if (*a != *b) return *a < *b ? -1 : 1;
    a++;
    b++;
    n--;
  }
  return 0;
}

CPRIME_CLANG_RT_NO_OPT u64 strlen(const char* s) {
  const char* p = s;
  while (*p) p++;
  return (u64)(p - s);
}

CPRIME_EXTERN_C_END

#endif

#endif
