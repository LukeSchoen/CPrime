// EXPECT_SOURCES: ["unnamed_namespace_type_identity_other.cpp"]
namespace { struct S { int v; }; }
int local_sum(S* s) { return 1000 + s->v; }
int provider_sum();
int main() {
  S s;
  s.v = 5;
  return local_sum(&s) == 1005 && provider_sum() == 2007 ? 0 : 1;
}
