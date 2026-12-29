////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _IPCTEST_ENTRY_CPP_
#define _IPCTEST_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    IpcTest: tests channels and shared memory, see Channel.h and SharedMemory.h, with other processes that it starts itself.
        IPCTEST                The tests.
        IPCTEST <what>         The other process: worker, or an access that ends it: readonly or unmapped.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/Application/API.h"
#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/sprintf.H"

#define PAGE			((uintptr_t)MEMORY_PAGE_SIZE)
#define MB				(1024u * 1024u)
#define SHARED_BYTES	(256 * PAGE)
#define ROUNDS			100			//Processes that are started one after the other.
#define MESSAGES		20000		//Sent by each thread of TestThreads().
#define SURVIVED		77			//The exit code of an access that did not end the process.
#define WORKER_EXIT		7
#define TIMEOUT			10000u		//For what has to come.

static uint guTests;
static uint guFailed;
static byte gSend[CHANNEL_MAX_BYTES];
static byte gReceive[CHANNEL_MAX_BYTES];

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

//The next message into gReceive, with at most one handle. Returns CHANNEL_*.
static uint Get(uint uChannel, uint *puBytes, uint *pHandle = NULL, uint uTimeout = TIMEOUT)
{
	uint uHandles = 1, uNone = 0;
	*puBytes = sizeof(gReceive);
	const uint uResult = Channel::Receive(uChannel, gReceive, puBytes, pHandle ? pHandle : &uNone, &uHandles, uTimeout);
	if(pHandle && uResult == CHANNEL_OK && uHandles == 0)
	{
		*pHandle = 0;
	}
	return uResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The other process. The first byte of a message says what to do with it.

static int Worker(void)
{
	const uint uParent = Channel::Parent();
	uint uBytes, uHandle;
	while(Get(uParent, &uBytes, &uHandle, WAIT_FOREVER) == CHANNEL_OK)
	{
		if(gReceive[0] == 'E') //Send it back.
		{
			Channel::Send(uParent, gReceive, uBytes);
		}
		else if(gReceive[0] == 'S') //Shared memory: what is in it goes up by one.
		{
			const uintptr_t uSize = SharedMemory::Size(uHandle);
			byte *pShared = (byte *)SharedMemory::Map(uHandle);
			SharedMemory::Close(uHandle);
			if(pShared)
			{
				for(uintptr_t uByte = 0; uByte < uSize; uByte++)
				{
					pShared[uByte]++;
				}
			}
			Channel::Send(uParent, pShared ? "Y" : "N", 1); //It stays mapped: the end of the process has to take it away.
		}
		else if(gReceive[0] == 'C') //A channel: answer on that one.
		{
			Channel::Send(uHandle, "moved", 5);
			Channel::Close(uHandle);
		}
		else if(gReceive[0] == 'X')
		{
			Sleep(500); //So that the other one is waiting for the exit code when this ends.
			return WORKER_EXIT;
		}
	}
	return 0;
}

static void Access(const char *sWhat)
{
	const uint uShared = SharedMemory::Create(PAGE);
	volatile byte *pShared = (byte *)SharedMemory::Map(uShared, strcmp(sWhat, "readonly") == 0 ? MEMORYACCESS_READ : MEMORYACCESS_WRITE);
	if(!pShared)
	{
		return;
	}
	if(strcmp(sWhat, "readonly") == 0)
	{
		pShared[0] = 1;
	}
	else if(SharedMemory::Unmap((void *)pShared, PAGE))
	{
		(void)pShared[0];
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void TestMessages(void)
{
	uint uFirst, uSecond, uBytes;
	CHECK(Channel::Create(&uFirst, &uSecond));
	CHECK(uFirst && uSecond && uFirst != uSecond);
	CHECK(Get(uSecond, &uBytes, NULL, 0) == CHANNEL_TIMEOUT);
	const uint uStart = GetTickCount();
	CHECK(Get(uSecond, &uBytes, NULL, 100) == CHANNEL_TIMEOUT);
	CHECK(GetTickCount() - uStart >= 90);

	//Whole and in order, both ways, also an empty one and the largest.
	memset(gSend, 0x3C, sizeof(gSend));
	CHECK(Channel::Send(uFirst, "one", 3) == CHANNEL_OK);
	CHECK(Channel::Send(uFirst, NULL, 0) == CHANNEL_OK);
	CHECK(Channel::Send(uFirst, gSend, CHANNEL_MAX_BYTES) == CHANNEL_OK);
	CHECK(Channel::Send(uFirst, gSend, CHANNEL_MAX_BYTES + 1) == CHANNEL_INVALID);
	CHECK(Channel::Send(uSecond, "back", 4) == CHANNEL_OK);
	CHECK(Get(uSecond, &uBytes) == CHANNEL_OK && uBytes == 3 && memcmp(gReceive, "one", 3) == 0);
	CHECK(Get(uSecond, &uBytes) == CHANNEL_OK && uBytes == 0);
	uBytes = 10;
	CHECK(Channel::Receive(uSecond, gReceive, &uBytes) == CHANNEL_TOO_SMALL && uBytes == CHANNEL_MAX_BYTES);
	CHECK(Get(uSecond, &uBytes) == CHANNEL_OK && uBytes == CHANNEL_MAX_BYTES && IsAll(gReceive, uBytes, 0x3C));
	CHECK(Get(uFirst, &uBytes) == CHANNEL_OK && uBytes == 4);

	//Full, by bytes and by messages.
	uint uSent = 0;
	while(Channel::Send(uFirst, gSend, CHANNEL_MAX_BYTES, NULL, 0, 0) == CHANNEL_OK)
	{
		uSent++;
	}
	CHECK(uSent == CHANNEL_MAX_QUEUED / CHANNEL_MAX_BYTES);
	while(Get(uSecond, &uBytes, NULL, 0) == CHANNEL_OK)
	{
	}
	for(uSent = 0; Channel::Send(uFirst, "x", 1, NULL, 0, 0) == CHANNEL_OK; uSent++)
	{
	}
	CHECK(uSent == CHANNEL_MAX_MESSAGES);

	//What was sent still comes after the other end closed, and then that it did.
	CHECK(Channel::Close(uFirst));
	CHECK(!Channel::Close(uFirst));
	for(uSent = 0; Get(uSecond, &uBytes, NULL, 0) == CHANNEL_OK; uSent++)
	{
	}
	CHECK(uSent == CHANNEL_MAX_MESSAGES);
	CHECK(Get(uSecond, &uBytes) == CHANNEL_CLOSED);
	CHECK(Channel::Send(uSecond, "x", 1) == CHANNEL_CLOSED);
	CHECK(Channel::Send(uFirst, "x", 1) == CHANNEL_INVALID);
	CHECK(Channel::Send(123456789, "x", 1) == CHANNEL_INVALID);
	CHECK(Channel::Close(uSecond));
	CHECK(Channel::Parent() == 0);
}

static void TestHandles(void)
{
	uint uFirst, uSecond, uMovedFirst, uMovedSecond, uBytes, uHandle;
	CHECK(Channel::Create(&uFirst, &uSecond) && Channel::Create(&uMovedFirst, &uMovedSecond));

	//A channel moves.
	CHECK(Channel::Send(uFirst, "c", 1, &uMovedSecond, 1) == CHANNEL_OK);
	CHECK(!Channel::Close(uMovedSecond)); //It is not here any more.
	CHECK(Channel::Send(uMovedFirst, "early", 5) == CHANNEL_OK); //While it is on the way.
	uint uNone = 0;
	uBytes = sizeof(gReceive);
	CHECK(Channel::Receive(uSecond, gReceive, &uBytes, NULL, &uNone) == CHANNEL_TOO_SMALL && uNone == 1);
	CHECK(Get(uSecond, &uBytes, &uHandle) == CHANNEL_OK && uHandle != 0);
	CHECK(Get(uHandle, &uBytes) == CHANNEL_OK && uBytes == 5);

	//What can not be sent.
	uint uTwice[2] = { uHandle, uHandle };
	CHECK(Channel::Send(uFirst, "c", 1, &uFirst, 1) == CHANNEL_INVALID);
	CHECK(Channel::Send(uFirst, "c", 1, &uSecond, 1) == CHANNEL_INVALID);
	CHECK(Channel::Send(uFirst, "c", 1, uTwice, 2) == CHANNEL_INVALID);
	uint uUnknown[2] = { uHandle, 123456789 };
	CHECK(Channel::Send(uFirst, "c", 1, uUnknown, 2) == CHANNEL_INVALID);
	CHECK(Get(uHandle, &uBytes, NULL, 0) == CHANNEL_TIMEOUT); //It is still here.

	//Two can not be in a message of each other.
	uint uOtherFirst, uOtherSecond;
	CHECK(Channel::Create(&uOtherFirst, &uOtherSecond));
	CHECK(Channel::Send(uFirst, "c", 1, &uOtherFirst, 1) == CHANNEL_OK);	//uSecond has one waiting.
	CHECK(Channel::Send(uOtherSecond, "c", 1, &uSecond, 1) == CHANNEL_INVALID);
	CHECK(Channel::Close(uOtherSecond));
	CHECK(Channel::Close(uFirst) && Channel::Close(uSecond)); //With the one that waits in it.
	CHECK(Channel::Close(uHandle));
	CHECK(Get(uMovedFirst, &uBytes) == CHANNEL_CLOSED);
	CHECK(Channel::Close(uMovedFirst));

	//A long chain of channels, each waiting in the one before it, goes with the first.
	CHECK(Channel::Create(&uFirst, &uSecond));
	const uint uHead = uSecond;
	uint uSender = uFirst, uGood = 0;
	for(uint uLink = 0; uLink < 1000; uLink++)
	{
		uint uNextFirst, uNextSecond;
		if(Channel::Create(&uNextFirst, &uNextSecond) && Channel::Send(uSender, "c", 1, &uNextSecond, 1) == CHANNEL_OK)
		{
			uGood++;
		}
		Channel::Close(uSender);
		uSender = uNextFirst;
	}
	CHECK(uGood == 1000);
	CHECK(Channel::Close(uSender));
	CHECK(Channel::Close(uHead));

	//Waiting for several.
	uint uChannels[3], uOthers[3];
	for(uint uChannel = 0; uChannel < 3; uChannel++)
	{
		Channel::Create(&uChannels[uChannel], &uOthers[uChannel]);
	}
	CHECK(Channel::Wait(uChannels, 3, 50) == CHANNEL_WAIT_NONE);
	CHECK(Channel::Send(uOthers[2], "x", 1) == CHANNEL_OK);
	CHECK(Channel::Wait(uChannels, 3) == 2);
	CHECK(Channel::Close(uOthers[1]));
	CHECK(Channel::Wait(uChannels, 3) == 1);
	CHECK(Channel::Wait(uChannels, 0) == CHANNEL_WAIT_NONE);
	CHECK(Channel::Wait(uOthers, 3, 0) == CHANNEL_WAIT_NONE); //One is not there.
	for(uint uChannel = 0; uChannel < 3; uChannel++)
	{
		Channel::Close(uChannels[uChannel]);
		Channel::Close(uOthers[uChannel]);
	}
}

static void TestShared(void)
{
	const ui64 uFree = FreeBytes();
	const uint uShared = SharedMemory::Create(8 * MB - 1);
	CHECK(uShared != 0);
	CHECK(SharedMemory::Size(uShared) == 8 * MB);
	CHECK(uFree - FreeBytes() >= 8 * MB);
	CHECK(SharedMemory::Create(0) == 0);
	CHECK(SharedMemory::Create((uintptr_t)SHARED_MAX_BYTES + 1) == 0);
	CHECK(SharedMemory::Size(123456789) == 0 && SharedMemory::Map(123456789) == NULL);
	CHECK(SharedMemory::Map(uShared, MEMORYACCESS_NONE) == NULL);
	const uint uCopy = SharedMemory::Duplicate(uShared);
	CHECK(uCopy != 0 && uCopy != uShared && SharedMemory::Size(uCopy) == 8 * MB);
	CHECK(SharedMemory::Close(uCopy) && SharedMemory::Size(uShared) == 8 * MB);
	CHECK(SharedMemory::Duplicate(123456789) == 0);

	byte *pWrite = (byte *)SharedMemory::Map(uShared);
	byte *pRead = (byte *)SharedMemory::Map(uShared, MEMORYACCESS_READ);
	CHECK(pWrite && pRead && pWrite != pRead && IsAll(pWrite, 8 * MB, 0));
	memset(pWrite, 0x42, 8 * MB);
	CHECK(IsAll(pRead, 8 * MB, 0x42));

	//Only a whole mapping goes, and it has no other memory.
	CHECK(!SharedMemory::Unmap(pWrite, PAGE));
	CHECK(!SharedMemory::Unmap(pWrite + PAGE, 8 * MB - PAGE));
	CHECK(!Memory::Commit(pWrite, PAGE));
	CHECK(!Memory::Decommit(pWrite, PAGE));
	CHECK(Memory::Protect(pWrite, PAGE, MEMORYACCESS_READ));
	CHECK(Memory::Protect(pWrite, PAGE, MEMORYACCESS_WRITE));
	CHECK(pWrite[0] == 0x42);

	CHECK(SharedMemory::Close(uShared));
	CHECK(SharedMemory::Size(uShared) == 0);
	CHECK(pRead[8 * MB - 1] == 0x42); //The mappings have it.
	CHECK(SharedMemory::Unmap(pWrite, 8 * MB));
	CHECK(IsAll(pRead, 8 * MB, 0x42));
	CHECK(SharedMemory::Unmap(pRead, 8 * MB));
	CHECK(FreeBytes() + MB > uFree);

	//In a message it is shared: the sender keeps it, and it lives while the message waits.
	uint uFirst, uSecond, uBytes, uGot;
	CHECK(Channel::Create(&uFirst, &uSecond));
	const uint uSent = SharedMemory::Create(PAGE);
	byte *pSent = (byte *)SharedMemory::Map(uSent);
	CHECK(pSent != NULL);
	pSent[0] = 9;
	CHECK(Channel::Send(uFirst, "s", 1, &uSent, 1) == CHANNEL_OK);
	CHECK(SharedMemory::Unmap(pSent, PAGE) && SharedMemory::Close(uSent));
	CHECK(Get(uSecond, &uBytes, &uGot) == CHANNEL_OK && uGot != 0 && uGot != uSent);
	pSent = (byte *)SharedMemory::Map(uGot);
	CHECK(pSent != NULL && pSent[0] == 9);
	CHECK(SharedMemory::Unmap(pSent, PAGE) && SharedMemory::Close(uGot));

	const uint uLost = SharedMemory::Create(8 * MB);
	CHECK(Channel::Send(uFirst, "s", 1, &uLost, 1) == CHANNEL_OK && SharedMemory::Close(uLost));
	CHECK(Channel::Close(uFirst) && Channel::Close(uSecond)); //Nobody received it.
	CHECK(FreeBytes() + MB > uFree);
}

static bool Echo(uint uChannel, uint uBytes, byte uValue)
{
	gSend[0] = 'E';
	memset(gSend + 1, uValue, uBytes - 1);
	uint uGot;
	return Channel::Send(uChannel, gSend, uBytes) == CHANNEL_OK && Get(uChannel, &uGot) == CHANNEL_OK && uGot == uBytes
		&& memcmp(gSend, gReceive, uBytes) == 0;
}

static void TestProcesses(void)
{
	uint uChannel, uId, uBytes;
	int iExitCode = 0;
	CHECK(Channel::Start("C:\\NoSuchFile.bxe", "", &uChannel) != PROCESS_EXITED);
	CHECK(Channel::Start(GetApplicationPath(), "worker", &uChannel, &uId) == PROCESS_EXITED);
	CHECK(Echo(uChannel, 1, 0) && Echo(uChannel, 100, 1) && Echo(uChannel, CHANNEL_MAX_BYTES, 2));

	//Both see what is in shared memory.
	const uint uShared = SharedMemory::Create(SHARED_BYTES);
	byte *pShared = (byte *)SharedMemory::Map(uShared);
	CHECK(pShared != NULL);
	memset(pShared, 5, SHARED_BYTES);
	CHECK(Channel::Send(uChannel, "S", 1, &uShared, 1) == CHANNEL_OK);
	CHECK(Get(uChannel, &uBytes) == CHANNEL_OK && gReceive[0] == 'Y');
	CHECK(IsAll(pShared, SHARED_BYTES, 6));

	//A channel to the other process, from one that was made here.
	uint uFirst, uSecond;
	CHECK(Channel::Create(&uFirst, &uSecond));
	CHECK(Channel::Send(uChannel, "C", 1, &uSecond, 1) == CHANNEL_OK);
	CHECK(Get(uFirst, &uBytes) == CHANNEL_OK && uBytes == 5 && memcmp(gReceive, "moved", 5) == 0);
	CHECK(Get(uFirst, &uBytes) == CHANNEL_CLOSED);
	CHECK(Channel::Close(uFirst));

	//It exits.
	CHECK(Channel::Send(uChannel, "X", 1) == CHANNEL_OK);
	CHECK(WaitProcess(uId, TIMEOUT, &iExitCode) == PROCESS_EXITED && iExitCode == WORKER_EXIT);
	CHECK(Get(uChannel, &uBytes) == CHANNEL_CLOSED);
	CHECK(Channel::Close(uChannel));
	CHECK(IsAll(pShared, SHARED_BYTES, 6)); //Its mapping went, not this one.
	CHECK(SharedMemory::Unmap(pShared, SHARED_BYTES) && SharedMemory::Close(uShared));

	//It is terminated while it waits.
	CHECK(Channel::Start(GetApplicationPath(), "worker", &uChannel, &uId) == PROCESS_EXITED);
	CHECK(Echo(uChannel, 10, 3));
	CHECK(KillProcess(uId));
	CHECK(Get(uChannel, &uBytes) == CHANNEL_CLOSED);
	CHECK(Channel::Close(uChannel));

	//Accesses that end a process.
	CHECK(RunApplication(GetApplicationPath(), "readonly", &iExitCode) == PROCESS_CRASHED);
	CHECK(RunApplication(GetApplicationPath(), "unmapped", &iExitCode) == PROCESS_CRASHED);

	//Many, with shared memory that only the end of the process takes away.
	const ui64 uFree = FreeBytes();
	uint uGood = 0;
	for(uint uRound = 0; uRound < ROUNDS; uRound++)
	{
		if(Channel::Start(GetApplicationPath(), "worker", &uChannel, &uId) != PROCESS_EXITED)
		{
			break;
		}
		const uint uMemory = SharedMemory::Create(MB);
		if(Channel::Send(uChannel, "S", 1, &uMemory, 1) == CHANNEL_OK && Get(uChannel, &uBytes) == CHANNEL_OK && gReceive[0] == 'Y')
		{
			uGood++;
		}
		SharedMemory::Close(uMemory);
		Channel::Close(uChannel); //That ends it.
		(void)WaitProcess(uId, TIMEOUT, &iExitCode);
	}
	CHECK(uGood == ROUNDS);
	Sleep(1000); //They are freed after they ended.
	CHECK(FreeBytes() + 16 * MB > uFree);
}

//Sends numbered messages over its channel end, as fast as the other end takes them.
static int Sender(void *pArgument)
{
	const uint uChannel = (uint)(uintptr_t)pArgument;
	for(uint uMessage = 0; uMessage < MESSAGES; uMessage++)
	{
		if(Channel::Send(uChannel, &uMessage, sizeof(uMessage)) != CHANNEL_OK)
		{
			break;
		}
	}
	Channel::Close(uChannel);
	return 0;
}

//Four threads send at once, one receives all of it.
static void TestThreads(void)
{
	uint uChannels[4], uThreads[4], uNext[4] = { 0, 0, 0, 0 };
	for(uint uThread = 0; uThread < 4; uThread++)
	{
		uint uOther;
		CHECK(Channel::Create(&uChannels[uThread], &uOther));
		CHECK(CreateThread(Sender, (void *)(uintptr_t)uOther, &uThreads[uThread]));
	}
	uint uOpen = 4, uWrong = 0;
	while(uOpen)
	{
		const uint uReady = Channel::Wait(uChannels, uOpen, TIMEOUT);
		if(uReady == CHANNEL_WAIT_NONE)
		{
			break;
		}
		uint uMessage = 0, uBytes = sizeof(uMessage);
		if(Channel::Receive(uChannels[uReady], &uMessage, &uBytes, NULL, NULL, 0) == CHANNEL_OK)
		{
			uWrong += (uMessage != uNext[uReady]) ? 1 : 0;
			uNext[uReady]++;
		}
		else{ //Closed: the last one takes its place.
			uWrong += (uNext[uReady] != MESSAGES) ? 1 : 0;
			Channel::Close(uChannels[uReady]);
			uOpen--;
			uChannels[uReady] = uChannels[uOpen];
			uNext[uReady] = uNext[uOpen];
		}
	}
	CHECK(uOpen == 0 && uWrong == 0);
	for(uint uThread = 0; uThread < 4; uThread++)
	{
		int iExitCode;
		(void)WaitThread(uThreads[uThread], TIMEOUT, &iExitCode);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
//Watches of directories.

#define WATCHED		"C:\\WatchTest"

//Is the next event this one?
static bool IsEvent(uint uWatch, uint uAction, const char *sName)
{
	SYSFILEEVENT Event;
	if(!FileSystem::NextChange(uWatch, &Event, 0))
	{
		return false;
	}
	if(Event.uAction == uAction && strcmp(Event.sName, sName) == 0)
	{
		return true;
	}
	printf("Got %u [%s]\n", Event.uAction, Event.sName);
	return false;
}

static void TestWatches(void)
{
	(void)FileSystem::DeleteTree(WATCHED);
	CHECK(FileSystem::Watch(WATCHED) == 0); //Not there.
	CHECK(FileSystem::CreateDirectory(WATCHED));
	const uint uWatch = FileSystem::Watch("c:/watchtest/"); //Written in another way.
	const uint uTree = FileSystem::Watch(WATCHED, FILEWATCH_SUBTREE);
	CHECK(uWatch && uTree);
	CHECK(!FileSystem::HasChanged(uWatch));

	File Out;
	CHECK(Out.Open(WATCHED "\\a.txt", FILE_WRITE | FILE_CREATE));
	CHECK(IsEvent(uWatch, FILEEVENT_ADDED, "a.txt"));
	CHECK(Out.Write("one", 3) == 3);
	CHECK(Out.Write("two", 3) == 3);
	Out.Close();
	CHECK(IsEvent(uWatch, FILEEVENT_CHANGED, "a.txt")); //Twice in a row is once.
	CHECK(!FileSystem::HasChanged(uWatch));

	CHECK(FileSystem::Rename(WATCHED "\\a.txt", WATCHED "\\b.txt"));
	CHECK(IsEvent(uWatch, FILEEVENT_RENAMED_FROM, "a.txt"));
	CHECK(IsEvent(uWatch, FILEEVENT_RENAMED_TO, "b.txt"));
	CHECK(FileSystem::DeleteFile(WATCHED "\\b.txt"));
	CHECK(IsEvent(uWatch, FILEEVENT_REMOVED, "b.txt"));

	//Below a directory in it, only for the watch of the tree.
	CHECK(FileSystem::CreateDirectory(WATCHED "\\Sub"));
	CHECK(IsEvent(uWatch, FILEEVENT_ADDED, "Sub"));
	CHECK(FileSystem::CreateDirectory(WATCHED "\\Sub\\Deeper"));
	CHECK(!FileSystem::HasChanged(uWatch));
	uint uChannels[2] = { uWatch, uTree };
	CHECK(Channel::Wait(uChannels, 2, 0) == 1);
	CHECK(FileSystem::HasChanged(uTree));

	//Too many.
	for(uint uFile = 0; uFile < FILEWATCH_MAX_QUEUED; uFile++)
	{
		char sPath[64];
		snprintf(sPath, sizeof(sPath), WATCHED "\\Sub\\Deeper\\%u", uFile);
		CHECK(FileSystem::CreateDirectory(sPath));
	}
	CHECK(FileSystem::CreateDirectory(WATCHED "\\Sub\\Deeper\\last"));
	SYSFILEEVENT Event;
	uint uCount = 0;
	while(FileSystem::NextChange(uTree, &Event, 0))
	{
		uCount++;
	}
	CHECK(uCount == FILEWATCH_MAX_QUEUED + 1 && Event.uAction == FILEEVENT_OVERFLOW);

	CHECK(FileSystem::DeleteTree(WATCHED));
	bool bGone = false;
	while(FileSystem::NextChange(uWatch, &Event, 0))
	{
		bGone = (Event.uAction == FILEEVENT_GONE);
	}
	CHECK(bGone);
	FileSystem::StopWatching(uWatch);
	FileSystem::StopWatching(uTree);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	const char *sArguments = GetArguments();
	char sWhat[32];
	if(NextArgument(&sArguments, sWhat, sizeof(sWhat)))
	{
		if(strcmp(sWhat, "worker") == 0)
		{
			return Worker();
		}
		Access(sWhat);
		return SURVIVED;
	}
	TestMessages();
	TestHandles();
	TestShared();
	TestProcesses();
	TestThreads();
	TestWatches();
	printf("%u tests, %u failed\n", guTests, guFailed);
	return guFailed ? 1 : 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
