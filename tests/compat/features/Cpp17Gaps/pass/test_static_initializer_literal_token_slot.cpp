// EXPECT_COMPILE_ARGS: -std=c++17
// The constant-fold replay stepped the initializer token string one int at a
// time, so a literal whose encoded slot is >= TOK_IDENT was read as an
// identifier: `static ui32 s1 = 111111;` indexed the identifier table past
// its end and faulted (or silently rejected the fold).  Value-carrying
// records and the identifier index must both be bounds-checked.

typedef unsigned int ui32;

static ui32 small_fold = 7;
static ui32 slot_landing = 111111;
static ui32 always_landing = 16777216;

ui32 read_small() { return small_fold; }
ui32 read_slot() { return slot_landing; }
ui32 read_always() { return always_landing; }

int main()
{
  return read_small() == 7 && read_slot() == 111111
         && read_always() == 16777216 ? 0 : 1;
}
