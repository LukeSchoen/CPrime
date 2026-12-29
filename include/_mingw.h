#ifndef __MINGW_H
#define __MINGW_H

// CL's clCPC headers include this compatibility header for the calling-
// convention and CRT spelling macros.  cprime already predefines the calling
// conventions, so this is the small macro surface those headers consume rather
// than the full TCC Windows SDK chain.

#include <stddef.h>
#include <stdarg.h>

#define __MSVCRT__ 1
#define __MINGW_EXTENSION
#define __MINGW_ATTRIB_NORETURN
#define __MINGW_ATTRIB_CONST
#define __MINGW_ATTRIB_DEPRECATED
#define __MINGW_ATTRIB_MALLOC
#define __MINGW_ATTRIB_PURE
#define __MINGW_ATTRIB_NONNULL(arg)
#define __MINGW_NOTHROW

#ifndef _CRTIMP
#define _CRTIMP extern
#endif
#ifndef __CRT_INLINE
#define __CRT_INLINE static __inline__
#endif

#define _CRT_ALIGN(x) __attribute__((aligned(x)))
#define DECLSPEC_ALIGN(x) __attribute__((aligned(x)))
#define _CRT_PACKING 8
#define __CRT_UNALIGNED
#define _CONST_RETURN

#ifndef _TRUNCATE
#define _TRUNCATE ((size_t)-1)
#endif

#define __CRT_STRINGIZE(_Value) #_Value
#define _CRT_STRINGIZE(_Value) __CRT_STRINGIZE(_Value)
#define __CRT_WIDE(_String) L ## _String
#define _CRT_WIDE(_String) __CRT_WIDE(_String)

#define _ANONYMOUS_UNION
#define _ANONYMOUS_STRUCT
#define _CONST_RETURN
#define __C89_NAMELESS
#define MINGW_HAS_SECURE_API

#endif // __MINGW_H
