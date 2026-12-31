/*
    regex.h of newlib uses off_t, but leaves it to the application to include sys/types.h before it.
*/
#ifndef _TIGHTOS_REGEX_H_
#define _TIGHTOS_REGEX_H_

#include <sys/types.h>
#include_next <regex.h>

#endif
