enum class Mode {
  Legacy [[deprecated]] = 0,
  Current = 1
};

int main() {
  Mode mode = Mode::Legacy;
  return mode == Mode::Legacy ? 0 : 1;
}
