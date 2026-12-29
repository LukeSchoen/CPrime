// cprime's <stdatomic.h> - the C11 spelling of the scalar atomic surface.  The
// operations lower to the compiler's __atomic_* builtins, not to a private
// runtime: a 1/2/4/8-byte object is changed by x86's atomic instructions.
#ifndef CPRIME_STDATOMIC_H
#define CPRIME_STDATOMIC_H

#define __ATOMIC_RELAXED 0
#define __ATOMIC_CONSUME 1
#define __ATOMIC_ACQUIRE 2
#define __ATOMIC_RELEASE 3
#define __ATOMIC_ACQ_REL 4
#define __ATOMIC_SEQ_CST 5

#ifdef __cplusplus

#include <atomic>

using std::memory_order;
using std::memory_order_relaxed;
using std::memory_order_consume;
using std::memory_order_acquire;
using std::memory_order_release;
using std::memory_order_acq_rel;
using std::memory_order_seq_cst;
using std::atomic_flag;
using std::atomic_bool;
using std::atomic_char;
using std::atomic_schar;
using std::atomic_uchar;
using std::atomic_short;
using std::atomic_ushort;
using std::atomic_int;
using std::atomic_uint;
using std::atomic_long;
using std::atomic_ulong;
using std::atomic_llong;
using std::atomic_ullong;
using std::atomic_char16_t;
using std::atomic_char32_t;
using std::atomic_wchar_t;
using std::atomic_int_least8_t;
using std::atomic_uint_least8_t;
using std::atomic_int_least16_t;
using std::atomic_uint_least16_t;
using std::atomic_int_least32_t;
using std::atomic_uint_least32_t;
using std::atomic_int_least64_t;
using std::atomic_uint_least64_t;
using std::atomic_int_fast8_t;
using std::atomic_uint_fast8_t;
using std::atomic_int_fast16_t;
using std::atomic_uint_fast16_t;
using std::atomic_int_fast32_t;
using std::atomic_uint_fast32_t;
using std::atomic_int_fast64_t;
using std::atomic_uint_fast64_t;
using std::atomic_intptr_t;
using std::atomic_uintptr_t;
using std::atomic_size_t;
using std::atomic_ptrdiff_t;
using std::atomic_intmax_t;
using std::atomic_uintmax_t;
using std::atomic_flag_test_and_set;
using std::atomic_flag_test_and_set_explicit;
using std::atomic_flag_clear;
using std::atomic_flag_clear_explicit;
using std::atomic_thread_fence;
using std::atomic_signal_fence;

#else

#include <stddef.h>
#include <stdint.h>

typedef enum {
  memory_order_relaxed = __ATOMIC_RELAXED,
  memory_order_consume = __ATOMIC_CONSUME,
  memory_order_acquire = __ATOMIC_ACQUIRE,
  memory_order_release = __ATOMIC_RELEASE,
  memory_order_acq_rel = __ATOMIC_ACQ_REL,
  memory_order_seq_cst = __ATOMIC_SEQ_CST
} memory_order;

typedef char atomic_bool;
typedef char atomic_char;
typedef signed char atomic_schar;
typedef unsigned char atomic_uchar;
typedef short atomic_short;
typedef unsigned short atomic_ushort;
typedef int atomic_int;
typedef unsigned int atomic_uint;
typedef long atomic_long;
typedef unsigned long atomic_ulong;
typedef long long atomic_llong;
typedef unsigned long long atomic_ullong;
typedef uint_least16_t atomic_char16_t;
typedef uint_least32_t atomic_char32_t;
typedef wchar_t atomic_wchar_t;
typedef int_least8_t atomic_int_least8_t;
typedef uint_least8_t atomic_uint_least8_t;
typedef int_least16_t atomic_int_least16_t;
typedef uint_least16_t atomic_uint_least16_t;
typedef int_least32_t atomic_int_least32_t;
typedef uint_least32_t atomic_uint_least32_t;
typedef int_least64_t atomic_int_least64_t;
typedef uint_least64_t atomic_uint_least64_t;
typedef int_fast8_t atomic_int_fast8_t;
typedef uint_fast8_t atomic_uint_fast8_t;
typedef int_fast16_t atomic_int_fast16_t;
typedef uint_fast16_t atomic_uint_fast16_t;
typedef int_fast32_t atomic_int_fast32_t;
typedef uint_fast32_t atomic_uint_fast32_t;
typedef int_fast64_t atomic_int_fast64_t;
typedef uint_fast64_t atomic_uint_fast64_t;
typedef intptr_t atomic_intptr_t;
typedef uintptr_t atomic_uintptr_t;
typedef size_t atomic_size_t;
typedef ptrdiff_t atomic_ptrdiff_t;
typedef intmax_t atomic_intmax_t;
typedef uintmax_t atomic_uintmax_t;

typedef struct {
  atomic_bool value;
} atomic_flag;

#define ATOMIC_FLAG_INIT {0}

#define atomic_flag_test_and_set(object) \
  (__atomic_exchange_n(&(object)->value, 1, __ATOMIC_SEQ_CST) != 0)
#define atomic_flag_test_and_set_explicit(object, order) \
  (__atomic_exchange_n(&(object)->value, 1, (order)) != 0)
#define atomic_flag_clear(object) \
  __atomic_store_n(&(object)->value, 0, __ATOMIC_SEQ_CST)
#define atomic_flag_clear_explicit(object, order) \
  __atomic_store_n(&(object)->value, 0, (order))

#endif

#define ATOMIC_VAR_INIT(value) (value)

#ifdef __cplusplus

#define atomic_init(object, desired) \
  ((object)->store((desired), memory_order_relaxed))
#define atomic_load_explicit(object, order) \
  ((object)->load(order))
#define atomic_load(object) \
  ((object)->load())
#define atomic_store_explicit(object, desired, order) \
  ((object)->store((desired), (order)))
#define atomic_store(object, desired) \
  ((object)->store((desired)))
#define atomic_exchange_explicit(object, desired, order) \
  ((object)->exchange((desired), (order)))
#define atomic_exchange(object, desired) \
  ((object)->exchange((desired)))
#define atomic_compare_exchange_weak_explicit(object, expected, desired, success, failure) \
  ((object)->compare_exchange_weak(*(expected), (desired), (success), (failure)))
#define atomic_compare_exchange_strong_explicit(object, expected, desired, success, failure) \
  ((object)->compare_exchange_strong(*(expected), (desired), (success), (failure)))
#define atomic_compare_exchange_weak(object, expected, desired) \
  ((object)->compare_exchange_weak(*(expected), (desired)))
#define atomic_compare_exchange_strong(object, expected, desired) \
  ((object)->compare_exchange_strong(*(expected), (desired)))
#define atomic_fetch_add(object, operand) \
  ((object)->fetch_add((operand)))
#define atomic_fetch_add_explicit(object, operand, order) \
  ((object)->fetch_add((operand), (order)))
#define atomic_fetch_sub(object, operand) \
  ((object)->fetch_sub((operand)))
#define atomic_fetch_sub_explicit(object, operand, order) \
  ((object)->fetch_sub((operand), (order)))
#define atomic_fetch_or(object, operand) \
  __atomic_fetch_or((object), (operand), __ATOMIC_SEQ_CST)
#define atomic_fetch_or_explicit(object, operand, order) \
  __atomic_fetch_or((object), (operand), (order))
#define atomic_fetch_xor(object, operand) \
  __atomic_fetch_xor((object), (operand), __ATOMIC_SEQ_CST)
#define atomic_fetch_xor_explicit(object, operand, order) \
  __atomic_fetch_xor((object), (operand), (order))
#define atomic_fetch_and(object, operand) \
  __atomic_fetch_and((object), (operand), __ATOMIC_SEQ_CST)
#define atomic_fetch_and_explicit(object, operand, order) \
  __atomic_fetch_and((object), (operand), (order))

#else

#define atomic_init(object, desired) \
  __atomic_store_n((object), (desired), __ATOMIC_RELAXED)
#define atomic_load_explicit(object, order) \
  __atomic_load_n((object), (order))
#define atomic_load(object) \
  __atomic_load_n((object), __ATOMIC_SEQ_CST)
#define atomic_store_explicit(object, desired, order) \
  __atomic_store_n((object), (desired), (order))
#define atomic_store(object, desired) \
  __atomic_store_n((object), (desired), __ATOMIC_SEQ_CST)
#define atomic_exchange_explicit(object, desired, order) \
  __atomic_exchange_n((object), (desired), (order))
#define atomic_exchange(object, desired) \
  __atomic_exchange_n((object), (desired), __ATOMIC_SEQ_CST)
#define atomic_compare_exchange_weak_explicit(object, expected, desired, success, failure) \
  __atomic_compare_exchange_n((object), (expected), (desired), 1, (success), (failure))
#define atomic_compare_exchange_strong_explicit(object, expected, desired, success, failure) \
  __atomic_compare_exchange_n((object), (expected), (desired), 0, (success), (failure))
#define atomic_compare_exchange_weak(object, expected, desired) \
  __atomic_compare_exchange_n((object), (expected), (desired), 1, \
                              __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)
#define atomic_compare_exchange_strong(object, expected, desired) \
  __atomic_compare_exchange_n((object), (expected), (desired), 0, \
                              __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)

#define atomic_fetch_add(object, operand) \
  __atomic_fetch_add((object), (operand), __ATOMIC_SEQ_CST)
#define atomic_fetch_add_explicit(object, operand, order) \
  __atomic_fetch_add((object), (operand), (order))
#define atomic_fetch_sub(object, operand) \
  __atomic_fetch_sub((object), (operand), __ATOMIC_SEQ_CST)
#define atomic_fetch_sub_explicit(object, operand, order) \
  __atomic_fetch_sub((object), (operand), (order))
#define atomic_fetch_or(object, operand) \
  __atomic_fetch_or((object), (operand), __ATOMIC_SEQ_CST)
#define atomic_fetch_or_explicit(object, operand, order) \
  __atomic_fetch_or((object), (operand), (order))
#define atomic_fetch_xor(object, operand) \
  __atomic_fetch_xor((object), (operand), __ATOMIC_SEQ_CST)
#define atomic_fetch_xor_explicit(object, operand, order) \
  __atomic_fetch_xor((object), (operand), (order))
#define atomic_fetch_and(object, operand) \
  __atomic_fetch_and((object), (operand), __ATOMIC_SEQ_CST)
#define atomic_fetch_and_explicit(object, operand, order) \
  __atomic_fetch_and((object), (operand), (order))

#endif

#define atomic_thread_fence(order) __atomic_thread_fence(order)
#define atomic_signal_fence(order) __atomic_signal_fence(order)
#define atomic_is_lock_free(object) \
  __atomic_is_lock_free(sizeof(*(object)), (object))

#endif
