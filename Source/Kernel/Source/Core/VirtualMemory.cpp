////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _VIRTUALMEMORY_CPP_
#define _VIRTUALMEMORY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"

#include "VirtualMemory.h"
#include "Images.h"
#include "Ipc.h"
#include "Paging.H"
#include "Locks.h"
#include "MemoryManager.h"
#include "../FileSystems/FileManager.h"

#define MAX_REGIONS		0x10000u	//Of one process, so that it can not use up the memory of the kernel.

typedef struct _tag_Region {
	uintptr_t uStart;
	uintptr_t uEnd;					//Behind its last page.
	struct _tag_Shared *pShared;	//The shared memory that is mapped there, NULL for memory of the process.
	struct _tag_Region *pNext;		//In the order of their addresses.
} REGION;

////////////////////////////////////////////////////////////////////////////////////////////////////////

//The end of a range of whole pages in the room for reserved memory. False if it is not one.
static bool RangeEnd(uintptr_t uAddress, uintptr_t uBytes, uintptr_t *pEnd)
{
	if(uAddress % MEMORY_PAGE_SIZE || uAddress < PROCESS_MEMORY_ADDRESS || uAddress >= PROCESS_MEMORY_LIMIT || uBytes == 0
		|| uBytes > PROCESS_MEMORY_LIMIT - uAddress)
	{
		return false;
	}
	*pEnd = uAddress + (uBytes + MEMORY_PAGE_SIZE - 1) / MEMORY_PAGE_SIZE * MEMORY_PAGE_SIZE;
	return true;
}

//Is all of it reserved? Regions can touch each other.
static bool IsReserved(const PROCESS *pProcess, uintptr_t uStart, uintptr_t uEnd)
{
	for(const REGION *pRegion = pProcess->pRegions; pRegion && pRegion->uStart <= uStart; pRegion = pRegion->pNext)
	{
		if(pRegion->uEnd > uStart)
		{
			uStart = pRegion->uEnd;
			if(uStart >= uEnd)
			{
				return true;
			}
		}
	}
	return false;
}

//The shared memory in a range, NULL if there is none.
static const REGION *SharedIn(const PROCESS *pProcess, uintptr_t uStart, uintptr_t uEnd)
{
	for(const REGION *pRegion = pProcess->pRegions; pRegion && pRegion->uStart < uEnd; pRegion = pRegion->pNext)
	{
		if(pRegion->pShared && pRegion->uEnd > uStart)
		{
			return pRegion;
		}
	}
	return NULL;
}

//A new region in the first gap that it fits in, or at uAt if that is not 0. NULL if there is no room. The caller has the lock of the process.
static REGION *Insert(PROCESS *pProcess, uintptr_t uAt, uintptr_t uBytes, uintptr_t uAlignment)
{
	if(pProcess->uRegions >= MAX_REGIONS)
	{
		return NULL;
	}
	uintptr_t uStart = uAt ? uAt : (PROCESS_MEMORY_ADDRESS + uAlignment - 1) & ~(uAlignment - 1);
	REGION **ppLink = &pProcess->pRegions;
	while(*ppLink && (*ppLink)->uStart < uStart + uBytes)
	{
		if((*ppLink)->uEnd > uStart)
		{
			if(uAt)
			{
				return NULL;
			}
			uStart = ((*ppLink)->uEnd + uAlignment - 1) & ~(uAlignment - 1);
		}
		ppLink = &(*ppLink)->pNext;
	}
	if(uStart >= PROCESS_MEMORY_LIMIT || uBytes > PROCESS_MEMORY_LIMIT - uStart)
	{
		return NULL;
	}

	REGION *pRegion = (REGION *)malloc(sizeof(REGION));
	if(!pRegion)
	{
		return NULL;
	}
	pRegion->uStart = uStart;
	pRegion->uEnd = uStart + uBytes;
	pRegion->pShared = NULL;
	pRegion->pNext = *ppLink;
	*ppLink = pRegion;
	pProcess->uRegions++;
	return pRegion;
}

uintptr_t VirtualMemory::Reserve(uintptr_t uAt, uintptr_t uBytes, uintptr_t uAlignment)
{
	const uintptr_t uRoom = PROCESS_MEMORY_LIMIT - PROCESS_MEMORY_ADDRESS;
	uAlignment = uAlignment ? uAlignment : MEMORY_PAGE_SIZE;
	if(uAlignment < MEMORY_PAGE_SIZE || (uAlignment & (uAlignment - 1)) || uAlignment > uRoom || uBytes == 0 || uBytes > uRoom)
	{
		return 0;
	}
	uBytes = (uBytes + MEMORY_PAGE_SIZE - 1) / MEMORY_PAGE_SIZE * MEMORY_PAGE_SIZE;
	uintptr_t uEnd;
	if(uAt && (uAt % uAlignment || !RangeEnd(uAt, uBytes, &uEnd)))
	{
		return 0;
	}

	PROCESS *pProcess = CurrentProcess();
	MutexGuard Guard(&pProcess->Lock);
	const REGION *pRegion = Insert(pProcess, uAt, uBytes, uAlignment);
	return pRegion ? pRegion->uStart : 0;
}

uintptr_t VirtualMemory::MapShared(struct _tag_Shared *pShared, uint uAccess)
{
	uint uPages;
	void *const *ppPages = Ipc::SharedPages(pShared, &uPages);
	PROCESS *pProcess = CurrentProcess();
	MutexGuard Guard(&pProcess->Lock);
	REGION *pRegion = Insert(pProcess, 0, (uintptr_t)uPages * MEMORY_PAGE_SIZE, MEMORY_PAGE_SIZE);
	if(!pRegion)
	{
		return 0;
	}
	if(!Paging_MapPages(pProcess->pDirectory, pRegion->uStart, ppPages, uPages, uAccess))
	{
		for(REGION **ppLink = &pProcess->pRegions; *ppLink; ppLink = &(*ppLink)->pNext)
		{
			if(*ppLink == pRegion)
			{
				*ppLink = pRegion->pNext;
				break;
			}
		}
		pProcess->uRegions--;
		free(pRegion);
		return 0;
	}
	pRegion->pShared = pShared;
	pProcess->uCommittedPages += uPages;
	return pRegion->uStart;
}

bool VirtualMemory::Commit(uintptr_t uAddress, uintptr_t uBytes, uint uAccess)
{
	uintptr_t uEnd;
	if(uAccess > MEMORYACCESS_WRITE || !RangeEnd(uAddress, uBytes, &uEnd))
	{
		return false;
	}
	PROCESS *pProcess = CurrentProcess();
	bool bAgain;
	bool bOK;
	do
	{
		{
			MutexGuard Guard(&pProcess->Lock);
			if(!IsReserved(pProcess, uAddress, uEnd) || SharedIn(pProcess, uAddress, uEnd))
			{
				return false;
			}
			uint uAdded;
			bOK = Paging_Commit(pProcess->pDirectory, uAddress, uEnd, uAccess, &uAdded);
			pProcess->uCommittedPages += uAdded;
		}
		bAgain = false;
		if(!bOK)
		{
			MutexGuard Guard(&gStorageLock); //Without the other lock, as in GrowProcessHeap().
			bAgain = Images::FreeUnused();
		}
	} while(bAgain);
	return bOK;
}

bool VirtualMemory::Decommit(uintptr_t uAddress, uintptr_t uBytes)
{
	uintptr_t uEnd;
	if(!RangeEnd(uAddress, uBytes, &uEnd))
	{
		return false;
	}
	PROCESS *pProcess = CurrentProcess();
	MutexGuard Guard(&pProcess->Lock);
	if(!IsReserved(pProcess, uAddress, uEnd) || SharedIn(pProcess, uAddress, uEnd))
	{
		return false;
	}
	pProcess->uCommittedPages -= Paging_Decommit(pProcess->pDirectory, uAddress, uEnd);
	return true;
}

bool VirtualMemory::Protect(uintptr_t uAddress, uintptr_t uBytes, uint uAccess)
{
	uintptr_t uEnd;
	if(uAccess > MEMORYACCESS_WRITE || !RangeEnd(uAddress, uBytes, &uEnd))
	{
		return false;
	}
	PROCESS *pProcess = CurrentProcess();
	MutexGuard Guard(&pProcess->Lock);
	return IsReserved(pProcess, uAddress, uEnd) && Paging_Protect(pProcess->pDirectory, uAddress, uEnd, uAccess);
}

bool VirtualMemory::Release(uintptr_t uAddress, uintptr_t uBytes)
{
	uintptr_t uEnd;
	if(!RangeEnd(uAddress, uBytes, &uEnd))
	{
		return false;
	}
	PROCESS *pProcess = CurrentProcess();
	MutexGuard Guard(&pProcess->Lock);
	if(!IsReserved(pProcess, uAddress, uEnd))
	{
		return false;
	}

	//Shared memory only goes as a whole, on its own.
	const REGION *pShared = SharedIn(pProcess, uAddress, uEnd);
	if(pShared)
	{
		if(pShared->uStart != uAddress || pShared->uEnd != uEnd)
		{
			return false;
		}
		Paging_UnmapPages(pProcess->pDirectory, uAddress, uEnd);
		pProcess->uCommittedPages -= (uint)((uEnd - uAddress) / MEMORY_PAGE_SIZE);
		REGION **ppLink = &pProcess->pRegions;
		while(*ppLink != pShared)
		{
			ppLink = &(*ppLink)->pNext;
		}
		REGION *pRegion = *ppLink;
		*ppLink = pRegion->pNext;
		pProcess->uRegions--;
		Ipc::ReleaseShared(pRegion->pShared);
		free(pRegion);
		return true;
	}

	//The middle of a region can go, then it becomes two. The memory for the second one first, so that this can not stop half way.
	REGION *pRest = (REGION *)malloc(sizeof(REGION));
	if(!pRest)
	{
		return false;
	}
	pProcess->uCommittedPages -= Paging_Decommit(pProcess->pDirectory, uAddress, uEnd);
	REGION **ppLink = &pProcess->pRegions;
	while(*ppLink && (*ppLink)->uStart < uEnd)
	{
		REGION *pRegion = *ppLink;
		if(pRegion->uEnd <= uAddress)
		{
			ppLink = &pRegion->pNext;
		}
		else if(pRegion->uStart < uAddress && pRegion->uEnd > uEnd)
		{
			pRest->uStart = uEnd;
			pRest->uEnd = pRegion->uEnd;
			pRest->pShared = NULL;
			pRest->pNext = pRegion->pNext;
			pRegion->uEnd = uAddress;
			pRegion->pNext = pRest;
			pProcess->uRegions++;
			pRest = NULL;
			break;
		}
		else if(pRegion->uStart < uAddress)
		{
			pRegion->uEnd = uAddress;
			ppLink = &pRegion->pNext;
		}
		else if(pRegion->uEnd > uEnd)
		{
			pRegion->uStart = uEnd;
		}
		else{
			*ppLink = pRegion->pNext;
			pProcess->uRegions--;
			free(pRegion);
		}
	}
	if(pRest)
	{
		free(pRest);
	}
	return true;
}

void VirtualMemory::FreeList(PROCESS *pProcess)
{
	while(pProcess->pRegions)
	{
		REGION *pRegion = pProcess->pRegions;
		pProcess->pRegions = pRegion->pNext;
		if(pRegion->pShared)
		{
			Ipc::ReleaseShared(pRegion->pShared);
		}
		free(pRegion);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
