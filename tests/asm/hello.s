# A minimal hand-written Windows x64 program in AT&T/GAS assembly text:
# `main` returns 42, which the synthesized startup passes to ExitProcess.
.text
.globl main
.type main,@function
main:
  movl $42, %eax
  ret
.size main, .-main
