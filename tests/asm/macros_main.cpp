extern "C" int asm_pre_answer();

int main() {
  return asm_pre_answer() == 42 ? 0 : 11;
}
