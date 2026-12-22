// C++17 structured bindings: `auto [a, b] = e` and the reference forms over an
// array and an aggregate, the bit-field and reference-member cases, `decltype`
// of a binding, and the hidden object's lifetime.
struct Record {
  int number;
  int &reference;
  unsigned bits : 3;
};
int main() {
  int referred = 5;
  Record record = {3, referred, 6};
  auto [number, reference, bits] = record;   // copy: bindings alias the copy
  number = 9;
  reference = 7;                             // a reference member reaches referred
  bits = 2;
  if (record.number != 3 || referred != 7 || record.bits != 6) return 1;
  if (reference != 7) return 2;

  const auto &[cn, cr, cb] = record;         // reference binding: alias record
  cr = 8;
  if (&cn != &record.number || referred != 8 || cb != 6) return 3;

  int values[2] = {4, 9};
  auto [copy_a, copy_b] = values;            // an array copy is element-wise
  copy_a = 20;
  if (values[0] != 4 || copy_b != 9) return 4;
  auto &[a, b] = values;                     // ... and the reference form aliases
  a = 7;
  b = 11;
  if (values[0] != 7 || values[1] != 11 || &a != &values[0]) return 5;

  decltype(bits) full_width = 257;           // decltype is the member's type
  return full_width != 257;
}
