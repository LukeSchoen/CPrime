.text
.globl asm_add42
.type asm_add42,@function
asm_add42:
  leaq 7(%rcx), %rax
  ret
.size asm_add42, .-asm_add42
