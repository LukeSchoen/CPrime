// cprime's shipped <sys/timeb.h> - Microsoft CRT wall-clock milliseconds.
#ifndef CPRIME_SYS_TIMEB_H
#define CPRIME_SYS_TIMEB_H

typedef long long time_t;

struct _timeb {
  time_t time;
  unsigned short millitm;
  short timezone;
  short dstflag;
};

typedef struct _timeb timeb;

extern "C" void _ftime(struct _timeb*);

#endif
