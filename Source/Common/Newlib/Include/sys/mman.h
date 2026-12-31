/*
    Memory and files as memory. Without a file (MAP_ANONYMOUS), mmap() reserves and commits memory of its own, see Memory.h, and can change it a page at a
    time. With a file it reads the whole part of it at once, and munmap() writes it if it is shared and can be written. See Unix.cpp.
*/
#ifndef _TIGHTOS_SYS_MMAN_H_
#define _TIGHTOS_SYS_MMAN_H_

#include <sys/types.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PROT_NONE		0
#define PROT_READ		1
#define PROT_WRITE		2
#define PROT_EXEC		4

#define MAP_FILE		0
#define MAP_SHARED		1
#define MAP_PRIVATE		2
#define MAP_FIXED		0x10	/* Only with MAP_ANONYMOUS. */
#define MAP_ANONYMOUS	0x20
#define MAP_ANON		MAP_ANONYMOUS
#define MAP_FAILED		((void *)-1)

#define MS_ASYNC		1
#define MS_SYNC			2
#define MS_INVALIDATE	4

#define POSIX_MADV_NORMAL		0
#define POSIX_MADV_RANDOM		1
#define POSIX_MADV_SEQUENTIAL	2
#define POSIX_MADV_WILLNEED		3
#define POSIX_MADV_DONTNEED		4

void *mmap(void *__address, size_t __size, int __protection, int __flags, int __file, off_t __position);
int munmap(void *__address, size_t __size);
int msync(void *__address, size_t __size, int __flags);
int mprotect(void *__address, size_t __size, int __protection);
int posix_madvise(void *__address, size_t __size, int __advice);

#ifdef __cplusplus
}
#endif

#endif
