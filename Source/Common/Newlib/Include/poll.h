/*
    Waits for several files at once. See Sockets.cpp.
*/
#ifndef _TIGHTOS_POLL_H_
#define _TIGHTOS_POLL_H_


#ifdef __cplusplus
extern "C" {
#endif

typedef unsigned int nfds_t;

struct pollfd {
	int fd;
	short events;
	short revents;
};

#define POLLIN		0x001
#define POLLPRI		0x002
#define POLLOUT		0x004
#define POLLERR		0x008
#define POLLHUP		0x010
#define POLLNVAL	0x020
#define POLLRDNORM	0x040
#define POLLRDBAND	0x080
#define POLLWRNORM	0x100
#define POLLWRBAND	0x200

int poll(struct pollfd *__files, nfds_t __count, int __milliseconds);

#ifdef __cplusplus
}
#endif

#endif
