// EXPECT_EXIT: 0
/* The receiver of a member function is the deepest entry of the local stack,
   and the unqualified lookups in its body are answered from it. A body with
   intervening locals must still resolve a member of its own class, one
   inherited from a base, one injected by an anonymous struct member and one
   named from a lambda that captures `this`, while a free function with as
   many locals has no receiver at all and keeps resolving its own names. */

struct Base
{
    int base_value;
    int base_add(int x) { return base_value + x; }
};

struct Holder : Base
{
    struct { int anon; };
    int own;

    int total(int seed)
    {
        int a0 = seed;
        int a1 = a0 + 1;
        int a2 = a1 + 1;
        int a3 = a2 + 1;
        int a4 = a3 + 1;
        int a5 = a4 + 1;
        int a6 = a5 + 1;
        int a7 = a6 + 1;
        int via_lambda = [this, a7]() { return own + anon + a7; }();
        return a0 + a1 + a2 + a3 + a4 + a5 + a6 + a7 + via_lambda + base_add(1);
    }
};

int free_total(int seed)
{
    int b0 = seed;
    int b1 = b0 + 1;
    int b2 = b1 + 1;
    int b3 = b2 + 1;
    int b4 = b3 + 1;
    return b0 + b1 + b2 + b3 + b4;
}

int main()
{
    Holder h;
    h.own = 3;
    h.anon = 5;
    h.base_value = 7;
    if (h.total(1) != 60) return 1;
    if (free_total(1) != 15) return 2;
    return 0;
}
