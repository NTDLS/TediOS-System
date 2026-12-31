////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _IPC_CPP_
#define _IPC_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"

#include "Ipc.h"
#include "../Drivers/Timer.H"
#include "Images.h"
#include "Loader.H"
#include "Paging.H"
#include "MemoryManager.h"
#include "VirtualMemory.h"
#include "../FileSystems/FileManager.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

struct _tag_Shared {
	uint uRefs;			//Handles and mappings.
	uint uPages;
	void *pPages[];
};
typedef struct _tag_Shared SHARED;

struct _tag_Message;

//A handle: one end of a channel, or a use of shared memory.
typedef struct _tag_Handle {
	uint uId;
	uint uOwnerId;					//The process, 0 while it is in a message.
	SHARED *pShared;				//NULL for a channel.
	struct _tag_Handle *pPeer;		//The other end of the channel, NULL once that is closed.
	struct _tag_Message *pFirst;	//What was not received yet, in the order in which it was sent.
	struct _tag_Message *pLast;
	uint uMessages;
	uint uBytes;					//Of those messages.
	uint uChannels;					//Channels in those messages.
	char *sWatch;					//Of a watch: the directory. Its channel has no other end, the kernel sends to it.
	uint uWatchFlags;				//FILEWATCH_*
	struct _tag_Handle *pNext;		//All handles.
} HANDLE;

typedef struct _tag_Message {
	struct _tag_Message *pNext;
	byte *pData;
	uint uBytes;
	uint uHandles;
	HANDLE *pHandles[];
} MESSAGE;

static MUTEX gIpcLock;			//For all of this. The lock of a process can be held while it is taken, not the other way around.
static WAITQUEUE gIpcChanged;	//Every change wakes all that wait, which then look again. So nothing that they look at has to stay.
static HANDLE *gHandles;
static uint gNextHandle = 1;
static uint gWatches;			//How many handles are watches.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A handle of the process that calls, NULL if it has none with that id.
static HANDLE *Find(uint uId)
{
	const uint uOwnerId = CurrentProcessId();
	for(HANDLE *pHandle = gHandles; pHandle; pHandle = pHandle->pNext)
	{
		if(pHandle->uId == uId && pHandle->uOwnerId == uOwnerId && uOwnerId)
		{
			return pHandle;
		}
	}
	return NULL;
}

static HANDLE *FindChannel(uint uId)
{
	HANDLE *pHandle = Find(uId);
	return (pHandle && !pHandle->pShared) ? pHandle : NULL;
}

//Can the process that calls create this many more?
static bool HasRoomForHandles(uint uCount)
{
	const uint uOwnerId = CurrentProcessId();
	for(const HANDLE *pHandle = gHandles; pHandle; pHandle = pHandle->pNext)
	{
		uCount += (pHandle->uOwnerId == uOwnerId) ? 1 : 0;
	}
	return uCount <= HANDLE_MAX_OWNED;
}

static void Link(HANDLE *pHandle)
{
	pHandle->uId = gNextHandle++;
	pHandle->pNext = gHandles;
	gHandles = pHandle;
}

static void Unlink(HANDLE *pHandle)
{
	HANDLE **ppLink = &gHandles;
	while(*ppLink != pHandle)
	{
		ppLink = &(*ppLink)->pNext;
	}
	*ppLink = pHandle->pNext;
}

static void Deref(SHARED *pShared)
{
	if(--pShared->uRefs == 0)
	{
		for(uint uPage = 0; uPage < pShared->uPages; uPage++)
		{
			Mem->Free(pShared->pPages[uPage]);
		}
		free(pShared);
	}
}

//Closes a handle that was unlinked, and those in its messages, and so on. In a list and not by calling itself: the chain can be long.
static void Destroy(HANDLE *pDead)
{
	pDead->pNext = NULL;
	while(pDead)
	{
		HANDLE *pHandle = pDead;
		pDead = pHandle->pNext;
		if(pHandle->pShared)
		{
			Deref(pHandle->pShared);
		}
		if(pHandle->pPeer)
		{
			pHandle->pPeer->pPeer = NULL;
		}
		if(pHandle->sWatch)
		{
			free(pHandle->sWatch);
			gWatches--;
		}
		while(pHandle->pFirst)
		{
			MESSAGE *pMessage = pHandle->pFirst;
			pHandle->pFirst = pMessage->pNext;
			for(uint uHandle = 0; uHandle < pMessage->uHandles; uHandle++)
			{
				HANDLE *pInside = pMessage->pHandles[uHandle];
				Unlink(pInside);
				pInside->pNext = pDead;
				pDead = pInside;
			}
			free(pMessage->pData);
			free(pMessage);
		}
		free(pHandle);
	}
}

//Waits for a change, with the lock, which it gives back for that. False when the time is up or the process is being terminated.
static bool WaitForChange(uint uStart, uint uTimeout)
{
	const uint uSeen = gIpcChanged.uGeneration;
	const uint uPassed = GetTickCount() - uStart;
	if(uTimeout != WAIT_FOREVER && uPassed >= uTimeout)
	{
		return false;
	}
	Scheduler::Unlock(&gIpcLock);
	const bool bKilled
		= Scheduler::Wait(&gIpcChanged, uSeen, (uTimeout == WAIT_FOREVER) ? WAIT_FOREVER : uTimeout - uPassed, true) == WAKE_KILLED;
	Scheduler::Lock(&gIpcLock);
	return !bKilled;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Ipc::CreateChannel(uint *pTwo)
{
	HANDLE *pFirst = (HANDLE *)calloc(1, sizeof(HANDLE));
	HANDLE *pSecond = (HANDLE *)calloc(1, sizeof(HANDLE));
	uint uFirst, uSecond;
	{
		MutexGuard Guard(&gIpcLock);
		if(!pFirst || !pSecond || !HasRoomForHandles(2))
		{
			if(pFirst)
			{
				free(pFirst);
			}
			if(pSecond)
			{
				free(pSecond);
			}
			return false;
		}
		pFirst->uOwnerId = pSecond->uOwnerId = CurrentProcessId();
		pFirst->pPeer = pSecond;
		pSecond->pPeer = pFirst;
		Link(pFirst);
		Link(pSecond);
		uFirst = pFirst->uId;
		uSecond = pSecond->uId;
	}
	pTwo[0] = uFirst; //Without the lock: this is memory of the process.
	pTwo[1] = uSecond;
	return true;
}

uint Ipc::Start(const char *sPath, const char *sArguments, uint *pChannel, uint *pId, const char *sDirectory)
{
	uint uTwo[2];
	if(!CreateChannel(uTwo))
	{
		return PROCESS_NO_MEMORY;
	}
	uint uId = 0;
	const uint uResult = StartApplication(sPath, sArguments, &uId, false, NULL, NULL, INPUT_NONE, uTwo[1], sDirectory);
	if(uResult != PROCESS_EXITED)
	{
		(void)Close(uTwo[0]);
		(void)Close(uTwo[1]);
		return uResult;
	}
	*pChannel = uTwo[0];
	*pId = uId;
	return PROCESS_EXITED;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The message with its handles, which are taken from the process. All or nothing. Returns CHANNEL_*.
static uint Queue(HANDLE *pFrom, byte *pData, uint uBytes, const uint *pIds, uint uHandles)
{
	HANDLE *pTo = pFrom->pPeer;
	MESSAGE *pMessage = (MESSAGE *)malloc(sizeof(MESSAGE) + uHandles * sizeof(HANDLE *));
	if(!pMessage)
	{
		return CHANNEL_NO_MEMORY;
	}

	//First check all of them, and make the new handles for shared memory.
	uint uResult = CHANNEL_OK;
	uint uDone = 0;
	for(; uDone < uHandles && uResult == CHANNEL_OK; uDone++)
	{
		HANDLE *pHandle = Find(pIds[uDone]);
		pMessage->pHandles[uDone] = NULL;
		if(!pHandle || (!pHandle->pShared && (pHandle == pFrom || pHandle == pTo || pHandle->uChannels)))
		{
			uResult = CHANNEL_INVALID;
		}
		else if(pHandle->pShared)
		{
			HANDLE *pCopy = (HANDLE *)calloc(1, sizeof(HANDLE));
			if(pCopy)
			{
				pCopy->pShared = pHandle->pShared;
				pMessage->pHandles[uDone] = pCopy;
			}
			else{
				uResult = CHANNEL_NO_MEMORY;
			}
		}
		else{
			for(uint uOther = 0; uOther < uDone; uOther++) //A channel can only move once.
			{
				uResult = (pIds[uOther] == pIds[uDone]) ? CHANNEL_INVALID : uResult;
			}
			pMessage->pHandles[uDone] = pHandle;
		}
	}
	if(uResult != CHANNEL_OK)
	{
		for(uint uHandle = 0; uHandle < uDone; uHandle++)
		{
			if(pMessage->pHandles[uHandle] && pMessage->pHandles[uHandle]->pShared)
			{
				free(pMessage->pHandles[uHandle]);
			}
		}
		free(pMessage);
		return uResult;
	}

	for(uint uHandle = 0; uHandle < uHandles; uHandle++)
	{
		HANDLE *pHandle = pMessage->pHandles[uHandle];
		if(pHandle->pShared)
		{
			pHandle->pShared->uRefs++;
			Link(pHandle);
		}
		else{
			pHandle->uOwnerId = 0;
			pTo->uChannels++;
		}
	}
	pMessage->pNext = NULL;
	pMessage->pData = pData;
	pMessage->uBytes = uBytes;
	pMessage->uHandles = uHandles;
	if(pTo->pFirst)
	{
		pTo->pLast->pNext = pMessage;
	}
	else{
		pTo->pFirst = pMessage;
	}
	pTo->pLast = pMessage;
	pTo->uMessages++;
	pTo->uBytes += uBytes;
	return CHANNEL_OK;
}

uint Ipc::Send(uint uChannel, byte *pData, uint uBytes, const uint *pHandles, uint uHandles, uint uTimeout)
{
	MutexGuard Guard(&gIpcLock);
	const uint uStart = GetTickCount();
	for(;;)
	{
		HANDLE *pFrom = FindChannel(uChannel); //Again after a wait: another thread can have closed it.
		if(!pFrom)
		{
			return CHANNEL_INVALID;
		}
		const HANDLE *pTo = pFrom->pPeer;
		if(!pTo)
		{
			return CHANNEL_CLOSED;
		}
		if(pTo->uMessages < CHANNEL_MAX_MESSAGES && pTo->uBytes + uBytes <= CHANNEL_MAX_QUEUED)
		{
			const uint uResult = Queue(pFrom, pData, uBytes, pHandles, uHandles);
			if(uResult == CHANNEL_OK)
			{
				Scheduler::WakeAll(&gIpcChanged);
			}
			return uResult;
		}
		if(!WaitForChange(uStart, uTimeout))
		{
			return CHANNEL_TIMEOUT;
		}
	}
}

uint Ipc::Receive(uint uChannel, IPCRECEIVED *pOut, uint uTimeout)
{
	MutexGuard Guard(&gIpcLock);
	const uint uStart = GetTickCount();
	for(;;)
	{
		HANDLE *pTo = FindChannel(uChannel);
		if(!pTo)
		{
			return CHANNEL_INVALID;
		}
		MESSAGE *pMessage = pTo->pFirst;
		if(pMessage)
		{
			const bool bFits = pMessage->uBytes <= pOut->uBytes && pMessage->uHandles <= pOut->uHandles;
			pOut->uBytes = pMessage->uBytes;
			pOut->uHandles = pMessage->uHandles;
			if(!bFits)
			{
				return CHANNEL_TOO_SMALL;
			}
			for(uint uHandle = 0; uHandle < pMessage->uHandles; uHandle++)
			{
				HANDLE *pHandle = pMessage->pHandles[uHandle];
				pHandle->uOwnerId = CurrentProcessId();
				pTo->uChannels -= pHandle->pShared ? 0 : 1;
				pOut->uHandle[uHandle] = pHandle->uId;
			}
			pOut->pData = pMessage->pData;
			pTo->pFirst = pMessage->pNext;
			pTo->uMessages--;
			pTo->uBytes -= pMessage->uBytes;
			free(pMessage);
			Scheduler::WakeAll(&gIpcChanged); //There is room again.
			return CHANNEL_OK;
		}
		if(!pTo->pPeer && !pTo->sWatch)
		{
			return CHANNEL_CLOSED;
		}
		if(!WaitForChange(uStart, uTimeout))
		{
			return CHANNEL_TIMEOUT;
		}
	}
}

uint Ipc::Wait(const uint *pChannels, uint uCount, uint uTimeout)
{
	MutexGuard Guard(&gIpcLock);
	const uint uStart = GetTickCount();
	for(;;)
	{
		for(uint uChannel = 0; uChannel < uCount; uChannel++)
		{
			const HANDLE *pHandle = FindChannel(pChannels[uChannel]);
			if(!pHandle)
			{
				return CHANNEL_WAIT_NONE;
			}
			if(pHandle->pFirst || (!pHandle->pPeer && !pHandle->sWatch))
			{
				return uChannel;
			}
		}
		if(!WaitForChange(uStart, uTimeout))
		{
			return CHANNEL_WAIT_NONE;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Watches of directories.

uint Ipc::CreateWatch(const char *sPath, uint uFlags)
{
	HANDLE *pHandle = (HANDLE *)calloc(1, sizeof(HANDLE));
	char *sCopy = (char *)malloc(strlen(sPath) + 1);
	MutexGuard Guard(&gIpcLock);
	if(!pHandle || !sCopy || !HasRoomForHandles(1))
	{
		if(pHandle)
		{
			free(pHandle);
		}
		if(sCopy)
		{
			free(sCopy);
		}
		return 0;
	}
	strcpy(sCopy, sPath);
	pHandle->sWatch = sCopy;
	pHandle->uWatchFlags = uFlags;
	pHandle->uOwnerId = CurrentProcessId();
	Link(pHandle);
	gWatches++;
	return pHandle->uId;
}

bool Ipc::HasWatches(void)
{
	return AtomicLoad(&gWatches) != 0;
}

//Is sStart the start of sPath? Like the file system, only A to Z have two cases.
static bool StartsWith(const char *sPath, const char *sStart)
{
	for(; *sStart; sPath++, sStart++)
	{
		const char cPath = (*sPath >= 'a' && *sPath <= 'z') ? *sPath - 'a' + 'A' : *sPath;
		const char cStart = (*sStart >= 'a' && *sStart <= 'z') ? *sStart - 'a' + 'A' : *sStart;
		if(cPath != cStart)
		{
			return false;
		}
	}
	return true;
}

//Where sPath continues below the directory sDirectory, NULL if it is not in it. Only the root ends with a backslash.
static const char *Below(const char *sPath, const char *sDirectory)
{
	const size_t uLength = strlen(sDirectory);
	if(!StartsWith(sPath, sDirectory))
	{
		return NULL;
	}
	if(sDirectory[uLength - 1] == '\\')
	{
		return sPath[uLength] ? sPath + uLength : NULL;
	}
	return (sPath[uLength] == '\\') ? sPath + uLength + 1 : NULL;
}

//Is a name without a directory in it?
static bool IsDirectlyIn(const char *sName)
{
	while(*sName && *sName != '\\')
	{
		sName++;
	}
	return *sName == '\0';
}

//Appends an event to a watch, with gIpcLock. The same one twice in a row is once: a file that is written in many pieces
//	does not fill the queue.
static void Post(HANDLE *pTo, uint uAction, const char *sName)
{
	const uint uBytes = (uint)(2 * sizeof(uint) + strlen(sName) + 1);
	const SYSFILEEVENT *pLast = pTo->pFirst ? (const SYSFILEEVENT *)pTo->pLast->pData : NULL;
	if(pLast && (pLast->uAction == FILEEVENT_OVERFLOW || (pLast->uAction == uAction && strcmp(pLast->sName, sName) == 0)))
	{
		return;
	}
	if(pTo->uMessages >= FILEWATCH_MAX_QUEUED && uAction != FILEEVENT_GONE && uAction != FILEEVENT_OVERFLOW)
	{
		Post(pTo, FILEEVENT_OVERFLOW, ""); //Once: after it, nothing is appended.
		return;
	}
	MESSAGE *pMessage = (MESSAGE *)calloc(1, sizeof(MESSAGE));
	SYSFILEEVENT *pEvent = (SYSFILEEVENT *)calloc(1, uBytes);
	if(!pMessage || !pEvent)
	{
		if(pMessage)
		{
			free(pMessage);
		}
		if(pEvent)
		{
			free(pEvent);
		}
		return;
	}
	pEvent->uAction = uAction;
	strcpy(pEvent->sName, sName);
	pMessage->pData = (byte *)pEvent;
	pMessage->uBytes = uBytes;
	if(pTo->pFirst)
	{
		pTo->pLast->pNext = pMessage;
	}
	else{
		pTo->pFirst = pMessage;
	}
	pTo->pLast = pMessage;
	pTo->uMessages++;
	pTo->uBytes += uBytes;
}

void Ipc::PostFileEvent(uint uAction, const char *sPath)
{
	const bool bGoes = (uAction == FILEEVENT_REMOVED || uAction == FILEEVENT_RENAMED_FROM);
	bool bPosted = false;
	MutexGuard Guard(&gIpcLock);
	for(HANDLE *pHandle = gHandles; pHandle; pHandle = pHandle->pNext)
	{
		if(!pHandle->sWatch)
		{
			continue;
		}
		//The watched directory itself, or one that it is in?
		const bool bItself = StartsWith(sPath, pHandle->sWatch) && strlen(sPath) == strlen(pHandle->sWatch);
		if(bGoes && (bItself || Below(pHandle->sWatch, sPath)))
		{
			Post(pHandle, FILEEVENT_GONE, "");
			bPosted = true;
			continue;
		}
		const char *sName = Below(sPath, pHandle->sWatch);
		if(!sName || (!(pHandle->uWatchFlags & FILEWATCH_SUBTREE) && !IsDirectlyIn(sName)))
		{
			continue;
		}
		Post(pHandle, uAction, sName);
		bPosted = true;
	}
	if(bPosted)
	{
		Scheduler::WakeAll(&gIpcChanged);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Ipc::CreateShared(uintptr_t uBytes)
{
	if(uBytes == 0 || uBytes > SHARED_MAX_BYTES)
	{
		return 0;
	}
	const uint uPages = (uint)((uBytes + MEMORY_PAGE_SIZE - 1) / MEMORY_PAGE_SIZE);
	if(!Paging_HasFreeMemory((ui64)uPages * MEMORY_PAGE_SIZE))
	{
		MutexGuard Guard(&gStorageLock);
		while(!Paging_HasFreeMemory((ui64)uPages * MEMORY_PAGE_SIZE))
		{
			if(!Images::FreeUnused())
			{
				return 0;
			}
		}
	}

	SHARED *pShared = (SHARED *)malloc(sizeof(SHARED) + uPages * sizeof(void *));
	HANDLE *pHandle = (HANDLE *)calloc(1, sizeof(HANDLE));
	if(!pShared || !pHandle)
	{
		if(pShared)
		{
			free(pShared);
		}
		if(pHandle)
		{
			free(pHandle);
		}
		return 0;
	}
	pShared->uRefs = 1;
	pShared->uPages = 0;
	while(pShared->uPages < uPages) //They are zeroed.
	{
		void *pPage = Mem->AllocPage(MEMORY_PAGE_ATTRIB_PROCESS);
		if(!pPage)
		{
			break;
		}
		pShared->pPages[pShared->uPages++] = pPage;
	}

	MutexGuard Guard(&gIpcLock);
	if(pShared->uPages < uPages || !HasRoomForHandles(1))
	{
		Deref(pShared);
		free(pHandle);
		return 0;
	}
	pHandle->pShared = pShared;
	pHandle->uOwnerId = CurrentProcessId();
	Link(pHandle);
	return pHandle->uId;
}

uintptr_t Ipc::Map(uint uShared, uint uAccess)
{
	if(uAccess != MEMORYACCESS_READ && uAccess != MEMORYACCESS_WRITE)
	{
		return 0;
	}
	SHARED *pShared;
	{
		MutexGuard Guard(&gIpcLock);
		const HANDLE *pHandle = Find(uShared);
		if(!pHandle || !pHandle->pShared)
		{
			return 0;
		}
		pShared = pHandle->pShared;
		pShared->uRefs++; //For the mapping.
	}
	const uintptr_t uAddress = VirtualMemory::MapShared(pShared, uAccess);
	if(!uAddress)
	{
		ReleaseShared(pShared);
	}
	return uAddress;
}

uintptr_t Ipc::SharedSize(uint uShared)
{
	MutexGuard Guard(&gIpcLock);
	const HANDLE *pHandle = Find(uShared);
	return (pHandle && pHandle->pShared) ? (uintptr_t)pHandle->pShared->uPages * MEMORY_PAGE_SIZE : 0;
}

uint Ipc::DuplicateShared(uint uShared)
{
	HANDLE *pCopy = (HANDLE *)calloc(1, sizeof(HANDLE));
	if(!pCopy)
	{
		return 0;
	}
	MutexGuard Guard(&gIpcLock);
	const HANDLE *pHandle = Find(uShared);
	if(!pHandle || !pHandle->pShared || !HasRoomForHandles(1))
	{
		free(pCopy);
		return 0;
	}
	pCopy->pShared = pHandle->pShared;
	pCopy->pShared->uRefs++;
	pCopy->uOwnerId = CurrentProcessId();
	Link(pCopy);
	return pCopy->uId;
}

bool Ipc::Close(uint uHandle)
{
	MutexGuard Guard(&gIpcLock);
	HANDLE *pHandle = Find(uHandle);
	if(!pHandle)
	{
		return false;
	}
	Unlink(pHandle);
	Destroy(pHandle);
	Scheduler::WakeAll(&gIpcChanged);
	return true;
}

void *const *Ipc::SharedPages(struct _tag_Shared *pShared, uint *pCount)
{
	*pCount = pShared->uPages;
	return pShared->pPages;
}

void Ipc::ReleaseShared(struct _tag_Shared *pShared)
{
	MutexGuard Guard(&gIpcLock);
	Deref(pShared);
}

bool Ipc::Give(uint uHandle, uint uProcessId)
{
	MutexGuard Guard(&gIpcLock);
	HANDLE *pHandle = Find(uHandle);
	if(pHandle)
	{
		pHandle->uOwnerId = uProcessId;
	}
	return pHandle != NULL;
}

void Ipc::CloseProcess(uint uProcessId)
{
	MutexGuard Guard(&gIpcLock);
	bool bClosed = false;
	for(HANDLE *pHandle = gHandles; pHandle; )
	{
		if(pHandle->uOwnerId == uProcessId)
		{
			Unlink(pHandle);
			Destroy(pHandle);
			bClosed = true;
			pHandle = gHandles; //Destroy() can have taken others.
		}
		else{
			pHandle = pHandle->pNext;
		}
	}
	if(bClosed)
	{
		Scheduler::WakeAll(&gIpcChanged);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
