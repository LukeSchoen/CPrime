/* cprime.h - the runtime-code-generation library.
 *
 * A host program compiles a translation unit as a string and calls the result
 * through an ordinary function pointer:
 *
 *     CprimeState *s = cprime_new();
 *     cprime_add_include_path(s, "C:/my/headers");
 *     if (!cprime_compile_string(s, source)) { puts(cprime_error(s)); return 1; }
 *     if (!cprime_relocate(s))              { puts(cprime_error(s)); return 1; }
 *     int (*add)(int, int) = (int (*)(int, int))cprime_get_symbol(s, "add");
 *     printf("%d\n", add(2, 3));
 *     cprime_delete(s);
 *
 * The image is linked into the *calling process*: a symbol is an address in the
 * host, and the call above is an ordinary indirect call - no child process and
 * no console.  A name the code declares but does not define can be answered
 * with a host address instead, with cprime_add_symbol(), which is how compiled
 * code calls back into the program that compiled it.
 *
 * The header is C and C++ at once, and every function is extern "C" in the DLL.
 */

#ifndef CPRIME_H
#define CPRIME_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct CprimeState CprimeState;

/* A state owns one compilation, its arena and its image. */
CprimeState *cprime_new(void);
void        cprime_delete(CprimeState *s);

/* The last error, or an empty string. */
const char *cprime_error(CprimeState *s);

/* Called with the message every time an error is recorded. */
void        cprime_set_error_func(CprimeState *s, void *opaque,
                                 void (*fn)(void *opaque, const char *msg));

/* Configuration, all of it optional and all of it before the compile. */
int         cprime_add_include_path(CprimeState *s, const char *path);
void        cprime_define_symbol(CprimeState *s, const char *name, const char *value);
int         cprime_add_library(CprimeState *s, const char *library);

/* A symbol the compiled code may call back into the host through. */
int         cprime_add_symbol(CprimeState *s, const char *name, const void *addr);

/* Compile. `name` is what a diagnostic says the source is called. */
int         cprime_compile_string(CprimeState *s, const char *src);
int         cprime_compile_string_file(CprimeState *s, const char *src,
                                      const char *name);

/* Link into this process, and answer with an address in it. */
int         cprime_relocate(CprimeState *s);
void       *cprime_get_symbol(CprimeState *s, const char *name);

/* Or write the module as an executable instead of linking it here; the source
 * then needs an entry point (`main`).  One state links *or* writes, not both. */
int         cprime_output_file(CprimeState *s, const char *path);

#ifdef __cplusplus
}
#endif

#endif /* CPRIME_H */
