// Pointers, arrays, and the string literals: what an address means here.
int sum(const int* v, int n) {
  int s = 0;
  for (int i = 0; i < n; i++) s += v[i];
  return s;
}

int strlen_(const char* s) {
  const char* p = s;
  while (*p) p++;
  return (int)(p - s);
}

int main() {
  int v[5] = {2, 4, 6, 8, 10};
  int* p = v;
  int total = sum(v, 5);
  total += sum(p + 2, 3);
  total += *(p + 1);
  total -= *v;

  int m[2][3] = {{1, 2, 3}, {4, 5, 6}};
  total += m[0][2] + m[1][0];

  const char* s = "hello";
  total += strlen_(s);
  total += s[1];
  return total % 251;
}
