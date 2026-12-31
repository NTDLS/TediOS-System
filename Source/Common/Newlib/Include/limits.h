/*
    <limits.h> of Newlib, and what it leaves to the file of GCC: the limits of long long, which that one only defines for C.
*/
#ifndef _TIGHTOS_LIMITS_H_
#define _TIGHTOS_LIMITS_H_

#include_next <limits.h>

#if defined(__cplusplus) && __cplusplus >= 201103L && !defined(LLONG_MAX)
#define LLONG_MAX	__LONG_LONG_MAX__
#define LLONG_MIN	(-LLONG_MAX - 1)
#define ULLONG_MAX	(LLONG_MAX * 2ULL + 1)
#endif

#endif
