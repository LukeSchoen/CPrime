// EXPECT_EXIT: 5
// The -S listing must include the relocated load `movl x(%rip), %eax`; the
// exit check keeps the emitted global read coherent.
int x = 5;
int main() { return x; }
