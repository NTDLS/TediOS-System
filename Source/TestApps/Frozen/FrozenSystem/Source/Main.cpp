////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    FrozenSystem: processes, threads, shared memory, channels and the lists of the system.
    Built once, for the version in Source\Common\Version.h, and then never again: it shows that applications keep running, see
        Documentation\Kernel\Compatibility.md. FrozenTest runs it. Do not add it to a build. To freeze it again after a new Major version:
        Source\Common\BuildApplication.bat Source\TestApps\Frozen\FrozenSystem\FrozenSystem.vdproj
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/Application/API.h"
#include "Common/String.H"
#include "Common/STDLib.H"
#include "Common/sprintf.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static int iFailed = 0;

static void Check(bool bOk, const char *sWhat)
{
	if(!bOk)
	{
		printf("  FAILED: %s\n", sWhat);
		iFailed++;
	}
}

static Mutex gLock;
static Event gDone;
static volatile uint guCount = 0;

static int Count(void *pArgument)
{
	for(uint uAt = 0; uAt < 1000; uAt++)
	{
		gLock.Lock();
		guCount++;
		gLock.Unlock();
	}
	return (int)(uintptr_t)pArgument;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
extern "C" int ApplicationMain(void)
{
	uint Ids[4];
	for(uint uThread = 0; uThread < 4; uThread++)
	{
		Check(CreateThread(Count, (void *)(uintptr_t)(uThread + 1), &Ids[uThread]), "create a thread");
	}
	for(uint uThread = 0; uThread < 4; uThread++)
	{
		int iExitCode = 0;
		Check(WaitThread(Ids[uThread], WAIT_FOREVER, &iExitCode) == PROCESS_EXITED && iExitCode == (int)uThread + 1, "wait for a thread");
	}
	Check(guCount == 4000, "mutex");
	Check(!gDone.IsSet(), "event");
	gDone.Set();
	Check(gDone.Wait(0), "event set");
	Check(GetCpuCount() >= 1, "CPU count");

	PROCESSINFO *pProcesses = (PROCESSINFO *)calloc(256, sizeof(PROCESSINFO));
	const uint uProcesses = ListProcesses(pProcesses, 256);
	bool bFound = false;
	for(uint uAt = 0; uAt < uProcesses && uAt < 256; uAt++)
	{
		bFound = bFound || (pProcesses[uAt].uId == GetProcessId() && InStr("FrozenSystem", pProcesses[uAt].sPath) >= 0);
	}
	Check(bFound, "list of processes");
	free(pProcesses);

	LIBRARYINFO Libraries[64];
	Check(ListLibraries(Libraries, 64) >= 1, "list of libraries");

	const uint uShared = SharedMemory::Create(8192);
	byte *pShared = uShared ? (byte *)SharedMemory::Map(uShared) : NULL;
	Check(pShared && SharedMemory::Size(uShared) == 8192, "shared memory");
	if(pShared)
	{
		pShared[8191] = 42;
		Check(SharedMemory::Unmap(pShared, 8192) && SharedMemory::Close(uShared), "close shared memory");
	}

	uint uFirst = 0, uSecond = 0;
	Check(Channel::Create(&uFirst, &uSecond), "create a channel");
	Check(Channel::Send(uFirst, "hello", 5) == CHANNEL_OK, "send");
	char sMessage[64];
	uint uBytes = sizeof(sMessage);
	Check(Channel::Receive(uSecond, sMessage, &uBytes) == CHANNEL_OK && uBytes == 5 && memcmp(sMessage, "hello", 5) == 0, "receive");
	Channel::Close(uFirst);
	Channel::Close(uSecond);

	void *pReserved = Memory::Reserve(1 << 20);
	Check(pReserved && Memory::Commit(pReserved, 4096), "reserve memory");
	if(pReserved)
	{
		*(uint *)pReserved = 5;
		Check(Memory::Release(pReserved, 1 << 20), "release memory");
	}

	uint uRandom[4] = { 0, 0, 0, 0 };
	GetRandomBytes(uRandom, sizeof(uRandom));
	Check(uRandom[0] || uRandom[1] || uRandom[2] || uRandom[3], "random");

	printf("FrozenSystem: %s\n", iFailed ? "failed" : "passed");
	return iFailed;
}
