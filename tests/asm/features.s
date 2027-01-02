# Representative assembler regression: expressions, numeric local labels,
# branch relaxation, scalar/x87/SSE/MMX, prefixes, RIP-relative addends,
# directives, and generic/pushed sections.
.text
.hidden asm_features
.globl asm_features
.type asm_features,@function
asm_features:
  pushq %rbp
  movq %rsp, %rbp
  subq $32, %rsp

  movq $21, -8(%rbp)
  movq -8(%rbp), %rax
  addq %rax, %rax
  cmpq $42, %rax
  jne .Lfail1

  # Unsuffixed mnemonics keep their full spelling even when it ends in a size
  # letter: `sub`, `shl`, and `imul` infer the width from their operands.
  movq $84, %rax
  sub $21, %rax
  sub $21, %rax
  cmpq $42, %rax
  jne .Lfail8
  movq $6, %rax
  movq $7, %rcx
  imul %rcx, %rax
  cmpq $42, %rax
  jne .Lfail9
  shl $1, %rax
  shr $1, %rax
  cmpq $42, %rax
  jne .Lfail10

  movl $3, %ecx
1:
  decl %ecx
  cmpl $0, %ecx
  jne 1b

  # The skipped block forces the forward jump to relax to rel32.
  jmp 2f
  .fill 300, 1, 0x90
2:
  .rept 4
  nop
  .endr
  .set FEATURE, (3 << 3) + 18
  movq $FEATURE, %rax
  cmpq $42, %rax
  jne .Lfail2

  # Symbolic addend on a RIP-relative memory reference.
  leaq values + 4(%rip), %rax
  cmpl $42, (%rax)
  jne .Lfail3

  # x87 stack and scalar SSE conversion/arithmetic.
  fld1
  fstpl -16(%rbp)
  movq $6, %rax
  cvtsi2sdq %rax, %xmm0
  movq $7, %rax
  cvtsi2sdq %rax, %xmm1
  mulsd %xmm1, %xmm0
  cvttsd2siq %xmm0, %rax
  cmpq $42, %rax
  jne .Lfail4

  # MMX register/public instruction path.
  movq $42, %rax
  movq %rax, %mm1
  movq %mm1, %rax
  cmpq $42, %rax
  jne .Lfail5
  emms

  # Atomic and string-prefix forms.
  leaq lockword(%rip), %r10
  movl $1, %eax
  lock cmpxchgl %eax, (%r10)
  jne .Lfail6
  leaq scratch(%rip), %rdi
  xorl %eax, %eax
  movl $8, %ecx
  rep stosq
  cmpq $0, scratch(%rip)
  jne .Lfail7

  # An extended index register needs REX.X (bit 2), not REX.B (bit 1): with the
  # base in %r10 and the index in %r8, the store must land at scratch[5].
  leaq scratch(%rip), %r10
  movq $0, %rax
  movq $5, %r8
  movq $42, (%r10,%r8,8)
  cmpq $42, scratch+40(%rip)
  jne .Lfail11

  xorl %eax, %eax
  jmp .Ldone
.Lfail1:
  movl $1, %eax
  jmp .Ldone
.Lfail2:
  movl $2, %eax
  jmp .Ldone
.Lfail3:
  movl $3, %eax
  jmp .Ldone
.Lfail4:
  movl $4, %eax
  jmp .Ldone
.Lfail5:
  movl $5, %eax
  jmp .Ldone
.Lfail6:
  movl $6, %eax
  jmp .Ldone
.Lfail7:
  movl $7, %eax
  jmp .Ldone
.Lfail8:
  movl $8, %eax
  jmp .Ldone
.Lfail9:
  movl $9, %eax
  jmp .Ldone
.Lfail10:
  movl $10, %eax
  jmp .Ldone
.Lfail11:
  movl $11, %eax
.Ldone:
  leave
  ret
.size asm_features, .-asm_features

.section .rodata.features,"a",@progbits
.align 8
values:
  .long 7, 42

.section .rodata.difference,"a"
  .long forward_end - forward_start
forward_start:
  .long 1, 2
forward_end:

.pushsection .custom.features,"aw",@progbits
  .byte 99
  .space 3, 0xcc
  .org 8, 0
  .byte 1
.previous
  .byte 0
.popsection

.data
.align 4
lockword:
  .long 1
.balign 16
scratch:
  .zero 64
