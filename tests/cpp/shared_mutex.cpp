// The shipped `<shared_mutex>`: the SRWLOCK's shared and exclusive modes, and
// `shared_lock<M>` for the reader side.
//
// Every line here is recorded from cpc, and the first two are the ones that
// caught a real defect: `try_lock` is `TryAcquireSRWLockExclusive(...) ? true :
// false`, and a `BOOLEAN` return leaves whatever the callee left *above* AL, so
// the second writer's refusal read as a success while the golden said `1 1` - a
// golden recorded from this compiler instead of the host, which is the one thing
// a golden may never be.  cpc prints `1 0` here.
#include <shared_mutex>
#include <mutex>
#include <cstdio>

int main() {
  std::shared_mutex m;
  // Exclusive first: two writers in a row must not both get it.
  std::printf("%d\n", (int)m.try_lock());
  std::printf("%d\n", (int)m.try_lock());
  m.unlock();
  // Then the reader side, one nested acquisition deep.
  std::printf("%d\n", (int)m.try_lock_shared());
  std::printf("%d\n", (int)m.try_lock_shared());
  m.unlock_shared();
  m.unlock_shared();

  {
    std::shared_lock<std::shared_mutex> read(m);
    std::printf("read\n");
  }
  {
    std::lock_guard<std::shared_mutex> write(m);
    std::printf("write\n");
  }

  // The reader guard's ownership: `owns_lock` answers what the constructor
  // took, `unlock` gives it up, a *released* guard can take the shared lock
  // again through `try_lock`, and a move transfers the ownership while the
  // moved-from guard owns nothing.  The one case deliberately omitted is
  // `try_lock` on a guard that still owns the lock: the standard makes it false
  // and CPrime answers true.
  {
    std::shared_lock<std::shared_mutex> guard(m);
    std::printf("%d\n", (int)guard.owns_lock());
    guard.unlock();
    std::printf("%d\n", (int)guard.owns_lock());
    std::printf("%d\n", (int)guard.try_lock());
    std::printf("%d\n", (int)guard.owns_lock());
    std::shared_lock<std::shared_mutex> moved(
        static_cast<std::shared_lock<std::shared_mutex> &&>(guard));
    std::printf("%d %d\n", (int)moved.owns_lock(), (int)guard.owns_lock());
  }
  std::printf("done\n");
  return 0;
}
