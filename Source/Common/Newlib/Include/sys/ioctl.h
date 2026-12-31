/*
    ioctl(), for the size of the console and for sockets. See Unix.cpp.
*/
#ifndef _TIGHTOS_SYS_IOCTL_H_
#define _TIGHTOS_SYS_IOCTL_H_

#ifdef __cplusplus
extern "C" {
#endif

#define TIOCGWINSZ	0x5413
#define FIONREAD	0x541B	/* int *: the bytes of a socket that can be read at once, without waiting. */
#define FIONBIO		0x5421	/* int *: not 0 is O_NONBLOCK. */

/* The numbers of requests, as of Linux, for code that makes its own. */
#define _IOC(__dir, __type, __number, __size)	(((unsigned long)(__dir) << 30) | ((unsigned long)(__size) << 16) | ((unsigned long)(__type) << 8) | (unsigned long)(__number))
#define _IO(__type, __number)			_IOC(0, __type, __number, 0)
#define _IOR(__type, __number, __argument)	_IOC(2, __type, __number, sizeof(__argument))
#define _IOW(__type, __number, __argument)	_IOC(1, __type, __number, sizeof(__argument))
#define _IOWR(__type, __number, __argument)	_IOC(3, __type, __number, sizeof(__argument))

struct winsize {
	unsigned short ws_row;
	unsigned short ws_col;
	unsigned short ws_xpixel;
	unsigned short ws_ypixel;
};

int ioctl(int __file, unsigned long __request, ...);

#ifdef __cplusplus
}
#endif

#endif
