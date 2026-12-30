// cprime - the library translation unit.
//
// The same stage chunks the executable is built from, in the same order, with
// the *library* driver in place of the command-line one.  Nothing else differs:
// a library that compiled its own dialect would be a second compiler, and the
// point of this one is that it is the same compiler with a different last step.
//
// Built by cpc like the executable is (baseline/bootstrap.txt, `lib-command:`),
// and by the same rule: exactly one translation unit, nothing else compiled.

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
#include "cprime_pp.h"
#include "cprime_parse.h"
#include "cprime_stmt.h"
#include "cprime_pack.h"
#include "cprime_lib.h"
