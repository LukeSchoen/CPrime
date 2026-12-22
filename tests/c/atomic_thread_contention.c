#include <stdatomic.h>
#include <windows.h>

enum { worker_count = 2, iterations = 2000 };
static unsigned int count;
static atomic_flag guard = ATOMIC_FLAG_INIT;
static int protected_count;

static DWORD WINAPI worker(void* unused) {
  int i;
  (void)unused;
  for (i = 0; i < iterations; ++i) {
    __atomic_fetch_add(&count, 1, __ATOMIC_RELAXED);
    while (atomic_flag_test_and_set_explicit(&guard, memory_order_acquire)) {}
    ++protected_count;
    atomic_flag_clear_explicit(&guard, memory_order_release);
  }
  return 0;
}

int main(void) {
  HANDLE workers[worker_count];
  int i;
  for (i = 0; i < worker_count; ++i) {
    workers[i] = CreateThread(0, 0, worker, 0, 0, 0);
    if (!workers[i]) return 1;
  }
  for (i = 0; i < worker_count; ++i) {
    if (WaitForSingleObject(workers[i], 10000) != WAIT_OBJECT_0) return 2;
    CloseHandle(workers[i]);
  }
  if (count != (unsigned int)(worker_count * iterations)) return 3;
  if (protected_count != (int)count) return 4;
  return 0;
}
