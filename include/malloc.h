// cprime's shipped <malloc.h> - the aligned allocation the CRT publishes.
//
// `alloca`/`_alloca` is deliberately *not* here: it is a compiler intrinsic
// that adjusts the allocating frame's stack pointer, not a library entry point,
// and this compiler does not implement it yet.
// Declaring it would be a promise the link cannot keep.
#ifndef CPRIME_MALLOC_H
#define CPRIME_MALLOC_H

#include <cstddef>

#ifndef _CRT_ALLOCATION_DEFINED
#define _CRT_ALLOCATION_DEFINED
extern "C" void* malloc(std::size_t);
extern "C" void* calloc(std::size_t, std::size_t);
extern "C" void* realloc(void*, std::size_t);
extern "C" void  free(void*);
#endif

extern "C" void* _aligned_malloc(std::size_t, std::size_t);
extern "C" void  _aligned_free(void*);
extern "C" void* _aligned_realloc(void*, std::size_t, std::size_t);

#define _mm_malloc(size, alignment) _aligned_malloc((size), (alignment))
#define _mm_free(pointer) _aligned_free((pointer))

#ifndef _malloca
#define _malloca(size) __builtin_alloca(size)
#endif

#endif
