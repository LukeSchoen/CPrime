// #if, #elif, #else, #endif, #ifdef, #ifndef and the integer constant
// expression evaluator.  Input to G1.1.

#define VERSION 201703L

#if VERSION >= 201703L
int modern = 1;
#elif VERSION >= 201402L
int modern = 2;
#else
int modern = 0;
#endif

#ifdef NOT_DEFINED
int absent = 1;
#endif

#ifndef NOT_DEFINED
int present = 1;
#endif

#if defined(VERSION) && (VERSION - 201703L == 0)
int exact = 1;
#endif

#if 1 + 2 * 3 == 7 && (1 << 4) == 16
int arithmetic = 1;
#endif
