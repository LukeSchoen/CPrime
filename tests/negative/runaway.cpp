// A template that instantiates a fresh type forever must stop inside the
// instantiation budget with a diagnostic, never hang and never exhaust memory
// (G4.4).
template <class T>
T grow(T v) { return grow(&v); }

int main() {
  int x = 0;
  return (int)grow(x);
}
