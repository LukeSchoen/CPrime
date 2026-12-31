// Omitted aggregate members are initialized from an empty initializer list:
// scalars become zero, including members that follow a nested aggregate.
#include <stdio.h>

struct Pair {
    int first;
    long long second;
    int tail;
};

struct Outer {
    struct Pair pair;
    int last;
};

struct Inner {
    int first;
    int second;
};

struct Flattened {
    struct Inner inner;
    int last;
};

static int values[] = {1, 2, 3,};

int main(void)
{
    struct Pair pair = {7};
    struct Outer outer = {{9}, 11};
    struct Flattened flat = {13, 14, 15};
    printf("%d %lld %d %d %d %lld %d %d %d %d %u\n",
           pair.first, pair.second, pair.tail,
           outer.pair.first, outer.pair.second, outer.pair.tail, outer.last,
           flat.inner.first, flat.inner.second, flat.last,
           (unsigned)(sizeof(values) / sizeof(values[0])));
    return pair.second == 0 && pair.tail == 0
        && outer.pair.second == 0 && outer.pair.tail == 0
        && flat.inner.first == 13 && flat.inner.second == 14
        && flat.last == 15
        && sizeof(values) / sizeof(values[0]) == 3 ? 0 : 1;
}
