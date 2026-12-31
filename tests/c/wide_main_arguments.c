// MSVC-style wmain startup supplies the program name through a wide argv.
#include <stdio.h>

int wmain(int argc, wchar_t **argv)
{
    int named = argc > 0 && argv != 0 && argv[0] != 0 && argv[0][0] != 0;
    printf("%d %d\n", argc, named);
    return argc == 1 && named ? 0 : 1;
}
