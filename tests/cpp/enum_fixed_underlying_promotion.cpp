enum Wide : long long { wide = 0x100000000LL };

int select(long long) { return 1; }
int select(int) { return 2; }
int select(double) { return 3; }

int main() { return select(wide) != 1; }
