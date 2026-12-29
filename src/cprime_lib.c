// cprime - the library translation unit.
//
// The same stage chunks the executable is built from, in the same order, with
// the *library* driver in place of the command-line one.  Nothing else differs:
// a library that compiled its own dialect would be a second compiler, and the
// point of this one is that it is the same compiler with a different last step.
//
// Built by cpc like the executable is (baseline/bootstrap.txt, `lib-command:`),
// and by the same rule: exactly one translation unit, nothing else compiled.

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
#include "pm_pp.h"
#include "pm_parse.h"
#include "pm_stmt.h"
#include "pm_pack.h"
#include "pm_lib.h"
