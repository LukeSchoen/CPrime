// EXPECT_COMPILE_FAIL: 1
// EXPECT_COMPILE_ERROR: unknown type name 'clImage'
/* And At Block Scope, Where The Declaration Is Probed As A Possible
   Expression Before The Statement Is Read: The Qualifier Still Names No
   Type, So 'clImage' Is Named Rather Than The Declarator After It. */
void store()
{
  const clImage *image = 0;
  (void)image;
}
