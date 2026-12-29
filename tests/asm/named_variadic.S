#define DEFINE(name, body...) \
  .text; \
  .globl name; \
  .type name,@function; \
  name: body; \
  .size name, .-name

DEFINE(main, movl $42, %eax; ret)
