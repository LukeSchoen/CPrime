static int return_value(int value) {
  return value;
}

int main(int argc, char** argv) {
  (void)argv;
  return return_value(argc == 1 ? 37 : 1);
}
