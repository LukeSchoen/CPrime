// cprime - the diagnostic shape.
//
// Every rejection is one of these: a stable code, a source location, and a
// message.  The shape is fixed in Phase 0 even though nothing errors yet, so
// that no later phase is tempted to invent a second way to say no
// (architecture.md, section 7).

enum {
  PM_OK         = 0,
  PM_E_USAGE    = 1,   // the command line is wrong
  PM_E_PHASE    = 2,   // recognised, and not built yet
  PM_E_FILE     = 3,   // the input cannot be read
  PM_E_INTERNAL = 4,   // an invariant was broken
  PM_E_LEX      = 5    // the input is not lexable
};

struct PmDiag {
  cstr code;   // "PM0003"
  cstr file;   // "" when there is no file yet
  u32  line;
  u32  col;
  cstr msg;
};

static void pm_diag(handle h, cstr code, cstr file, u32 line, u32 col, cstr msg) {
  pm_ws(h, "cprime: error ");
  pm_ws(h, code);
  pm_ws(h, ": ");
  if (file && file[0]) {
    pm_ws(h, file);
    pm_ws(h, ":");
    pm_write_u64(h, line);
    pm_ws(h, ":");
    pm_write_u64(h, col);
    pm_ws(h, ": ");
  }
  pm_ws(h, msg);
  pm_ws(h, "\r\n");
}

static void pm_diag_out(const PmDiag* d) {
  pm_diag(GetStdHandle(PM_STD_ERR), d->code, d->file, d->line, d->col, d->msg);
}

// The one place the compiler says "not in this phase yet".  It is a normal
// coded, located diagnostic: a construct is accepted or it is rejected, never
// silently ignored (architecture.md, section 7).
static void pm_diag_phase(cstr file, cstr option, cstr phase) {
  handle e = GetStdHandle(PM_STD_ERR);
  pm_ws(e, "cprime: error PM0002: ");
  pm_ws(e, option);
  pm_ws(e, " is not built yet (phase ");
  pm_ws(e, phase);
  pm_ws(e, ")");
  if (file && file[0]) {
    pm_ws(e, " for ");
    pm_ws(e, file);
  }
  pm_ws(e, "\r\n");
}
