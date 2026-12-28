////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SUSPENDTEST_ENTRY_CPP_
#define _SUSPENDTEST_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    SuspendTest: tests SuspendThread(), ResumeThread() and GetThreadRegisters().
        SUSPENDTEST            The tests.
        SUSPENDTEST leave      Ends while a thread is suspended, for the tests.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/Application/API.h"
#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/sprintf.H"

#define MAX_WORKERS		32
#define ROUNDS			2000
#define MAGIC			0x5EED0FBADC0FFEEull
#define REGISTER_RSP	7			//In DEBUGREGISTERS.
#define REGISTER_R12	12

static uint guTests;
static uint guFailed;

#define CHECK(What)		Check((What), #What, __LINE__)

static void Check(bool bGood, const char *sWhat, int iLine)
{
	guTests++;
	if(!bGood)
	{
		guFailed++;
		printf("FAILED line %d: %s\n", iLine, sWhat);
	}
}

static volatile bool gbStop;
static volatile ui64 guCounts[MAX_WORKERS];
static Mutex gLock;

//Keeps busy in the ways that a thread can be stopped in: in its own code, in system calls, waiting, and faults that grow nothing.
static int Work(void *pArgument)
{
	const uint uWorker = (uint)(uintptr_t)pArgument;
	while(!gbStop)
	{
		guCounts[uWorker]++;
		switch((guCounts[uWorker] + uWorker) % 64)
		{
			case 1: Sleep(1); break;
			case 2: YieldThread(); break;
			case 3: { MutexGuard Guard(&gLock); } break;
			case 4: free(malloc(10000)); break;
			case 5: (void)GetThreadId(); break;
		}
	}
	return 0;
}

//Spins with a value in a register and one on its stack.
static volatile uintptr_t guOnStack;
static volatile byte gbSpin = 1;

static int Spin(void *)
{
	volatile uint uHere = 0;
	guOnStack = (uintptr_t)&uHere;
	__asm__ __volatile__ ("movabsq $0x5EED0FBADC0FFEE, %%r12\n"
		"1:\tpause\n\tcmpb $0, %0\n\tjne 1b" : : "m" (gbSpin) : "r12", "memory");
	return 0;
}

//Does the counter of a worker stand still?
static bool IsStill(uint uWorker)
{
	const ui64 uBefore = guCounts[uWorker];
	Sleep(20);
	return guCounts[uWorker] == uBefore;
}

static bool Moves(uint uWorker)
{
	const ui64 uBefore = guCounts[uWorker];
	for(uint uTry = 0; uTry < 200 && guCounts[uWorker] == uBefore; uTry++)
	{
		Sleep(1);
	}
	return guCounts[uWorker] != uBefore;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void TestOne(void)
{
	uint uId = 0;
	DEBUGREGISTERS Registers;
	gbStop = false;
	CHECK(CreateThread(Work, (void *)0, &uId));
	CHECK(SuspendThread(uId));	//Perhaps before it ran at all.
	CHECK(GetThreadRegisters(uId, &Registers) && Registers.uGeneral[REGISTER_RSP] != 0 && Registers.uAddress != 0);
	CHECK(IsStill(0));
	CHECK(ResumeThread(uId) && Moves(0));
	CHECK(SuspendThread(uId) && SuspendThread(uId));
	CHECK(ResumeThread(uId) && IsStill(0)); //Twice suspended.
	CHECK(ResumeThread(uId) && Moves(0));
	CHECK(!ResumeThread(uId));
	CHECK(!GetThreadRegisters(uId, &Registers));
	CHECK(!SuspendThread(GetThreadId()));
	CHECK(!SuspendThread(0x7FFFFFFF) && !ResumeThread(0x7FFFFFFF));
	gbStop = true;
	CHECK(WaitThread(uId, WAIT_FOREVER, NULL) == PROCESS_EXITED);
	CHECK(!SuspendThread(uId));

	CHECK(CreateThread(Spin, NULL, &uId));
	Sleep(50);
	CHECK(SuspendThread(uId));
	CHECK(GetThreadRegisters(uId, &Registers));
	CHECK(Registers.uGeneral[REGISTER_R12] == MAGIC);
	//Near it: a function that calls no other can have its variables below the stack pointer.
	CHECK(guOnStack + 128 - Registers.uGeneral[REGISTER_RSP] < 4096);
	CHECK(ResumeThread(uId));
	gbSpin = 0;
	CHECK(WaitThread(uId, WAIT_FOREVER, NULL) == PROCESS_EXITED);
}

//Like a garbage collector: stops all the others again and again. Nothing is printed or allocated while they are stopped.
static void TestMany(void)
{
	const uint uWorkers = (GetCpuCount() * 2 > MAX_WORKERS) ? MAX_WORKERS : GetCpuCount() * 2;
	uint uIds[MAX_WORKERS];
	ui64 uSeen[MAX_WORKERS];
	uint uNotSuspended = 0;
	uint uMoved = 0;
	uint uNoRegisters = 0;
	gbStop = false;
	for(uint uWorker = 0; uWorker < uWorkers; uWorker++)
	{
		CHECK(CreateThread(Work, (void *)(uintptr_t)uWorker, &uIds[uWorker]));
	}
	const uint uStart = GetTickCount();
	for(uint uRound = 0; uRound < ROUNDS; uRound++)
	{
		for(uint uWorker = 0; uWorker < uWorkers; uWorker++)
		{
			uNotSuspended += SuspendThread(uIds[uWorker]) ? 0 : 1;
			uSeen[uWorker] = guCounts[uWorker];
		}
		for(volatile uint uWait = 0; uWait < 1000; uWait++)
		{
		}
		for(uint uWorker = 0; uWorker < uWorkers; uWorker++)
		{
			DEBUGREGISTERS Registers;
			uMoved += (guCounts[uWorker] != uSeen[uWorker]) ? 1 : 0;
			uNoRegisters += GetThreadRegisters(uIds[uWorker], &Registers) ? 0 : 1;
			(void)ResumeThread(uIds[uWorker]);
		}
	}
	const uint uTime = GetTickCount() - uStart;
	gbStop = true;
	for(uint uWorker = 0; uWorker < uWorkers; uWorker++)
	{
		CHECK(WaitThread(uIds[uWorker], WAIT_FOREVER, NULL) == PROCESS_EXITED);
		CHECK(guCounts[uWorker] > 0);
	}
	CHECK(uNotSuspended == 0);
	CHECK(uMoved == 0);
	CHECK(uNoRegisters == 0);
	printf("%u threads stopped %u times each in %u ms\n", uWorkers, ROUNDS, uTime);
}

//Two threads that try to stop each other all the time: neither may be stopped for good.
static uint guPair[2];
static volatile bool gbPairReady;

static int StopOther(void *pArgument)
{
	const uint uSelf = (uint)(uintptr_t)pArgument;
	while(!gbPairReady)
	{
		YieldThread();
	}
	for(uint uRound = 0; uRound < ROUNDS; uRound++)
	{
		if(SuspendThread(guPair[1 - uSelf]))
		{
			(void)ResumeThread(guPair[1 - uSelf]);
		}
		guCounts[uSelf]++;
	}
	while(guCounts[1 - uSelf] < ROUNDS)
	{
		Sleep(1); //The other one needs this thread.
	}
	return 0;
}

static void TestPair(void)
{
	guCounts[0] = guCounts[1] = 0;
	CHECK(CreateThread(StopOther, (void *)0, &guPair[0]));
	CHECK(CreateThread(StopOther, (void *)1, &guPair[1]));
	gbPairReady = true;
	CHECK(WaitThread(guPair[0], 30000, NULL) == PROCESS_EXITED);
	CHECK(WaitThread(guPair[1], 30000, NULL) == PROCESS_EXITED);
}

//A process can end while a thread of it is suspended.
static void TestLeave(void)
{
	int iExitCode = 0;
	CHECK(RunApplication(GetApplicationPath(), "leave", &iExitCode) == PROCESS_EXITED && iExitCode == 7);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	const char *sArguments = GetArguments();
	char sWhat[32];
	if(NextArgument(&sArguments, sWhat, sizeof(sWhat)))
	{
		uint uId = 0;
		return (CreateThread(Work, NULL, &uId) && SuspendThread(uId)) ? 7 : 1;
	}
	TestOne();
	TestMany();
	TestPair();
	TestLeave();
	printf("%u tests, %u failed\n", guTests, guFailed);
	return guFailed ? 1 : 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
