// cprime - the diagnostic shape.
//
// Every rejection is one of these: a stable code, a source location, and a
// message.  The shape is fixed in Phase 0 even though nothing errors yet, so
// that no later phase is tempted to invent a second way to say no
// (architecture.md, section 7).

enum {
  CPRIME_OK         = 0,
  CPRIME_E_USAGE    = 1,   // the command line is wrong
  CPRIME_E_PHASE    = 2,   // recognised, and not built yet
  CPRIME_E_FILE     = 3,   // the input cannot be read
  CPRIME_E_INTERNAL = 4,   // an invariant was broken
  CPRIME_E_LEX      = 5    // the input is not lexable
};

struct CprimeDiag {
  cstr code;   // "CPRIME0003"
  cstr file;   // "" when there is no file yet
  u32  line;
  u32  col;
  cstr msg;
};

static void cprime_diag(handle h, cstr code, cstr file, u32 line, u32 col, cstr msg) {
  cprime_ws(h, "cprime: error ");
  cprime_ws(h, code);
  cprime_ws(h, ": ");
  if (file && file[0]) {
    cprime_ws(h, file);
    cprime_ws(h, ":");
    cprime_write_u64(h, line);
    cprime_ws(h, ":");
    cprime_write_u64(h, col);
    cprime_ws(h, ": ");
  }
  cprime_ws(h, msg);
  cprime_ws(h, "\r\n");
}

static void cprime_diag_out(const CprimeDiag* d) {
  cprime_diag(GetStdHandle(CPRIME_STD_ERR), d->code, d->file, d->line, d->col, d->msg);
}

// The one place the compiler says "not in this phase yet".  It is a normal
// coded, located diagnostic: a construct is accepted or it is rejected, never
// silently ignored (architecture.md, section 7).
static void cprime_diag_phase(cstr file, cstr option, cstr phase) {
  handle e = GetStdHandle(CPRIME_STD_ERR);
  cprime_ws(e, "cprime: error CPRIME0002: ");
  cprime_ws(e, option);
  cprime_ws(e, " is not built yet (phase ");
  cprime_ws(e, phase);
  cprime_ws(e, ")");
  if (file && file[0]) {
    cprime_ws(e, " for ");
    cprime_ws(e, file);
  }
  cprime_ws(e, "\r\n");
}
