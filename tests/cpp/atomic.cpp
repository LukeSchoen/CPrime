// <atomic> - `memory_order`, `atomic_flag` and `atomic<T>`.  Every operation
// the header promises is exercised once and every result is printed, so the run
// is a fixed sequence of lines under both compilers.  The operations are read,
// write, read-modify-write (the four increments and decrements), exchange,
// compare-exchange both ways, the assignment and the conversion operator, plus
// the atomic typedefs and the `ATOMIC_FLAG_INIT` flag.
#include <atomic>
#include <cstdint>
#include <cstdio>

struct AtomicRecord {
  int first;
  int second;
  char tail;
};

int main() {
  std::atomic<int> n(0);
  n.store(5, std::memory_order_release);
  printf("load %d\n", n.load(std::memory_order_acquire));

  int old_add = n.fetch_add(3);
  printf("fetch_add %d now %d\n", old_add, n.load());

  int old_sub = n.fetch_sub(1);
  printf("fetch_sub %d now %d\n", old_sub, n.load());

  int old_xchg = n.exchange(42);
  printf("exchange %d now %d\n", old_xchg, n.load());

  int expect = 42;
  int cas_hit = n.compare_exchange_strong(expect, 7) ? 1 : 0;
  printf("cas_hit %d expect %d now %d\n", cas_hit, expect, n.load());

  expect = 99;
  int cas_miss = n.compare_exchange_strong(expect, 1) ? 1 : 0;
  printf("cas_miss %d expect %d now %d\n", cas_miss, expect, n.load());

  n = 10;
  printf("assign %d\n", n.load());

  int post_inc = n++;
  printf("post_inc %d now %d\n", post_inc, n.load());
  int pre_inc = ++n;
  printf("pre_inc %d now %d\n", pre_inc, n.load());
  int post_dec = n--;
  printf("post_dec %d now %d\n", post_dec, n.load());
  int pre_dec = --n;
  printf("pre_dec %d now %d\n", pre_dec, n.load());

  int converted = n;                  // the conversion operator
  printf("convert %d\n", converted);

  std::atomic<unsigned char> byte(2);
  int byte_post = byte++;
  printf("byte %d now %d\n", byte_post, byte.load());

  std::atomic<unsigned long long> wide(0x123456789abcdef0ull);
  unsigned long long wide_old = wide++;
  printf("wide %llx now %llx\n", wide_old, wide.load());

  std::atomic_flag flag = ATOMIC_FLAG_INIT;
  int flag1 = flag.test_and_set() ? 1 : 0;
  int flag2 = flag.test_and_set() ? 1 : 0;
  printf("flag %d %d\n", flag1, flag2);
  flag.clear();
  int flag3 = flag.test_and_set() ? 1 : 0;
  printf("clear %d\n", flag3);

  std::atomic_long w2(4);
  printf("long %ld\n", (long)w2.load());
  std::atomic_size_t sz(2);
  printf("size %llu\n", (unsigned long long)sz.load());

  printf("order %d %d %d\n", (int)std::memory_order_relaxed,
         (int)std::memory_order_acquire, (int)std::memory_order_seq_cst);

  // C++17's primary atomic template applies to every trivially copyable type,
  // not only the 1/2/4/8-byte scalar builtin widths.  These checks print
  // nothing so the existing oracle output remains byte-for-byte stable.
  std::atomic<AtomicRecord> record;
  AtomicRecord first = {11, 12, 13};
  AtomicRecord second = {21, 22, 23};
  record.store(first);
  AtomicRecord observed = record.load();
  if (observed.first != 11 || observed.second != 12 || observed.tail != 13)
    return 1;
  AtomicRecord previous = record.exchange(second);
  if (previous.first != 11 || previous.tail != 13) return 2;
  AtomicRecord expected_record = first;
  if (record.compare_exchange_strong(expected_record, first)) return 3;
  if (expected_record.first != 21 || expected_record.tail != 23) return 4;
  expected_record = second;
  if (!record.compare_exchange_strong(expected_record, first)) return 5;
  observed = record.load();
  if (observed.first != 11 || observed.tail != 13) return 6;
  if (record.is_lock_free()) return 7;

  std::atomic<int> free_functions(0);
  if (!std::atomic_is_lock_free(&free_functions)) return 8;
  std::atomic_store_explicit(&free_functions, 9, std::memory_order_release);
  if (std::atomic_load_explicit(&free_functions, std::memory_order_acquire) != 9)
    return 9;
  std::atomic_thread_fence(std::memory_order_seq_cst);
  return 0;
}
