// The C++17 shared result state beyond async: promise value, reference, void
// and broken-promise paths, repeated shared_future reads, and timed waiting.
#include <chrono>
#include <future>

int number;
struct Failure { int value; Failure(int value) : value(value) {} };
int seven() { return 7; }
int twice(int value) { return value * 2; }
int add(int a, int b) { return a + b; }
void store(int value) { number = value; }

int main() {
  std::promise<int> promised;
  std::future<int> promised_result = promised.get_future();
  promised.set_value(41);
  if (promised_result.get() != 41) return 1;

  std::promise<int> broken;
  std::future<int> broken_result = broken.get_future();
  {
    std::promise<int> abandoned = static_cast<std::promise<int>&&>(broken);
  }
  try {
    broken_result.get();
    return 2;
  } catch (const std::future_error& error) {
    if (error.code() != std::future_errc::broken_promise) return 3;
  }

  std::promise<void> void_promise;
  std::future<void> void_result = void_promise.get_future();
  void_promise.set_value();
  void_result.get();

  std::promise<int&> reference_promise;
  std::future<int&> reference_result = reference_promise.get_future();
  reference_promise.set_value(number);
  reference_result.get() = 47;
  if (number != 47) return 4;

  std::promise<int> failed;
  std::future<int> failed_result = failed.get_future();
  failed.set_exception(std::make_exception_ptr(Failure(61)));
  try {
    failed_result.get();
    return 12;
  } catch (const Failure& error) {
    if (error.value != 61) return 13;
  }

  std::shared_future<int> shared =
      std::async(std::launch::deferred, seven).share();
  if (shared.get() != 7 || shared.get() != 7) return 5;
  std::future_status state = shared.wait_for(std::chrono::milliseconds(1));
  if (state != std::future_status::ready) return 6;
  std::chrono::steady_clock::time_point deadline =
      std::chrono::steady_clock::now();
  if (shared.wait_until(deadline) != std::future_status::ready) return 11;

  std::packaged_task<int(int)> sum(twice);
  std::future<int> sum_result = sum.get_future();
  sum(8);
  if (sum_result.get() != 16) return 7;
  sum.reset();
  std::future<int> reset_result = sum.get_future();
  sum(5);
  if (reset_result.get() != 10) return 8;

  std::packaged_task<int(int, int)> add_task(add);
  std::future<int> add_result = add_task.get_future();
  add_task(4, 6);
  if (add_result.get() != 10) return 9;

  std::packaged_task<void(int)> store_task(store);
  std::future<void> store_result = store_task.get_future();
  store_task(53);
  store_result.get();
  if (number != 53) return 10;
  return 0;
}
