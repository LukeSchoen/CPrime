namespace { struct S { double v; }; }
int local_sum(S* s) { return 2000 + (int)s->v; }
int provider_sum() {
  S s;
  s.v = 7.0;
  return local_sum(&s);
}
