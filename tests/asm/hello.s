# A minimal hand-written Windows x64 program in pmini assembly text:
# `main` returns 42, which the synthesized startup passes to ExitProcess.
.text
.globl main
.type main,@function
main:
  .byte 0xb8, 0x2a, 0x00, 0x00, 0x00, 0xc3
.size main, 6
