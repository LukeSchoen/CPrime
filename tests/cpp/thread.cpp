// The shipped `<thread>`: a real kernel32 thread that starts, runs and joins.
// The bound arguments are the point - the closure is arity-specialized (a member
// pack is not expressible in either compiler), so the callable plus its
// arguments must reach the worker as the call `f(a1, a2)`.
#include <thread>
#include <chrono>
#include <cstdio>
#include <functional>

static int seen;

static void remember(int* slot, int value) {
  *slot = value;
  seen = value;
}
static void make_three(int& target, int a, int b) { target = a + b; }

int main() {
  int three = 0;
  std::thread composed(make_three, std::ref(three), 4, 5);
  composed.join();
  if (three != 9) return 1;
  int slot = 0;
  std::thread task(remember, &slot, 7);
  std::printf("%d\n", (int)task.joinable());
  task.join();
  std::printf("%d %d\n", slot, seen);
  std::printf("%d\n", (int)task.joinable());

  // `hardware_concurrency` and the calling thread's id come from kernel32; the
  // id only has to be a stable, comparable value.
  std::printf("%d\n", (int)(std::thread::hardware_concurrency() >= 1));
  std::thread::id me = std::this_thread::get_id();
  std::printf("%d %d\n", (int)(me.value() != 0), (int)(me == me));

  // `sleep_for` may sleep longer, never less: one millisecond is measurable as
  // "still the same thread" rather than as a wall-clock number.
  std::this_thread::sleep_for(std::chrono::microseconds(1000));
  std::thread::id after = std::this_thread::get_id();
  std::printf("%d\n", (int)(after == me));
  return 0;
}
