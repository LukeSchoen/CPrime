static struct {
  int value;
  void set(int v) { value = v; }
  int get() const { return value; }
} anonymous_object;

int main() {
  anonymous_object.set(7);
  return anonymous_object.get() == 7 ? 0 : 1;
}
