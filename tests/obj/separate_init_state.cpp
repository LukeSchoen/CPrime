// A static object and a non-trivial constructor compiled into its own COFF
// object and archive.  The linker must retain the object's initializer and run
// it before main, including when the member was extracted from an archive.
struct Carrier
{
  long long first;
  int value;
  Carrier() : first(0), value(41) {}
};

static int s_prefix[32];
static Carrier s_carrier;
static int s_suffix;

extern "C" int separate_state_value()
{
  if (((unsigned long long)&s_carrier & 7ULL) != 0) return -1;
  s_prefix[31] = 1;
  s_suffix = 0;
  return s_carrier.value + s_prefix[31];
}
