// Two candidates that neither dominates: the call is ambiguous and must say so.
int f(int, int) { return 1; }
int f(double, double) { return 2; }

int main() { return f(1, 2.0); }
