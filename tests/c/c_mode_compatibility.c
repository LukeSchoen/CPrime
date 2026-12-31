// C translation units admit identifiers that are C++ keywords, implicit
// declarations for later definitions, and array compound literals.
static int call_later(int value)
{
    return defined_later(value);
}

static int defined_later(int value)
{
    return value + 1;
}

static int cpp_keyword_identifier(void)
{
    char mutable[4];
    mutable[0] = 'o';
    mutable[1] = 'k';
    mutable[2] = '\0';
    return mutable[0] == 'o' && mutable[1] == 'k';
}

int main(void)
{
    char *pair = (char[2]){2, 5};
    if (call_later(4) != 5) return 1;
    if (!cpp_keyword_identifier()) return 2;
    if (pair[0] + pair[1] != 7) return 3;
    return 0;
}
