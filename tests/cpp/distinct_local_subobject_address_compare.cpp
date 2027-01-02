void unavailable();

int main() {
  int values[2];
  if (&values[0] == &values[1]) unavailable();
  return &values[0] != &values[1] ? 0 : 1;
}
