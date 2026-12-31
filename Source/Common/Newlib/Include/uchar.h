/*
    The characters of UTF-16 and UTF-32 of C11. The other text is UTF-8, with "C.UTF-8" as locale. See Unicode.cpp.
*/
#ifndef _TIGHTOS_UCHAR_H_
#define _TIGHTOS_UCHAR_H_

#include <stddef.h>
#include <stdint.h>
#include <wchar.h>

#if !defined(__cplusplus) || __cplusplus < 201103L	/* Newer C++ has them built in. */
typedef uint_least16_t char16_t;
typedef uint_least32_t char32_t;
#endif

#ifdef __cplusplus
extern "C" {
#endif

size_t mbrtoc16(char16_t *__out, const char *__text, size_t __bytes, mbstate_t *__state);
size_t c16rtomb(char *__out, char16_t __character, mbstate_t *__state);
size_t mbrtoc32(char32_t *__out, const char *__text, size_t __bytes, mbstate_t *__state);
size_t c32rtomb(char *__out, char32_t __character, mbstate_t *__state);

#ifdef __cplusplus
}
#endif

#endif
