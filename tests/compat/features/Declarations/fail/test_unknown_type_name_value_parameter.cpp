// EXPECT_COMPILE_FAIL: 1
// EXPECT_COMPILE_ERROR: unknown type name 'clImage'
/* Without A Qualifier The Same List Is `(clImage texture)` - Two Juxtaposed
   Ordinary Identifiers, Which No Expression Reading Exists For, So The
   Declaration Reading Is The Only One Meant And The Missing Type Is Named.
   This Is The Shape That Used To Read As An Object Declaration And Report
   `';' expected` Or `'clImage' undeclared` Instead. */
void submit(clImage texture);
