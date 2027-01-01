// EXPECT_COMPILE_FAIL: 1
// EXPECT_COMPILE_ERROR: unknown type name 'main'
/* C++ Requires A Type Specifier On Every Declaration, So A Definition Spelled
   Without One Is Rejected Rather Than Read As Implicit Int.  GCC And Clang
   Both Refuse It In C++, And MSVC Makes It Error C4430. */
main()
{
  return 0;
}
