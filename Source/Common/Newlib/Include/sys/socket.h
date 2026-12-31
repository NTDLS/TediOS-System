/*
    Sockets: TCP and UDP over IPv4, and pairs of connected sockets in one process. TightOS has no IPv6: socket() fails with EAFNOSUPPORT.
    See Sockets.cpp.
*/
#ifndef _TIGHTOS_SYS_SOCKET_H_
#define _TIGHTOS_SYS_SOCKET_H_

#include <sys/types.h>
#include <sys/uio.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef unsigned short sa_family_t;
#ifndef _SOCKLEN_T_DECLARED
#define _SOCKLEN_T_DECLARED
typedef unsigned int socklen_t;
#endif

struct sockaddr {
	sa_family_t sa_family;
	char sa_data[14];
};

struct sockaddr_storage {
	sa_family_t ss_family;
	char __pad[6];
	long long __align;
	char __rest[112];
};

struct linger {
	int l_onoff;
	int l_linger;
};

struct msghdr {
	void *msg_name;
	socklen_t msg_namelen;
	struct iovec *msg_iov;
	int msg_iovlen;
	void *msg_control;
	socklen_t msg_controllen;
	int msg_flags;
};

#define AF_UNSPEC		0
#define AF_UNIX			1	/* Only for socketpair(). */
#define AF_LOCAL		AF_UNIX
#define AF_INET			2
#define AF_INET6		10
#define PF_UNSPEC		AF_UNSPEC
#define PF_UNIX			AF_UNIX
#define PF_LOCAL		AF_UNIX
#define PF_INET			AF_INET
#define PF_INET6		AF_INET6

#define SOCK_STREAM		1
#define SOCK_DGRAM		2
#define SOCK_NONBLOCK	0x4000	/* With the type, like O_NONBLOCK. */
#define SOCK_CLOEXEC	0x40000

#define SOL_SOCKET		1

#define SO_REUSEADDR	2
#define SO_TYPE			3
#define SO_ERROR		4
#define SO_DONTROUTE	5
#define SO_BROADCAST	6
#define SO_SNDBUF		7
#define SO_RCVBUF		8
#define SO_KEEPALIVE	9
#define SO_OOBINLINE	10
#define SO_LINGER		13
#define SO_REUSEPORT	15
#define SO_RCVTIMEO		20
#define SO_SNDTIMEO		21
#define SO_ACCEPTCONN	30

#define MSG_PEEK		0x02
#define MSG_CTRUNC		0x08
#define MSG_TRUNC		0x20
#define MSG_DONTWAIT	0x40
#define MSG_EOR			0x80
#define MSG_WAITALL		0x100
#define MSG_NOSIGNAL	0x4000	/* There is never a signal: it is EPIPE. */

#define SHUT_RD			0
#define SHUT_WR			1
#define SHUT_RDWR		2

#define SOMAXCONN		16

int socket(int __family, int __type, int __protocol);
int socketpair(int __family, int __type, int __protocol, int __files[2]);
int bind(int __file, const struct sockaddr *__address, socklen_t __length);
int listen(int __file, int __backlog);
int accept(int __file, struct sockaddr *__address, socklen_t *__length);
int accept4(int __file, struct sockaddr *__address, socklen_t *__length, int __flags);
int connect(int __file, const struct sockaddr *__address, socklen_t __length);
int shutdown(int __file, int __how);
ssize_t send(int __file, const void *__data, size_t __bytes, int __flags);
ssize_t recv(int __file, void *__data, size_t __bytes, int __flags);
ssize_t sendto(int __file, const void *__data, size_t __bytes, int __flags, const struct sockaddr *__address, socklen_t __length);
ssize_t recvfrom(int __file, void *__data, size_t __bytes, int __flags, struct sockaddr *__address, socklen_t *__length);
ssize_t sendmsg(int __file, const struct msghdr *__message, int __flags);
ssize_t recvmsg(int __file, struct msghdr *__message, int __flags);
int getsockopt(int __file, int __level, int __name, void *__value, socklen_t *__length);
int setsockopt(int __file, int __level, int __name, const void *__value, socklen_t __length);
int getsockname(int __file, struct sockaddr *__address, socklen_t *__length);
int getpeername(int __file, struct sockaddr *__address, socklen_t *__length);

#ifdef __cplusplus
}
#endif

#endif
