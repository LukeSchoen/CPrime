// C++20 coroutines are out of set: a located diagnostic.
int f() {
  co_return 1;
}

int main() { return f(); }
