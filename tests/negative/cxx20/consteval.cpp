// C++20 `consteval`/`constinit` are out of set: a located diagnostic.
consteval int answered() { return 42; }

int main() { return answered() == 42 ? 0 : 1; }
