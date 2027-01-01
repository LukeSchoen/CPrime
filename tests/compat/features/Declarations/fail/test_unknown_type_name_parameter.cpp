// EXPECT_COMPILE_FAIL: 1
// EXPECT_COMPILE_ERROR: unknown type name 'clImage'
/* A Declaration-Specifier-Sequence Has To Name A Type.  `const clImage` Holds
   Only A Qualifier, So The Name That Follows Is The Type The Writer Meant And
   The Diagnostic Has To Name It - The Shape A Header Hits When It Uses A Class
   It Never Included.  The Operator After The Name (`&` Here) Is Not The
   Mistake, And Blaming It Costs The Reader The Whole Reduction. */
class Loader
{
public:
  void Load(const clImage &texture, int a = 1);
};
