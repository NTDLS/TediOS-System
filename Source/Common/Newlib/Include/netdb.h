/*
    Names of systems and services. IPv4 only.
*/
#ifndef _TIGHTOS_NETDB_H_
#define _TIGHTOS_NETDB_H_

#include <netinet/in.h>

#ifdef __cplusplus
extern "C" {
#endif

struct addrinfo {
	int ai_flags;
	int ai_family;
	int ai_socktype;
	int ai_protocol;
	socklen_t ai_addrlen;
	struct sockaddr *ai_addr;
	char *ai_canonname;
	struct addrinfo *ai_next;
};

struct hostent {
	char *h_name;
	char **h_aliases;
	int h_addrtype;
	int h_length;
	char **h_addr_list;
};
#define h_addr h_addr_list[0]

struct servent {
	char *s_name;
	char **s_aliases;
	int s_port;
	char *s_proto;
};

#define AI_PASSIVE		0x01
#define AI_CANONNAME	0x02
#define AI_NUMERICHOST	0x04
#define AI_V4MAPPED		0x08
#define AI_ALL			0x10
#define AI_ADDRCONFIG	0x20
#define AI_NUMERICSERV	0x400

#define NI_NUMERICHOST	0x01
#define NI_NUMERICSERV	0x02
#define NI_NOFQDN		0x04
#define NI_NAMEREQD		0x08
#define NI_DGRAM		0x10
#define NI_MAXHOST		1025
#define NI_MAXSERV		32

#define EAI_BADFLAGS	-1
#define EAI_NONAME		-2
#define EAI_AGAIN		-3
#define EAI_FAIL		-4
#define EAI_FAMILY		-6
#define EAI_SOCKTYPE	-7
#define EAI_SERVICE		-8
#define EAI_MEMORY		-10
#define EAI_SYSTEM		-11
#define EAI_OVERFLOW	-12

#define HOST_NOT_FOUND	1
#define TRY_AGAIN		2
#define NO_RECOVERY		3
#define NO_DATA			4
extern int h_errno;

int getaddrinfo(const char *__node, const char *__service, const struct addrinfo *__hints, struct addrinfo **__result);
void freeaddrinfo(struct addrinfo *__list);
int getnameinfo(const struct sockaddr *__address, socklen_t __length, char *__host, socklen_t __hostsize, char *__service,
	socklen_t __servicesize, int __flags);
const char *gai_strerror(int __error);
struct hostent *gethostbyname(const char *__name);
struct servent *getservbyname(const char *__name, const char *__protocol);

#ifdef __cplusplus
}
#endif

#endif
