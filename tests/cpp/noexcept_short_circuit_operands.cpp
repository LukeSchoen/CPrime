int calls;
int safe() noexcept { ++calls; return 1; }
int risky() { ++calls; return 2; }

static_assert(!noexcept(false && risky()), "both logical operands participate");
static_assert(!noexcept(true ? safe() : risky()), "both conditional arms participate");
static_assert(noexcept(safe()), "plain safe call");

int main() { return calls == 0 ? 0 : 1; }
