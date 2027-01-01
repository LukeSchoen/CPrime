/* A file-scope `constexpr auto` scalar is load-time constant data, and its
   value is usable as a constant expression.  The deduced-type declaration
   path used to lower it to dynamic initialization, whose `bss` storage
   carries no bytes and only the class-object evaluator could fill, so the
   declaration was rejected. */
// EXPECT_EXIT: 0

constexpr auto count = 4;
int table[count];

int main()
{
    return sizeof(table) / sizeof(table[0]) == count ? 0 : 1;
}
