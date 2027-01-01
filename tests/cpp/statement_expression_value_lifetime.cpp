int live;

struct Tracked {
  int value;
  Tracked(int v) : value(v) { ++live; }
  Tracked(const Tracked &other) : value(other.value) { ++live; }
  ~Tracked() { --live; }
};

int main() {
  int value = ({ int inner = 4; inner + 1; });
  int calls = 0;
  int selected = false ? ({ ++calls; 1; }) : ({ ++calls; 7; });
  if (value != 5 || selected != 7 || calls != 1) return 1;
  int copy = ({ Tracked local(9); local.value; });
  if (copy != 9 || live != 0) return 2;
  return 0;
}
