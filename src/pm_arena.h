// cprime - the arena.
//
// One bump allocator for the whole run; it never frees.  It is a chain of
// fixed-size chunks rather than one block so that it can grow without moving
// what it already handed out: every pointer and index the compiler keeps stays
// valid for the whole run (architecture.md, section 5).  Nothing on the hot
// path grows a container; growth happens in whole chunks on the cold path.
//
// Chunk size is fixed rather than sized from the input, because the input is no
// longer the only thing that allocates: macro expansion and template replay both
// allocate, and neither has a size that can be known before it runs.  A chunk is
// a single VirtualAlloc, so growth costs one syscall and never copies.

enum { PM_ARENA_CHUNK = 1 << 20 };   // 1 MiB per chunk

// One run's ceiling on compiler memory, in bytes.  Every chunk is a fresh
// VirtualAlloc and nothing here ever frees, so the only bound on a mechanism
// that allocates per token - a table that grows without bound, a scratch arena
// built per call - is the machine's commit limit.  An eight-gigabyte box has
// none of it left once a compile has taken it, and the processes that then fail
// are the ones that did not ask for anything: the shell that started the
// compile, and the agent behind it.  Refusing a chunk is a diagnostic the
// caller already turns into a non-zero exit (pm_alloc's contract); eating the
// machine is not.  Half a gigabyte is a large multiple of what this tree's own
// compile commits (G7.4 measures a 64 MB working-set ceiling for a corpus
// compile, and a self-host is of that order) and a fraction of the commit limit
// of the smallest machine it runs on.  Size has no ceiling in this tree - the
// language is never cut to keep a number small - so the arena's bound is a
// guard against a runaway allocation, not a budget.
enum { PM_ARENA_BUDGET = 512 * 1024 * 1024 };

// Bytes of chunk committed by this process, across every arena it ever made.
// The arena's own `total` cannot see a leak that builds a new arena each time,
// which is exactly the shape of the bug this catches.
static u64 pm_arena_live_bytes = 0;

struct PmArenaChunk {
  PmArenaChunk* next;
  u8*           base;
  u64           cap;
  u64           used;
  u64           bytes;
};

struct PmArena {
  PmArenaChunk* head;   // the newest chunk: the one that allocates
  u64           total;  // bytes handed out, the memory number the gates want
  u64           chunks;
  int           failed; // an allocation gave up; the caller diagnoses once
};

static PmArenaChunk* pm_arena_chunk_new_min(u64 bytes, u64 min) {
  if (bytes < min) bytes = min;
  // One mapping for the chunk header and its bytes, so the header costs no
  // second syscall and never leaks.
  u64 want = bytes + sizeof(PmArenaChunk) + 64;
  if (pm_arena_live_bytes + want > (u64)PM_ARENA_BUDGET) return 0;
  u8* mem = (u8*)VirtualAlloc(0, want, PM_MEM_COMMIT | PM_MEM_RESERVE,
                              PM_PAGE_READWRITE);
  if (!mem) return 0;
  pm_arena_live_bytes += want;
  PmArenaChunk* c = (PmArenaChunk*)mem;
  c->next = 0;
  u64 at = (u64)(mem + sizeof(PmArenaChunk));
  at = (at + 63) & ~(u64)63;          // align the payload to a cache line
  c->base = (u8*)at;
  c->cap = want - (u64)(c->base - mem);
  c->used = 0;
  c->bytes = want;
  return c;
}

static PmArenaChunk* pm_arena_chunk_new(u64 bytes) {
  return pm_arena_chunk_new_min(bytes, PM_ARENA_CHUNK);
}

static void pm_arena_free(PmArena* a) {
  if (!a) return;
  for (PmArenaChunk* c = a->head; c; ) {
    PmArenaChunk* next = c->next;
    u64 bytes = c->bytes;
    VirtualFree(c, 0, PM_MEM_RELEASE);
    pm_arena_live_bytes -= bytes;
    c = next;
  }
  a->head = 0;
  a->total = 0;
  a->chunks = 0;
  a->failed = 0;
}

static void pm_arena_init(PmArena* a, u64 bytes) {
  // The first chunk is the caller's size and is not raised to a whole
  // PM_ARENA_CHUNK: a small unit should not commit a megabyte before it has
  // read a byte, and the commit is one of the few costs a one-file compile pays
  // before it has any work to do.  Growth still takes whole PM_ARENA_CHUNK
  // chunks (pm_alloc), so a large unit's syscall count is unchanged.
  a->head = pm_arena_chunk_new_min(bytes, 64 * 1024);
  a->total = 0;
  a->chunks = a->head ? 1 : 0;
  a->failed = a->head ? 0 : 1;
}

// align must be a power of two.  Returns 0 when the operating system refuses a
// chunk, which the caller turns into a diagnostic rather than a crash.
static void* pm_alloc(PmArena* a, u64 bytes, u64 align) {
  PmArenaChunk* c = a->head;
  if (!c) { a->failed = 1; return 0; }
  u64 at = (c->used + (align - 1)) & ~(align - 1);
  if (at + bytes > c->cap) {
    // A small request always fits a fresh chunk; only a request larger than the
    // chunk size needs a chunk sized to it.
    PmArenaChunk* n = pm_arena_chunk_new(bytes);
    if (!n) { a->failed = 1; return 0; }
    n->next = c;
    a->head = n;
    a->chunks++;
    c = n;
    at = 0;
  }
  c->used = at + bytes;
  a->total += bytes;
  return c->base + at;
}

// A zeroed allocation.  The arena is a bump allocator over chunks that come
// straight from VirtualAlloc, `used` never moves backwards, and a chunk is never
// handed out twice, so every byte this returns is virgin memory - and Windows
// zero-fills committed pages.  The byte-at-a-time loop that used to be here was
// therefore doing nothing the allocator had not already done, at a cost: it
// touched every byte of every chunk, including the tail of a chunk the run never
// went on to use (G7.1: 86 per-mille of the corpus profile).
static void* pm_alloc0(PmArena* a, u64 bytes, u64 align) {
  return pm_alloc(a, bytes, align);
}

static int pm_arena_full(const PmArena* a) {
  return a->head == 0 || a->failed;
}

static int pm_arena_contains(const PmArena* a, const void* p) {
  if (!a || !p) return 0;
  u64 at = (u64)p;
  for (PmArenaChunk* c = a->head; c; c = c->next) {
    u64 base = (u64)c->base;
    if (at >= base && at < base + c->cap) return 1;
  }
  return 0;
}
