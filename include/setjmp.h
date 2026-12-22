#ifndef PMINI_SETJMP_H
#define PMINI_SETJMP_H

typedef unsigned long long jmp_buf[16];

extern "C" int setjmp(jmp_buf);
extern "C" void longjmp(jmp_buf, int);

#endif
