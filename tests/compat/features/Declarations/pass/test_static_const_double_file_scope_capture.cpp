// A file-scope `static const double` with a constant initializer is emitted
// as static data and its value captured into the symbol's cold side.  The
// capture must first-touch the symbol's own cold storage (sym_reserve);
// writing through the shared all-default cold singleton (sym_cold of a fresh
// symbol) faults writing ST_DATA const bytes.  Both symbols stay unreferenced
// by main: the crash reproduced on the emission alone.
static const double ratio = 0.25;
static const double limit = 4.0;
int main() { return (int)(ratio * limit) != 1; }
