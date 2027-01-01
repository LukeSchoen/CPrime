// EXPECT_LINK_FAIL: 1
// A function template that is used but never defined has no specialization to
// call.  The instantiation symbol was emitted weak, so the linker accepted the
// undefined reference, bound it to address 0, and the program faulted at the
// call.  A call with no reachable definition must be a link-time error.

template<class T> T add(T left, T right);

int main()
{
  return add(1, 2);
}
