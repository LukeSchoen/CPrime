#include "macros.inc"
.text
.globl asm_pre_answer
.type asm_pre_answer,@function
asm_pre_answer:
#if ASM_ANSWER == 42
  movl $ASM_CHOOSE(ASM_ANSWER), %eax
#else
  movl $1, %eax
#endif
  ret
.size asm_pre_answer, .-asm_pre_answer
