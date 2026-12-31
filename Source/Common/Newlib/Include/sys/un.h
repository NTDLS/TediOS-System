/*
    For code that names it. There are no sockets with a path, only socketpair().
*/
#ifndef _TIGHTOS_SYS_UN_H_
#define _TIGHTOS_SYS_UN_H_

#include <sys/socket.h>

#ifdef __cplusplus
extern "C" {
#endif

struct sockaddr_un {
	sa_family_t sun_family;
	char sun_path[108];
};

#ifdef __cplusplus
}
#endif

#endif
