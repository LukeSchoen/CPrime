// The shipped `<mutex>`: the SRWLOCK-backed `mutex`, the counting
// `recursive_mutex`, and the two guards.  `try_lock` is the observability - a
// held lock fails it and a released one passes it.
#include <mutex>
#include <cstdio>

int main() {
  std::mutex m;
  {
    std::lock_guard<std::mutex> guard(m);
    std::printf("locked\n");
    // The lock is held, so another `try_lock` from the same thread fails.
    std::printf("%d\n", (int)m.try_lock());
  }
  std::printf("%d\n", (int)m.try_lock());
  m.unlock();

  std::unique_lock<std::mutex> u(m);
  std::printf("%d\n", (int)u.owns_lock());
  u.unlock();
  std::printf("%d\n", (int)u.owns_lock());
  std::printf("%d\n", (int)u.try_lock());
  u.unlock();

  // The recursive form re-enters and only releases on the last unlock.
  std::recursive_mutex r;
  r.lock();
  r.lock();
  std::printf("%d\n", (int)r.try_lock());
  r.unlock();
  r.unlock();
  r.unlock();
  std::printf("%d\n", (int)r.try_lock());
  r.unlock();
  return 0;
}
