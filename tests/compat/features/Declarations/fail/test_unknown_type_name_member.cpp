// EXPECT_COMPILE_FAIL: 1
// EXPECT_COMPILE_ERROR: unknown type name 'clImage'
/* The Same Missing Type Specifier At Class Scope: A Data Member Declared With
   Only `const` Names No Type, So 'clImage' Is The Token To Report. */
struct Holder
{
  const clImage image;
};
