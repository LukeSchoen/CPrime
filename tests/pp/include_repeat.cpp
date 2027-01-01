// Repeated guarded, pragma-once, and empty includes, plus equal header names
// resolved from different parent directories.

#include "include_repeat/guarded.h"
#include "include_repeat/guarded.h"
#include "include_repeat/once.h"
#include "include_repeat/once.h"
#include "include_repeat/empty.h"
#include "include_repeat/empty.h"
#include "include_repeat/left/entry.h"
#include "include_repeat/right/entry.h"

int include_repeat_value =
    GUARD_VALUE + ONCE_VALUE + LEFT_VALUE + RIGHT_VALUE;
