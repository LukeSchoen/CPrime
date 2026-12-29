// cprime - one translation unit.
//
// Every file under src/ is #included here, in dependency order, and nothing else
// is compiled (gates.md, G0.3): one translation unit means the hot loop can be
// inlined across every stage boundary and there is no link-time guesswork about
// what is hot.

#include "pm_types.h"
#include "pm_os.h"
#include "pm_arena.h"
#include "pm_diag.h"
#include "pm_token.h"
#include "pm_lex.h"
#include "pm_emit.h"
#include "pm_rec.h"
#include "pm_type.h"
#include "pm_gas.h"
#include "pm_x64.h"
#include "pm_obj.h"
#include "pm_opt.h"
#include "pm_coff.h"
#include "pm_pp.h"
#include "pm_parse.h"
#include "pm_stmt.h"
#include "pm_pack.h"
#include "pm_asm.h"
#include "pm_main.h"
#include "pm_clang_rt.h"
