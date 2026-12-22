/* pminirun.c - a host that uses libpmini.dll.
 *
 * This is the proof, in the shape CPrime ships `cprimerun.c` in: it loads the
 * library, compiles a translation unit that nothing on disk contains, links it
 * into its own process, and calls the function it produced.
 *
 *   pminirun.exe                 the built-in source, one function
 *   pminirun.exe file.cpp f 3 4  compile file.cpp, call f(3,4), print the result
 *
 * It loads the DLL by name so it has no import library to carry and so the
 * exports the library claims are the exports it actually has: every symbol this
 * program looks up is looked up the way any host would.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pmini.h"

typedef PminiState *(*PminiNew)(void);
typedef void        (*PminiDelete)(PminiState *);
typedef int         (*PminiCompile)(PminiState *, const char *);
typedef int         (*PminiCompileNamed)(PminiState *, const char *, const char *);
typedef int         (*PminiRelocate)(PminiState *);
typedef void       *(*PminiGetSymbol)(PminiState *, const char *);
typedef const char *(*PminiError)(PminiState *);
typedef int         (*PminiOutputFile)(PminiState *, const char *);
typedef int         (*PminiAddSymbol)(PminiState *, const char *, const void *);

/* The DLL is loaded by name, through its own export table: the host has no
 * import library and no link-time symbol, which is also what makes the export
 * list part of what this program proves. */
extern void *LoadLibraryA(const char *name);
extern void *GetProcAddress(void *mod, const char *name);

/* The host's own function.  Compiled code reaches it through pmini_add_symbol:
 * the module is linked *into this process*, so the address the linker writes is
 * an address here, and the call the compiled code makes is a call into this
 * program.  That is the difference between a compiler that writes a program and
 * a compiler that is part of one. */
static int host_bias(int x) { return x + 100; }

static const char builtin_source[] =
    "extern \"C\" int host_bias(int);\n"
    "extern \"C\" int multiply(int a, int b) {\n"
    "    int r = 0;\n"
    "    for (int i = 0; i < b; i++) r += a;\n"
    "    return r + host_bias(0);\n"
    "}\n";

int main(int argc, char **argv) {
    char errbuf[256];
    const char *source = builtin_source;
    char *file_source = 0;
    const char *func_name = "multiply";
    int arg_a = 6, arg_b = 7;
    /* `pminirun.exe -out out.exe file.cpp` writes an executable instead of
     * linking here, which is the same API's other half. */
    int write_only = (argc > 3 && argv[1][0] == '-' && strcmp(argv[1], "-out") == 0);
    const char *out_path = write_only ? argv[2] : 0;
    const char *in_path = write_only ? argv[3] : (argc > 1 ? argv[1] : 0);

    /* Loading by name, through the DLL's own export table, is the whole of the
     * host's link step: no import library, no link-time symbol. */
    void *mod = (void *)0;
    {
        const char *names[3];
        int i;
        names[0] = "libpmini.dll";
        names[1] = "build\\libpmini.dll";
        names[2] = "build/libpmini.dll";
        for (i = 0; i < 3 && !mod; i++) mod = LoadLibraryA(names[i]);
        if (!mod) { fprintf(stderr, "pminirun: cannot load libpmini.dll\n"); return 2; }

        PminiNew new_state = (PminiNew)GetProcAddress(mod, "pmini_new");
        PminiCompile compile1 = (PminiCompile)GetProcAddress(mod, "pmini_compile_string");
        PminiCompileNamed compile2 =
            (PminiCompileNamed)GetProcAddress(mod, "pmini_compile_string_file");
        PminiRelocate relocate = (PminiRelocate)GetProcAddress(mod, "pmini_relocate");
        PminiGetSymbol get_symbol = (PminiGetSymbol)GetProcAddress(mod, "pmini_get_symbol");
        PminiError last_error = (PminiError)GetProcAddress(mod, "pmini_error");
        PminiDelete del = (PminiDelete)GetProcAddress(mod, "pmini_delete");
        PminiAddSymbol add_symbol = (PminiAddSymbol)GetProcAddress(mod, "pmini_add_symbol");

        if (!new_state || !compile1 || !relocate || !get_symbol || !last_error || !del) {
            fprintf(stderr, "pminirun: libpmini.dll is missing exports\n");
            return 2;
        }

        if (in_path) {
            FILE *f = fopen(in_path, "rb");
            long n;
            if (!f) { fprintf(stderr, "pminirun: cannot read %s\n", in_path); return 2; }
            fseek(f, 0, SEEK_END);
            n = ftell(f);
            fseek(f, 0, SEEK_SET);
            file_source = (char *)malloc((size_t)n + 1);
            if (!file_source || fread(file_source, 1, (size_t)n, f) != (size_t)n) {
                fprintf(stderr, "pminirun: cannot read %s\n", in_path);
                return 2;
            }
            file_source[n] = 0;
            fclose(f);
            source = file_source;
            if (argc > 2) func_name = argv[2];
            if (argc > 3) arg_a = atoi(argv[3]);
            if (argc > 4) arg_b = atoi(argv[4]);
        }

        PminiState *s = new_state();
        if (add_symbol && !file_source) add_symbol(s, "host_bias", (const void *)host_bias);
        int ok = file_source && compile2 ? compile2(s, source, "pminirun") : compile1(s, source);
        if (!ok) {
            fprintf(stderr, "pminirun: %s\n", last_error(s));
            return 1;
        }
        if (write_only) {
            PminiOutputFile output_file =
                (PminiOutputFile)GetProcAddress(mod, "pmini_output_file");
            if (!output_file || !output_file(s, out_path)) {
                fprintf(stderr, "pminirun: %s\n", last_error(s));
                return 1;
            }
            printf("wrote %s\n", out_path);
            del(s);
            free(file_source);
            return 0;
        }
        if (!relocate(s)) {
            fprintf(stderr, "pminirun: %s\n", last_error(s));
            return 1;
        }
        {
            int (*fn)(int, int) = (int (*)(int, int))get_symbol(s, func_name);
            if (!fn) {
                sprintf(errbuf, "no symbol '%s' in the module", func_name);
                fprintf(stderr, "pminirun: %s\n", errbuf);
                return 1;
            }
            printf("%s(%d, %d) = %d\n", func_name, arg_a, arg_b, fn(arg_a, arg_b));
        }
        del(s);
    }
    free(file_source);
    return 0;
}
