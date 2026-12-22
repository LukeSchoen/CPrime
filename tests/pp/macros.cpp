// Object-like and function-like macros, # and ##, __VA_ARGS__, rescanning and
// blue paint.  This is an input to the preprocess gate (G1.1).

#define EMPTY
#define ONE 1
#define ADD(a, b) ((a) + (b))
#define STR(x) #x
#define CAT(a, b) a##b
#define LOG(fmt, ...) report(fmt, ##__VA_ARGS__)
#define SELF SELF

int a = ONE;
int b = ADD(1, 2);
const char* s = STR(ONE);
int c = CAT(FO, O);
int d = LOG("x", 1, 2);
int e = SELF;
