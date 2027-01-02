int never_defined();

int evaluate() {
  return (false && never_defined())
      || (true || never_defined())
      || sizeof(never_defined());
}

int main() {
  return evaluate() == 1 ? 0 : 1;
}
