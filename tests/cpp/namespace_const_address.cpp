namespace flags {
  const int indent = 1;
  const unsigned defaults = indent;
  const int *address = &indent;
  const int &reference = indent;
}

int main() {
  if (flags::defaults != 1) return 1;
  if (flags::address != &flags::indent) return 2;
  if (&flags::reference != &flags::indent) return 3;
  return 0;
}
