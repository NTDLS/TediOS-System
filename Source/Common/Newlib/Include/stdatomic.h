////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TIGHTOS_STDATOMIC_H_
#define _TIGHTOS_STDATOMIC_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Atomics of C11. The header of newlib expects a compiler that has none of its own for _Atomic, so for GCC and C these are here: the built-in functions
        of GCC. C++ and other compilers get that of newlib.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#if defined(__cplusplus) || !defined(__GNUC__) || defined(__TINYC__)
#include_next <stdatomic.h>
#else

#include <stdbool.h>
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

#define ATOMIC_BOOL_LOCK_FREE		__GCC_ATOMIC_BOOL_LOCK_FREE
#define ATOMIC_CHAR_LOCK_FREE		__GCC_ATOMIC_CHAR_LOCK_FREE
#define ATOMIC_CHAR16_T_LOCK_FREE	__GCC_ATOMIC_CHAR16_T_LOCK_FREE
#define ATOMIC_CHAR32_T_LOCK_FREE	__GCC_ATOMIC_CHAR32_T_LOCK_FREE
#define ATOMIC_WCHAR_T_LOCK_FREE	__GCC_ATOMIC_WCHAR_T_LOCK_FREE
#define ATOMIC_SHORT_LOCK_FREE		__GCC_ATOMIC_SHORT_LOCK_FREE
#define ATOMIC_INT_LOCK_FREE		__GCC_ATOMIC_INT_LOCK_FREE
#define ATOMIC_LONG_LOCK_FREE		__GCC_ATOMIC_LONG_LOCK_FREE
#define ATOMIC_LLONG_LOCK_FREE		__GCC_ATOMIC_LLONG_LOCK_FREE
#define ATOMIC_POINTER_LOCK_FREE	__GCC_ATOMIC_POINTER_LOCK_FREE

typedef _Atomic _Bool				atomic_bool;
typedef _Atomic char				atomic_char;
typedef _Atomic signed char			atomic_schar;
typedef _Atomic unsigned char		atomic_uchar;
typedef _Atomic short				atomic_short;
typedef _Atomic unsigned short		atomic_ushort;
typedef _Atomic int					atomic_int;
typedef _Atomic unsigned int		atomic_uint;
typedef _Atomic long				atomic_long;
typedef _Atomic unsigned long		atomic_ulong;
typedef _Atomic long long			atomic_llong;
typedef _Atomic unsigned long long	atomic_ullong;
typedef _Atomic __CHAR16_TYPE__		atomic_char16_t;
typedef _Atomic __CHAR32_TYPE__		atomic_char32_t;
typedef _Atomic __WCHAR_TYPE__		atomic_wchar_t;
typedef _Atomic int_least8_t		atomic_int_least8_t;
typedef _Atomic uint_least8_t		atomic_uint_least8_t;
typedef _Atomic int_least16_t		atomic_int_least16_t;
typedef _Atomic uint_least16_t		atomic_uint_least16_t;
typedef _Atomic int_least32_t		atomic_int_least32_t;
typedef _Atomic uint_least32_t		atomic_uint_least32_t;
typedef _Atomic int_least64_t		atomic_int_least64_t;
typedef _Atomic uint_least64_t		atomic_uint_least64_t;
typedef _Atomic intptr_t			atomic_intptr_t;
typedef _Atomic uintptr_t			atomic_uintptr_t;
typedef _Atomic size_t				atomic_size_t;
typedef _Atomic ptrdiff_t			atomic_ptrdiff_t;
typedef _Atomic intmax_t			atomic_intmax_t;
typedef _Atomic uintmax_t			atomic_uintmax_t;

#define ATOMIC_VAR_INIT(value)		(value)
#define atomic_init(object, value)	atomic_store_explicit(object, value, memory_order_relaxed)
#define kill_dependency(value)		__extension__({ __auto_type _value = (value); _value; })
#define atomic_thread_fence(order)	__atomic_thread_fence(order)
#define atomic_signal_fence(order)	__atomic_signal_fence(order)
#define atomic_is_lock_free(object)	__atomic_is_lock_free(sizeof(*(object)), (object))

#define atomic_store_explicit(object, value, order) \
	__extension__({ __auto_type _object = (object); __typeof__((void)0, *_object) _value = (value); __atomic_store(_object, &_value, (order)); })
#define atomic_load_explicit(object, order) \
	__extension__({ __auto_type _object = (object); __typeof__((void)0, *_object) _result; __atomic_load(_object, &_result, (order)); _result; })
#define atomic_exchange_explicit(object, value, order) \
	__extension__({ __auto_type _object = (object); __typeof__((void)0, *_object) _value = (value); __typeof__((void)0, *_object) _result; \
		__atomic_exchange(_object, &_value, &_result, (order)); _result; })
#define atomic_compare_exchange_strong_explicit(object, expected, desired, success, failure) \
	__extension__({ __auto_type _object = (object); __typeof__((void)0, *_object) _value = (desired); \
		__atomic_compare_exchange(_object, (expected), &_value, 0, (success), (failure)); })
#define atomic_compare_exchange_weak_explicit(object, expected, desired, success, failure) \
	__extension__({ __auto_type _object = (object); __typeof__((void)0, *_object) _value = (desired); \
		__atomic_compare_exchange(_object, (expected), &_value, 1, (success), (failure)); })
#define atomic_fetch_add_explicit(object, value, order)	__atomic_fetch_add(object, value, order)
#define atomic_fetch_sub_explicit(object, value, order)	__atomic_fetch_sub(object, value, order)
#define atomic_fetch_or_explicit(object, value, order)	__atomic_fetch_or(object, value, order)
#define atomic_fetch_xor_explicit(object, value, order)	__atomic_fetch_xor(object, value, order)
#define atomic_fetch_and_explicit(object, value, order)	__atomic_fetch_and(object, value, order)

#define atomic_store(object, value)			atomic_store_explicit(object, value, memory_order_seq_cst)
#define atomic_load(object)					atomic_load_explicit(object, memory_order_seq_cst)
#define atomic_exchange(object, value)		atomic_exchange_explicit(object, value, memory_order_seq_cst)
#define atomic_compare_exchange_strong(object, expected, desired) \
	atomic_compare_exchange_strong_explicit(object, expected, desired, memory_order_seq_cst, memory_order_seq_cst)
#define atomic_compare_exchange_weak(object, expected, desired) \
	atomic_compare_exchange_weak_explicit(object, expected, desired, memory_order_seq_cst, memory_order_seq_cst)
#define atomic_fetch_add(object, value)		atomic_fetch_add_explicit(object, value, memory_order_seq_cst)
#define atomic_fetch_sub(object, value)		atomic_fetch_sub_explicit(object, value, memory_order_seq_cst)
#define atomic_fetch_or(object, value)		atomic_fetch_or_explicit(object, value, memory_order_seq_cst)
#define atomic_fetch_xor(object, value)		atomic_fetch_xor_explicit(object, value, memory_order_seq_cst)
#define atomic_fetch_and(object, value)		atomic_fetch_and_explicit(object, value, memory_order_seq_cst)

typedef struct {
	atomic_bool bSet;
} atomic_flag;

#define ATOMIC_FLAG_INIT	{ 0 }
#define atomic_flag_test_and_set(flag)					__atomic_test_and_set(&(flag)->bSet, __ATOMIC_SEQ_CST)
#define atomic_flag_test_and_set_explicit(flag, order)	__atomic_test_and_set(&(flag)->bSet, (order))
#define atomic_flag_clear(flag)							__atomic_clear(&(flag)->bSet, __ATOMIC_SEQ_CST)
#define atomic_flag_clear_explicit(flag, order)			__atomic_clear(&(flag)->bSet, (order))

#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
