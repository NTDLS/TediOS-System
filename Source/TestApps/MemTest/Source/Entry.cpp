////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MEMTEST_ENTRY_CPP_
#define _MEMTEST_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    MemTest: tests the memory that an application reserves and commits itself, see Memory.h.
        MEMTEST                The tests. It starts itself again for every access that has to end a process.
        MEMTEST <what>         Makes that access, and is terminated: reserved, decommitted, readonly, noaccess or released.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/Application/API.h"
#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/sprintf.H"

#define KB				1024ull
#define MB				(1024ull * KB)
#define GB				(1024ull * MB)
#define PAGE			((uintptr_t)MEMORY_PAGE_SIZE)
#define THREADS			8
#define ROUNDS			200
#define THREAD_BYTES	(256 * KB)
#define SURVIVED		77			//The exit code of an access that did not end the process.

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

static bool IsAll(const byte *pMemory, uintptr_t uBytes, byte uValue)
{
	for(uintptr_t uByte = 0; uByte < uBytes; uByte++)
	{
		if(pMemory[uByte] != uValue)
		{
			return false;
		}
	}
	return true;
}

static ui64 FreeBytes(void)
{
	SYSMEMORYINFO Info;
	GetMemoryInfo(&Info);
	return (ui64)(Info.uPageCount - Info.uUsedPages) * Info.uPageSize;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////

static void TestReserve(void)
{
	const ui64 uFree = FreeBytes();
	byte *pMemory = (byte *)Memory::Reserve(4 * GB);
	CHECK(pMemory != NULL);
	CHECK(uFree - FreeBytes() < MB); //Addresses cost no memory.

	byte *pAligned = (byte *)Memory::Reserve(MB, 64 * MB);
	CHECK(pAligned != NULL && (uintptr_t)pAligned % (64 * MB) == 0);
	CHECK(Memory::Reserve(PAGE, 0, pAligned) == NULL);		//It is taken.
	CHECK(Memory::Reserve(PAGE, 3 * PAGE) == NULL);			//Not a power of 2.
	CHECK(Memory::Reserve(0) == NULL);
	CHECK(Memory::Reserve(1024 * GB) == NULL);
	CHECK(Memory::Release(pAligned, MB));
	CHECK(Memory::Reserve(PAGE, 0, pAligned) == pAligned);	//Free again.
	CHECK(Memory::Release(pAligned, PAGE));

	//A part in the middle of the large one, and one that ends it.
	CHECK(Memory::Commit(pMemory + GB, 3 * PAGE));
	CHECK(Memory::Commit(pMemory + 4 * GB - PAGE, PAGE));
	CHECK(IsAll(pMemory + GB, 3 * PAGE, 0));
	memset(pMemory + GB, 0x5A, 3 * PAGE);
	pMemory[4 * GB - 1] = 1;
	CHECK(Memory::Commit(pMemory + GB, 4 * PAGE)); //What is there stays.
	CHECK(IsAll(pMemory + GB, 3 * PAGE, 0x5A) && IsAll(pMemory + GB + 3 * PAGE, PAGE, 0));

	CHECK(Memory::Decommit(pMemory + GB + PAGE, PAGE));
	CHECK(IsAll(pMemory + GB, PAGE, 0x5A) && IsAll(pMemory + GB + 2 * PAGE, PAGE, 0x5A));
	CHECK(Memory::Commit(pMemory + GB + PAGE, PAGE));
	CHECK(IsAll(pMemory + GB + PAGE, PAGE, 0));

	CHECK(Memory::Protect(pMemory + GB, PAGE, MEMORYACCESS_READ));
	CHECK(IsAll(pMemory + GB, PAGE, 0x5A));
	CHECK(Memory::Protect(pMemory + GB, PAGE, MEMORYACCESS_NONE));
	CHECK(Memory::Protect(pMemory + GB, PAGE, MEMORYACCESS_WRITE));
	CHECK(IsAll(pMemory + GB, PAGE, 0x5A)); //It kept what was in it.
	CHECK(!Memory::Protect(pMemory, PAGE, MEMORYACCESS_READ));	//Not committed.
	CHECK(Memory::Protect(pMemory, GB, MEMORYACCESS_NONE));

	//Not reserved, not a page, or past the end.
	CHECK(!Memory::Commit(pMemory + 4 * GB, PAGE));
	CHECK(!Memory::Commit(pMemory + 1, PAGE));
	CHECK(!Memory::Commit(NULL, PAGE));
	CHECK(!Memory::Commit(pMemory, ~(uintptr_t)0));
	CHECK(!Memory::Commit(pMemory, 4 * GB)); //More than the PC has: nothing of it is committed.
	CHECK(!Memory::Protect(pMemory, PAGE, MEMORYACCESS_READ));

	//The middle can go, then it is two.
	CHECK(Memory::Release(pMemory + 2 * GB, GB));
	CHECK(!Memory::Commit(pMemory + 2 * GB, PAGE));
	CHECK(!Memory::Release(pMemory, 4 * GB));
	CHECK(Memory::Commit(pMemory + 2 * GB - PAGE, PAGE) && Memory::Commit(pMemory + 3 * GB, PAGE));
	CHECK(Memory::Release(pMemory, 2 * GB));
	CHECK(Memory::Release(pMemory + 3 * GB, GB));
	CHECK(FreeBytes() + MB > uFree); //All of it came back.

	//Much at once, and the heap works as before.
	pMemory = (byte *)Memory::Reserve(64 * MB);
	CHECK(pMemory && Memory::Commit(pMemory, 64 * MB));
	memset(pMemory, 1, 64 * MB);
	void *pHeap = malloc(8 * MB);
	CHECK(pHeap != NULL && (uintptr_t)pHeap < PROCESS_MEMORY_ADDRESS);
	free(pHeap);
	CHECK(Memory::Release(pMemory, 64 * MB));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////

static volatile bool gbStop;
static volatile uint guThreadFailures;

//Commits, uses and decommits its own memory, while the others do the same on other CPUs.
static int Churn(void *pArgument)
{
	const byte uValue = (byte)((uintptr_t)pArgument + 1);
	byte *pMemory = (byte *)Memory::Reserve(THREAD_BYTES);
	for(uint uRound = 0; uRound < ROUNDS && pMemory; uRound++)
	{
		if(!Memory::Commit(pMemory, THREAD_BYTES) || !IsAll(pMemory, PAGE, 0))
		{
			__sync_fetch_and_add(&guThreadFailures, 1);
			break;
		}
		memset(pMemory, uValue, THREAD_BYTES);
		if(!Memory::Protect(pMemory, PAGE, MEMORYACCESS_READ) || !IsAll(pMemory, THREAD_BYTES, uValue) || !Memory::Decommit(pMemory, THREAD_BYTES))
		{
			__sync_fetch_and_add(&guThreadFailures, 1);
			break;
		}
	}
	if(!pMemory || !Memory::Release(pMemory, THREAD_BYTES))
	{
		__sync_fetch_and_add(&guThreadFailures, 1);
	}
	return 0;
}

//System calls that write to committed memory, while memory is taken away elsewhere.
static int CallSystem(void *)
{
	byte *pMemory = (byte *)Memory::Reserve(PAGE);
	while(!gbStop && pMemory && Memory::Commit(pMemory, PAGE))
	{
		GetMemoryInfo((SYSMEMORYINFO *)pMemory);
		SYSFILEINFO Info;
		(void)FileSystem::GetFileInfo(GetApplicationPath(), &Info);
	}
	return 0;
}

static void TestThreads(void)
{
	uint uIds[THREADS];
	uint uCaller = 0;
	CHECK(CreateThread(CallSystem, NULL, &uCaller));
	for(uint uThread = 0; uThread < THREADS; uThread++)
	{
		CHECK(CreateThread(Churn, (void *)(uintptr_t)uThread, &uIds[uThread]));
	}
	for(uint uThread = 0; uThread < THREADS; uThread++)
	{
		CHECK(WaitThread(uIds[uThread], WAIT_FOREVER, NULL) == PROCESS_EXITED);
	}
	gbStop = true;
	CHECK(WaitThread(uCaller, WAIT_FOREVER, NULL) == PROCESS_EXITED);
	CHECK(guThreadFailures == 0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////

//An access that must end the process.
static void Access(const char *sWhat)
{
	volatile byte *pMemory = (byte *)Memory::Reserve(2 * PAGE);
	if(strcmp(sWhat, "reserved") == 0)
	{
		(void)pMemory[0];
		return;
	}
	if(!Memory::Commit((void *)pMemory, PAGE))
	{
		return;
	}
	pMemory[0] = 1;
	if(strcmp(sWhat, "decommitted") == 0 && Memory::Decommit((void *)pMemory, PAGE))
	{
		(void)pMemory[0];
	}
	else if(strcmp(sWhat, "readonly") == 0 && Memory::Protect((void *)pMemory, PAGE, MEMORYACCESS_READ))
	{
		pMemory[0] = 2;
	}
	else if(strcmp(sWhat, "noaccess") == 0 && Memory::Protect((void *)pMemory, PAGE, MEMORYACCESS_NONE))
	{
		(void)pMemory[0];
	}
	else if(strcmp(sWhat, "released") == 0 && Memory::Release((void *)pMemory, 2 * PAGE))
	{
		(void)pMemory[0];
	}
}

static void TestFaults(void)
{
	static const char *const sAccesses[] = { "reserved", "decommitted", "readonly", "noaccess", "released" };
	for(uint uAccess = 0; uAccess < 5; uAccess++)
	{
		int iExitCode = 0;
		CHECK(RunApplication(GetApplicationPath(), sAccesses[uAccess], &iExitCode) == PROCESS_CRASHED);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	const char *sArguments = GetArguments();
	char sWhat[32];
	if(NextArgument(&sArguments, sWhat, sizeof(sWhat)))
	{
		Access(sWhat);
		return SURVIVED;
	}
	TestReserve();
	TestThreads();
	TestFaults();
	printf("%u tests, %u failed\n", guTests, guFailed);
	return guFailed ? 1 : 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
