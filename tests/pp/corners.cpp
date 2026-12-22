// The corners: a directive split across lines by a splice, a comment between a
// directive name and its argument, and a macro that expands to a directive.

#define A 1
#define\
    B 2

/* comment */ #define C 3

int a = A;
int b = B;
int c = C;

#line 100 "elsewhere.cpp"
int d = __LINE__;
int e = __COUNTER__;
int f = __COUNTER__;
