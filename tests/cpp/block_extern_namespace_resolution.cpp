namespace Named {
int read() {
  extern int value;
  return value;
}
int value = 9;
}

namespace {
int hidden_read() {
  extern int hidden;
  return hidden;
}
int hidden = 4;
}

int main() {
  return Named::read() == 9 && hidden_read() == 4 ? 0 : 1;
}
