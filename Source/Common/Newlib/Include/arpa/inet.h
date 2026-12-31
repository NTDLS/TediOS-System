/*
    Addresses as text.
*/
#ifndef _TIGHTOS_ARPA_INET_H_
#define _TIGHTOS_ARPA_INET_H_

#include <netinet/in.h>

#ifdef __cplusplus
extern "C" {
#endif

in_addr_t inet_addr(const char *__text);
int inet_aton(const char *__text, struct in_addr *__address);
char *inet_ntoa(struct in_addr __address);
int inet_pton(int __family, const char *__text, void *__address);
const char *inet_ntop(int __family, const void *__address, char *__text, socklen_t __size);

#ifdef __cplusplus
}
#endif

#endif
