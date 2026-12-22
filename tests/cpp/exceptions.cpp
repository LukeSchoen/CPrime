// Exceptions: a thrown value is copied out, the innermost handler frame is
// popped, and control resumes at that frame's landing pad after the
// destructors of what the throw is leaving behind have run.  A function's
// landing pad runs its own live destructors and unwinds onward, so a throw
// crossing several frames destroys each frame's objects in order.
extern "C" int printf(const char*, ...);

struct Guard {
  const char* n;
  Guard(const char* s) { n = s; printf("+%s\n", n); }
  ~Guard() { printf("-%s\n", n); }
};

static int cleans = 0;
struct Counter { ~Counter() { cleans++; } };

void deep() { Counter c; throw 7; }
void middle() { Counter c2; deep(); }

int classify(int k) {
  if (k == 0) throw 1;
  if (k == 1) throw 2.5;
  return 99;
}

// A function that returns (rather than falling off its end) has to leave its own
// handler frame the way the fall-through exit does.  A frame left on the list is
// one the *next* call at the same stack depth pushes over, and then the frame's
// `prev` points at itself and the unwinder loops forever.
int returning(int x) { return x + 1; }
int thrower(int x) {
  if (x) throw x;
  return 0;
}

// A *temporary* live when the throw unwinds is destroyed too, not only named
// locals: the temporary of `boom(make("tmp"))` dies before the handler runs.
struct Tmp {
  const char* n;
  Tmp(const char* s) : n(s) { printf("+%s\n", n); }
  ~Tmp() { printf("-%s\n", n); }
};
Tmp make_tmp(const char* s) { return Tmp(s); }
void boom(const Tmp& t) {
  (void)t;
  throw 4;
}

int main() {
  try {
    Guard g("try");
    middle();
  } catch (int v) {
    printf("caught %d cleans %d\n", v, cleans);
  }

  try { classify(0); } catch (int v) { printf("int %d\n", v); }
  try { classify(1); } catch (double d) { printf("double %f\n", d); }
  try { classify(2); } catch (...) { printf("no throw\n"); }

  try {
    try { throw 5; }
    catch (int v) { printf("rethrow %d\n", v); throw; }
  } catch (int v) { printf("outer %d\n", v); }

  try { throw 9; } catch (...) { printf("caught all\n"); }

  int acc = 0;
  try {
    acc = returning(1);
    acc += returning(2);
    printf("acc=%d\n", acc);
    thrower(3);
  } catch (int v) {
    printf("acc=%d caught %d\n", acc, v);
  }

  try {
    boom(make_tmp("tmp"));
  } catch (int v) {
    printf("tmp caught %d\n", v);
  }
  printf("done\n");
  return 0;
}
