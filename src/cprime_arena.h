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

enum { CPRIME_ARENA_CHUNK = 1 << 20 };   // 1 MiB per chunk
enum { CPRIME_ARENA_RECENT = 4 };

// One run's ceiling on compiler memory, in bytes.  Every chunk is a fresh
// VirtualAlloc and nothing here ever frees, so the only bound on a mechanism
// that allocates per token - a table that grows without bound, a scratch arena
// built per call - is the machine's commit limit.  An eight-gigabyte box has
// none of it left once a compile has taken it, and the processes that then fail
// are the ones that did not ask for anything: the shell that started the
// compile, and the agent behind it.  Refusing a chunk is a diagnostic the
// caller already turns into a non-zero exit (cprime_alloc's contract); eating the
// machine is not.  Half a gigabyte is a large multiple of what this tree's own
// compile commits (G7.4 measures a 64 MB working-set ceiling for a corpus
// compile, and a self-host is of that order) and a fraction of the commit limit
// of the smallest machine it runs on.  Size has no ceiling in this tree - the
// language is never cut to keep a number small - so the arena's bound is a
// guard against a runaway allocation, not a budget.
enum { CPRIME_ARENA_BUDGET = 512 * 1024 * 1024 };

// Bytes of chunk committed by this process, across every arena it ever made.
// The arena's own `total` cannot see a leak that builds a new arena each time,
// which is exactly the shape of the bug this catches.
static u64 cprime_arena_live_bytes = 0;

struct CprimeArenaChunk {
  CprimeArenaChunk* next;
  u8*           base;
  u64           cap;
  u64           used;
  u64           bytes;
};

struct CprimeArena {
  CprimeArenaChunk* head;   // the newest chunk: the one that allocates
  u64           total;  // bytes handed out, the memory number the gates want
  u64           chunks;
  int           failed; // an allocation gave up; the caller diagnoses once
  // Recent membership hits.  Name lookup asks about the same small set of
  // template-parameter spellings repeatedly, so this turns the common answer
  // into a few range checks instead of walking every arena chunk.
  const u8*     recent_base[CPRIME_ARENA_RECENT];
  u64           recent_cap[CPRIME_ARENA_RECENT];
  u32           recent_next;
};

static CprimeArenaChunk* cprime_arena_chunk_new_min(u64 bytes, u64 min) {
  if (bytes < min) bytes = min;
  // One mapping for the chunk header and its bytes, so the header costs no
  // second syscall and never leaks.
  u64 want = bytes + sizeof(CprimeArenaChunk) + 64;
  if (cprime_arena_live_bytes + want > (u64)CPRIME_ARENA_BUDGET) return 0;
  u8* mem = (u8*)VirtualAlloc(0, want, CPRIME_MEM_COMMIT | CPRIME_MEM_RESERVE,
                              CPRIME_PAGE_READWRITE);
  if (!mem) return 0;
  cprime_arena_live_bytes += want;
  CprimeArenaChunk* c = (CprimeArenaChunk*)mem;
  c->next = 0;
  u64 at = (u64)(mem + sizeof(CprimeArenaChunk));
  at = (at + 63) & ~(u64)63;          // align the payload to a cache line
  c->base = (u8*)at;
  c->cap = want - (u64)(c->base - mem);
  c->used = 0;
  c->bytes = want;
  return c;
}

static CprimeArenaChunk* cprime_arena_chunk_new(u64 bytes) {
  return cprime_arena_chunk_new_min(bytes, CPRIME_ARENA_CHUNK);
}

static void cprime_arena_free(CprimeArena* a) {
  if (!a) return;
  for (CprimeArenaChunk* c = a->head; c; ) {
    CprimeArenaChunk* next = c->next;
    u64 bytes = c->bytes;
    VirtualFree(c, 0, CPRIME_MEM_RELEASE);
    cprime_arena_live_bytes -= bytes;
    c = next;
  }
  a->head = 0;
  a->total = 0;
  a->chunks = 0;
  a->failed = 0;
  for (u32 i = 0; i < CPRIME_ARENA_RECENT; i++) {
    a->recent_base[i] = 0;
    a->recent_cap[i] = 0;
  }
  a->recent_next = 0;
}

static void cprime_arena_init(CprimeArena* a, u64 bytes) {
  // The first chunk is the caller's size and is not raised to a whole
  // CPRIME_ARENA_CHUNK: a small unit should not commit a megabyte before it has
  // read a byte, and the commit is one of the few costs a one-file compile pays
  // before it has any work to do.  Growth still takes whole CPRIME_ARENA_CHUNK
  // chunks (cprime_alloc), so a large unit's syscall count is unchanged.
  a->head = cprime_arena_chunk_new_min(bytes, 64 * 1024);
  a->total = 0;
  a->chunks = a->head ? 1 : 0;
  a->failed = a->head ? 0 : 1;
  for (u32 i = 0; i < CPRIME_ARENA_RECENT; i++) {
    a->recent_base[i] = 0;
    a->recent_cap[i] = 0;
  }
  a->recent_next = 0;
}

// align must be a power of two.  Returns 0 when the operating system refuses a
// chunk, which the caller turns into a diagnostic rather than a crash.
static void* cprime_alloc(CprimeArena* a, u64 bytes, u64 align) {
  CprimeArenaChunk* c = a->head;
  if (!c) { a->failed = 1; return 0; }
  u64 at = (c->used + (align - 1)) & ~(align - 1);
  if (at + bytes > c->cap) {
    // A small request always fits a fresh chunk; only a request larger than the
    // chunk size needs a chunk sized to it.
    CprimeArenaChunk* n = cprime_arena_chunk_new(bytes);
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
static void* cprime_alloc0(CprimeArena* a, u64 bytes, u64 align) {
  return cprime_alloc(a, bytes, align);
}

static int cprime_arena_full(const CprimeArena* a) {
  return a->head == 0 || a->failed;
}

static int cprime_arena_contains(CprimeArena* a, const void* p) {
  if (!a || !p) return 0;
  u64 at = (u64)p;
  for (u32 i = 0; i < CPRIME_ARENA_RECENT; i++) {
    if (!a->recent_base[i]) continue;
    u64 recent = (u64)a->recent_base[i];
    if (at >= recent && at < recent + a->recent_cap[i]) return 1;
  }
  for (CprimeArenaChunk* c = a->head; c; c = c->next) {
    u64 base = (u64)c->base;
    if (at >= base && at < base + c->cap) {
      u32 slot = a->recent_next++ & (CPRIME_ARENA_RECENT - 1);
      a->recent_base[slot] = c->base;
      a->recent_cap[slot] = c->cap;
      return 1;
    }
  }
  return 0;
}
