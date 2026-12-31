/*
    Options of TCP. The system chooses all of these itself, setsockopt() accepts them.
*/
#ifndef _TIGHTOS_NETINET_TCP_H_
#define _TIGHTOS_NETINET_TCP_H_


#ifdef __cplusplus
extern "C" {
#endif

#define TCP_NODELAY		1
#define TCP_MAXSEG		2
#define TCP_KEEPIDLE	4
#define TCP_KEEPINTVL	5
#define TCP_KEEPCNT		6

#ifdef __cplusplus
}
#endif

#endif
