extern "C" int asm_add42(int);

int main() {
  return asm_add42(35) == 42 ? 0 : 9;
}
