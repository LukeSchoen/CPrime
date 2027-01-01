struct State {
  typedef void (*Callback)(int);
  bool enabled;
};

int main() {
  State yes = {true};
  State no = {false};
  return yes.enabled != true || no.enabled != false;
}
