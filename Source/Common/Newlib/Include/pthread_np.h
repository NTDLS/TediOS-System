/*
    What TightOS has for threads beyond POSIX: stopping another thread and reading its registers, for a garbage collector. A thread that is stopped
    can hold a lock, also that of the heap: do not allocate or print until it goes on. See SuspendThread() in Application/API/Threads.h.
*/
#ifndef _TIGHTOS_PTHREAD_NP_H_
#define _TIGHTOS_PTHREAD_NP_H_

#include <pthread.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct pthread_registers_np {
	uint64_t general[16];	/* rax, rdx, rcx, rbx, rsi, rdi, rbp, rsp, r8 to r15. */
	uint64_t address;		/* rip */
};

int pthread_getattr_np(pthread_t __id, pthread_attr_t *__attributes);	/* The stack of the calling thread. ENOTSUP for others. */
int pthread_suspend_np(pthread_t __id);	/* ESRCH if it can not be stopped. Twice needs twice pthread_resume_np(). */
int pthread_resume_np(pthread_t __id);
int pthread_getregisters_np(pthread_t __id, struct pthread_registers_np *__registers);	/* Of a stopped thread. */

#ifdef __cplusplus
}
#endif

#endif
