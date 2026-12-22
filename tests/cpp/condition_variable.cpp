// The shipped `<condition_variable>`: kernel32's `CONDITION_VARIABLE` paired
// with the SRW the `unique_lock` holds.  The predicate form is the one the
// standard asks be used in a loop.
//
// `wait_for` is *not* fenced here: its declaration takes a dependent qualified
// template-id parameter (`const chrono::duration<Rep, Period>&`) and a member
// function template with that parameter type is not parsed - the call site
// reports `condition_variable:44:24 expected ')' in a parameter list` and no
// overload matches (`build/p4.cpp` is the minimal repro).  Recorded as owed.
#include <condition_variable>
#include <mutex>
#include <cstdio>

int main() {
  std::condition_variable cv;
  std::mutex m;
  std::unique_lock<std::mutex> lock(m);

  // A predicate that already holds never waits: the loop's body does not run.
  cv.wait(lock, [] { return true; });
  std::printf("%d\n", (int)lock.owns_lock());

  cv.notify_one();
  cv.notify_all();

  std::cv_status status = std::cv_status::timeout;
  std::printf("%d %d\n", (int)(status == std::cv_status::timeout),
              (int)(status != std::cv_status::no_timeout));
  return 0;
}
