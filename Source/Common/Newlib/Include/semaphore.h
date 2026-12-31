/*
    Semaphores between the threads of one process. There are none with a name, or between processes. See Pthreads.cpp.
*/
#ifndef _TIGHTOS_SEMAPHORE_H_
#define _TIGHTOS_SEMAPHORE_H_

#include <pthread.h>
#include <time.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
	pthread_mutex_t mutex;
	pthread_cond_t raised;
	unsigned int value;
} sem_t;

#define SEM_VALUE_MAX	0x7FFFFFFF

int sem_init(sem_t *__semaphore, int __shared, unsigned int __value);
int sem_destroy(sem_t *__semaphore);
int sem_wait(sem_t *__semaphore);
int sem_trywait(sem_t *__semaphore);
int sem_timedwait(sem_t *__semaphore, const struct timespec *__until);	/* A time of CLOCK_REALTIME. */
int sem_post(sem_t *__semaphore);
int sem_getvalue(sem_t *__semaphore, int *__value);

#ifdef __cplusplus
}
#endif

#endif
