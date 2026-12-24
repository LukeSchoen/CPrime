asm(
  ".text\n"
  ".globl file_scope_answer\n"
  ".type file_scope_answer,@function\n"
  "file_scope_answer:\n"
  "  movl $42, %eax\n"
  "  ret\n"
  ".size file_scope_answer, .-file_scope_answer\n"
);

extern "C" int file_scope_answer();

int main() {
  return file_scope_answer() == 42 ? 0 : 7;
}
