// A fold whose *pattern defines something* - here a lambda - is out of the
// accepted set: it has to be a located diagnostic, never a crash and never a
// silent wrong answer (G3.3).  (The pattern is copied into a synthesized token
// stream, and a defining construct records its body as a span of the stream it
// was read from.)  A unary fold and a single-pack binary fold are in the set now
// and live in tests/cpp/packs.cpp.
template <class... Ts>
int call_each(Ts... xs) {
  return ([](int v) { return v + 1; }(xs) + ...);
}

int main() { return call_each(1, 2, 3) - 9; }
