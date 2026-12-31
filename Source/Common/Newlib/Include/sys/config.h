/*
    sys/config.h of newlib, after our settings. It gives those that are missing another value.
*/
#ifndef _TIGHTOS_SYS_CONFIG_H_
#define _TIGHTOS_SYS_CONFIG_H_

#include <newlib.h>

/* For select(): as many as there are file numbers, see syslimits.h. */
#ifndef FD_SETSIZE
#define FD_SETSIZE 256
#endif
#include_next <sys/config.h>

#endif
