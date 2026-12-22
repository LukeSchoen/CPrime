/* pmini.h - the runtime-code-generation library.
 *
 * A host program compiles a translation unit as a string and calls the result
 * through an ordinary function pointer:
 *
 *     PMINIState *s = pmini_new();
 *     pmini_add_include_path(s, "C:/my/headers");
 *     if (!pmini_compile_string(s, source)) { puts(pmini_error(s)); return 1; }
 *     if (!pmini_relocate(s))              { puts(pmini_error(s)); return 1; }
 *     int (*add)(int, int) = (int (*)(int, int))pmini_get_symbol(s, "add");
 *     printf("%d\n", add(2, 3));
 *     pmini_delete(s);
 *
 * The image is linked into the *calling process*: a symbol is an address in the
 * host, and the call above is an ordinary indirect call - no child process and
 * no console.  A name the code declares but does not define can be answered
 * with a host address instead, with pmini_add_symbol(), which is how compiled
 * code calls back into the program that compiled it.
 *
 * The header is C and C++ at once, and every function is extern "C" in the DLL.
 */

#ifndef PMINI_H
#define PMINI_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct PminiState PminiState;

/* A state owns one compilation, its arena and its image. */
PminiState *pmini_new(void);
void        pmini_delete(PminiState *s);

/* The last error, or an empty string. */
const char *pmini_error(PminiState *s);

/* Called with the message every time an error is recorded. */
void        pmini_set_error_func(PminiState *s, void *opaque,
                                 void (*fn)(void *opaque, const char *msg));

/* Configuration, all of it optional and all of it before the compile. */
int         pmini_add_include_path(PminiState *s, const char *path);
void        pmini_define_symbol(PminiState *s, const char *name, const char *value);
int         pmini_add_library(PminiState *s, const char *library);

/* A symbol the compiled code may call back into the host through. */
int         pmini_add_symbol(PminiState *s, const char *name, const void *addr);

/* Compile. `name` is what a diagnostic says the source is called. */
int         pmini_compile_string(PminiState *s, const char *src);
int         pmini_compile_string_file(PminiState *s, const char *src,
                                      const char *name);

/* Link into this process, and answer with an address in it. */
int         pmini_relocate(PminiState *s);
void       *pmini_get_symbol(PminiState *s, const char *name);

/* Or write the module as an executable instead of linking it here; the source
 * then needs an entry point (`main`).  One state links *or* writes, not both. */
int         pmini_output_file(PminiState *s, const char *path);

#ifdef __cplusplus
}
#endif

#endif /* PMINI_H */
