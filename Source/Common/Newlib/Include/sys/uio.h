/*
    readv() and writev(). See Sockets.cpp.
*/
#ifndef _TIGHTOS_SYS_UIO_H_
#define _TIGHTOS_SYS_UIO_H_

#include <sys/types.h>

#ifdef __cplusplus
extern "C" {
#endif

struct iovec {
	void *iov_base;
	size_t iov_len;
};

#define IOV_MAX		1024

ssize_t readv(int __file, const struct iovec *__parts, int __count);
ssize_t writev(int __file, const struct iovec *__parts, int __count);

#ifdef __cplusplus
}
#endif

#endif
