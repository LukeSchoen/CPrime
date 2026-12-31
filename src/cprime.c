// cprime - one translation unit.
//
// Every file under src/ is #included here, in dependency order, and nothing else
// is compiled (gates.md, G0.3): one translation unit means the hot loop can be
// inlined across every stage boundary and there is no link-time guesswork about
// what is hot.

#ifdef CPRIME_LINUX_HOST
#define _start cprime_linux_cprime_entry
#endif

#include "cprime_types.h"
#include "cprime_os.h"
#include "cprime_arena.h"
#include "cprime_diag.h"
#include "cprime_token.h"
#include "cprime_lex.h"
#include "cprime_emit.h"
#include "cprime_rec.h"
#include "cprime_type.h"
#include "cprime_gas.h"
#include "cprime_x64.h"
#include "cprime_obj.h"
#include "cprime_opt.h"
#include "cprime_coff.h"
#include "cprime_pp.h"
#include "cprime_parse.h"
#include "cprime_stmt.h"
#include "cprime_pack.h"
#include "cprime_asm.h"
#include "cprime_main.h"
#include "cprime_clang_rt.h"

#ifdef CPRIME_LINUX_HOST
#include "cprime_os_linux.h"
#endif
