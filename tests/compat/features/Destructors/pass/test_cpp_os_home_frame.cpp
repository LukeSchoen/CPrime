// EXPECT_EXIT: 0
// EXPECT_COMPILE_ARGS: -Os
// Cycle 0046: the C++ -Os/-O1 fast frame reserved only its locals and pushed
// r12-r15 into the outgoing argument home area, so a callee that spilled an
// incoming argument (the Win64 prolog writes the register arguments at
// [rbp+16..rbp+40]) overwrote the caller's saves and the caller's epilog
// restored a spilled word. `test_cpp_fast_nonvolatile_unwind.cpp` pins the
// -O2 twin; this case pins -Os, the level the fault lived at, with the caller
// and callee kept as plain calls so the fast pass owns both frames.
//
// `spill` names every argument, so its prolog has to keep them in its own home
// area. `caller` accumulates across four calls and returns a value that
// depends on the accumulator before each call; `reference` is the same
// computation with the callee's work written at the call site, so it has no
// call, no fast frame and cannot be corrupted.

extern "C" int printf(const char *, ...);
volatile long long marker;

extern "C" __attribute__((noinline))
long long spill(long long a, long long b, long long c, long long d,
                long long *buf)
{
    int i;
    for (i = 0; i < 5; ++i) buf[i] = a + i;
    marker = a - b + c - d;
    return a + 2 * b + 3 * c + 4 * d;
}

static long long caller(long long seed, long long *buf)
{
    long long acc = seed;
    long long n = seed + 4;
    while (n > 0) {
        acc = acc + spill(acc, acc + 1, acc + 2, acc + 3, buf);
        acc = acc + n;
        n = n - 1;
    }
    return acc;
}

static long long reference(long long seed, long long *buf)
{
    long long acc = seed;
    long long n = seed + 4;
    while (n > 0) {
        int i;
        for (i = 0; i < 5; ++i) buf[i] = acc + i;
        marker = acc - (acc + 1) + (acc + 2) - (acc + 3);
        acc = acc + (acc + 2 * (acc + 1) + 3 * (acc + 2) + 4 * (acc + 3));
        acc = acc + n;
        n = n - 1;
    }
    return acc;
}

int main(void)
{
    long long buf[8];
    long long got;
    long long want;
    want = reference(3, buf);
    got = caller(3, buf);
    printf("%lld %lld\n", got, want);
    return got != want;
}
