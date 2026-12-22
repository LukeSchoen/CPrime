static int probes;

int main() {
  double value = 3.5;
  int kind = _Generic(
    (probes++, value),
    float: 1,
    double: 2,
    long double: 3
  );
  if (kind != 2 || probes != 0) return 1;

  int chosen = _Generic(
    probes,
    int: 7,
    default: 9
  );
  if (chosen != 7 || probes != 0) return 2;

  int evaluated = _Generic(
    value,
    float: 11,
    default: ++probes
  );
  if (evaluated != 1 || probes != 1) return 3;
  return 0;
}
