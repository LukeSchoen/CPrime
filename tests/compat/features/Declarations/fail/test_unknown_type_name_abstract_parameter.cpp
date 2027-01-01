// EXPECT_COMPILE_FAIL: 1
// EXPECT_COMPILE_ERROR: unknown type name 'clImage'
/* A Declarator Of Type Void Can Never Be An Object, So The Parenthesized List
   After Its Name Is Its Parameter List And The Type In It Is The One To Name.
   This Shape Used To Read As A Void Object And Report `declaration of void
   object` Instead. */
void submit(clImage);
void submit(int level, clImage);
