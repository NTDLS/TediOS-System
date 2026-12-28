////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Semaphores, UTF-16 and UTF-32, the CPU time of a thread, and what pthread_np.h has.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include <errno.h>
#include <locale.h>
#include <pthread.h>
#include <pthread_np.h>
#include <sched.h>
#include <semaphore.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <uchar.h>
#include <unistd.h>
#include "Tests.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static sem_t gGo;
static sem_t gDone;
static volatile unsigned long gCount;
static volatile int gbStop;

//The stack of a thread is around its variables. Then it counts until it is told to stop.
static void *CountThread(void *pParameter)
{
	pthread_attr_t Attributes;
	void *pLowest = NULL;
	size_t uBytes = 0;
	char cHere = 0;
	int bGood = pthread_getattr_np(pthread_self(), &Attributes) == 0 && pthread_attr_getstack(&Attributes, &pLowest, &uBytes) == 0;
	bGood = bGood && &cHere > (char *)pLowest && &cHere < (char *)pLowest + uBytes;
	sem_wait(&gGo);
	while(!gbStop)
	{
		gCount++;
	}
	sem_post(&gDone);
	return bGood ? pParameter : NULL;
}

static void TestSemaphores(void)
{
	sem_t Semaphore;
	int iValue = 0;
	CHECK(sem_init(&Semaphore, 0, 2) == 0);
	CHECK(sem_wait(&Semaphore) == 0 && sem_trywait(&Semaphore) == 0);
	CHECK(sem_trywait(&Semaphore) == -1 && errno == EAGAIN);
	struct timespec Until;
	clock_gettime(CLOCK_REALTIME, &Until);
	CHECK(sem_timedwait(&Semaphore, &Until) == -1 && errno == ETIMEDOUT);
	CHECK(sem_post(&Semaphore) == 0 && sem_getvalue(&Semaphore, &iValue) == 0 && iValue == 1);
	CHECK(sem_destroy(&Semaphore) == 0);
}

static void TestUnicode(void)
{
	setlocale(LC_CTYPE, "C.UTF-8"); //In the "C" locale, a character is one byte.
	mbstate_t State;
	memset(&State, 0, sizeof(State));
	char sBytes[8];
	char16_t uUnit = 0;
	char32_t uCharacter = 0;
	const char *sSmile = "\xF0\x9F\x98\x80"; //U+1F600, two units in UTF-16.
	CHECK(mbrtoc32(&uCharacter, sSmile, 4, &State) == 4 && uCharacter == 0x1F600);
	CHECK(mbrtoc16(&uUnit, sSmile, 4, &State) == 4 && uUnit == 0xD83D);
	CHECK(mbrtoc16(&uUnit, sSmile + 4, 0, &State) == (size_t)-3 && uUnit == 0xDE00);
	CHECK(c32rtomb(sBytes, 0x1F600, &State) == 4 && memcmp(sBytes, sSmile, 4) == 0);
	CHECK(c16rtomb(sBytes, 0xD83D, &State) == 0 && c16rtomb(sBytes, 0xDE00, &State) == 4 && memcmp(sBytes, sSmile, 4) == 0);
	setlocale(LC_CTYPE, "C");
}

static void TestThreadNp(void)
{
	sem_init(&gGo, 0, 0);
	sem_init(&gDone, 0, 0);
	gCount = 0;
	gbStop = 0;
	pthread_t Thread;
	CHECK(pthread_create(&Thread, NULL, CountThread, &gGo) == 0);
	sem_post(&gGo);
	while(gCount == 0)
	{
		sched_yield();
	}

	struct pthread_registers_np Registers;
	CHECK(pthread_suspend_np(Thread) == 0);
	const unsigned long uCount = gCount;
	usleep(20000);
	CHECK(gCount == uCount);
	CHECK(pthread_getregisters_np(Thread, &Registers) == 0 && Registers.general[7] != 0 && Registers.address != 0);
	CHECK(pthread_resume_np(Thread) == 0);
	while(gCount == uCount)
	{
		sched_yield();
	}

	struct sched_param Parameters;
	int iPolicy = -1;
	CHECK(pthread_getschedparam(Thread, &iPolicy, &Parameters) == 0 && iPolicy == SCHED_OTHER);
	CHECK(pthread_setschedparam(Thread, iPolicy, &Parameters) == 0);

	gbStop = 1;
	sem_wait(&gDone);
	void *pResult = NULL;
	CHECK(pthread_join(Thread, &pResult) == 0 && pResult == &gGo);
	sem_destroy(&gGo);
	sem_destroy(&gDone);
}

static void TestCpuTime(void)
{
	struct timespec Start;
	struct timespec Now;
	CHECK(clock_gettime(CLOCK_THREAD_CPUTIME_ID, &Start) == 0);
	usleep(50000); //Sleeping takes no CPU time.
	CHECK(clock_gettime(CLOCK_THREAD_CPUTIME_ID, &Now) == 0);
	CHECK((Now.tv_sec - Start.tv_sec) * 1000000000LL + Now.tv_nsec - Start.tv_nsec < 40000000LL);
	do {
		clock_gettime(CLOCK_THREAD_CPUTIME_ID, &Now);
	} while((Now.tv_sec - Start.tv_sec) * 1000000000LL + Now.tv_nsec - Start.tv_nsec < 20000000LL);

	//The first thread has a stack too.
	pthread_attr_t Attributes;
	void *pLowest = NULL;
	size_t uBytes = 0;
	CHECK(pthread_getattr_np(pthread_self(), &Attributes) == 0 && pthread_attr_getstack(&Attributes, &pLowest, &uBytes) == 0);
	CHECK((char *)&Start > (char *)pLowest && (char *)&Start < (char *)pLowest + uBytes);
}

void TestPosix(void)
{
	TestSemaphores();
	TestUnicode();
	TestThreadNp();
	TestCpuTime();
}
