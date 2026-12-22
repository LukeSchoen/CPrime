#ifndef _CPRIME_INTRIN_H
#define _CPRIME_INTRIN_H

#include <stddef.h>

static inline void __movsb(unsigned char *destination,
                            const unsigned char *source, size_t count)
{
  for (size_t i = 0; i < count; ++i) destination[i] = source[i];
}

static inline void __stosb(unsigned char *destination,
                            unsigned char value, size_t count)
{
  for (size_t i = 0; i < count; ++i) destination[i] = value;
}

static inline unsigned short _byteswap_ushort(unsigned short x)
{
  return (unsigned short)((x << 8) | (x >> 8));
}

static inline unsigned long _byteswap_ulong(unsigned long x)
{
  return ((x & 0x000000ffUL) << 24) |
         ((x & 0x0000ff00UL) << 8) |
         ((x & 0x00ff0000UL) >> 8) |
         ((x & 0xff000000UL) >> 24);
}

static inline unsigned long long _byteswap_uint64(unsigned long long x)
{
  return ((x & 0x00000000000000ffULL) << 56) |
         ((x & 0x000000000000ff00ULL) << 40) |
         ((x & 0x0000000000ff0000ULL) << 24) |
         ((x & 0x00000000ff000000ULL) << 8) |
         ((x & 0x000000ff00000000ULL) >> 8) |
         ((x & 0x0000ff0000000000ULL) >> 24) |
         ((x & 0x00ff000000000000ULL) >> 40) |
         ((x & 0xff00000000000000ULL) >> 56);
}

static inline unsigned char _BitScanReverse(unsigned long *index, unsigned long mask)
{
  if (!mask)
    return 0;
  unsigned long bit = 31;
  while (bit && !(mask & ((unsigned long)1 << bit))) --bit;
  *index = bit;
  return 1;
}

static inline unsigned char _BitScanForward(unsigned long *index, unsigned long mask)
{
  if (!mask)
    return 0;
  unsigned long bit = 0;
  while (bit < 32 && !(mask & ((unsigned long)1 << bit))) ++bit;
  *index = bit;
  return 1;
}

static inline unsigned char _BitScanReverse64(unsigned long *index, unsigned long long mask)
{
  if (!mask)
    return 0;
  unsigned long bit = 63;
  while (bit && !(mask & ((unsigned long long)1 << bit))) --bit;
  *index = bit;
  return 1;
}

static inline unsigned char _BitScanForward64(unsigned long *index, unsigned long long mask)
{
  if (!mask)
    return 0;
  unsigned long bit = 0;
  while (bit < 64 && !(mask & ((unsigned long long)1 << bit))) ++bit;
  *index = bit;
  return 1;
}

static inline void __cpuid(int cpuInfo[4], int infoType)
{
  (void)infoType;
  cpuInfo[0] = cpuInfo[1] = cpuInfo[2] = cpuInfo[3] = 0;
}

static inline void __cpuidex(int cpuInfo[4], int infoType, int subleaf)
{
  (void)infoType;
  (void)subleaf;
  cpuInfo[0] = cpuInfo[1] = cpuInfo[2] = cpuInfo[3] = 0;
}

static inline void _mm_pause(void)
{
}

#endif
