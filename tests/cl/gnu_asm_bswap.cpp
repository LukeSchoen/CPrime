// SDL_endian.h reaches these GNU extended-asm swap forms under the TCC-family
// target identity.  Each form is a register-only byte reversal whose result is
// written through the output operand; the declared widths must stay distinct.
typedef unsigned short Uint16;
typedef unsigned int Uint32;
typedef unsigned long long Uint64;

static inline Uint16 SDL_Swap16(Uint16 x)
{
  __asm__("xchgb %b0,%h0": "=Q"(x):"0"(x));
  return x;
}

static inline Uint32 SDL_Swap32(Uint32 x)
{
  __asm__("bswapl %0": "=r"(x):"0"(x));
  return x;
}

static inline Uint64 SDL_Swap64(Uint64 x)
{
  __asm__("bswapq %0": "=r"(x):"0"(x));
  return x;
}

int main()
{
  if (SDL_Swap16(0x1234u) != 0x3412u) return 1;
  if (SDL_Swap32(0x12345678u) != 0x78563412u) return 2;
  if (SDL_Swap64(0x0123456789abcdefULL) != 0xefcdab8967452301ULL) return 3;

  Uint32 values[2] = { 0, 0x89abcdefu };
  __asm__("bswapl %0": "=r"(values[1]):"0"(values[1]));
  if (values[1] != 0xefcdab89u) return 4;
  return 0;
}
