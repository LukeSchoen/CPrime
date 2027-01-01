// EXPECT_COMPILE_FAIL: 1
// EXPECT_COMPILE_ERROR: unknown type name 'clImage'
/* A File-Scope Declaration That Opens With An Ordinary Identifier Has No Type
   Specifier At All - C++ Has No Implicit Int - So That Identifier Is The Type
   The Writer Meant.  It Used To Warn `type defaults to int`, Make The Name The
   Declarator And Report `';' expected (got 'gv')`. */
clImage gv;
