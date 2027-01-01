enum class Policy { now };

template <class F, class... Args>
int choose(F, Args...) { return 2; }

template <class F, class... Args>
int choose(Policy, F, Args...) { return 1; }

int main() { return choose(Policy::now, 7) != 1; }
