////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _VIRTUALMEMORY_CPP_
#define _VIRTUALMEMORY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"

#include "VirtualMemory.h"
#include "Images.h"
#include "Paging.H"
#include "Locks.h"
#include "MemoryManager.h"
#include "../FileSystems/FileManager.h"

#define MAX_REGIONS		0x10000u	//Of one process, so that it can not use up the memory of the kernel.

typedef struct _tag_Region {
	uintptr_t uStart;
	uintptr_t uEnd;					//Behind its last page.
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
	if(pProcess->uRegions >= MAX_REGIONS)
	{
		return 0;
	}

	//The first gap that it fits in.
	uintptr_t uStart = uAt ? uAt : (PROCESS_MEMORY_ADDRESS + uAlignment - 1) & ~(uAlignment - 1);
	REGION **ppLink = &pProcess->pRegions;
	while(*ppLink && (*ppLink)->uStart < uStart + uBytes)
	{
		if((*ppLink)->uEnd > uStart)
		{
			if(uAt)
			{
				return 0;
			}
			uStart = ((*ppLink)->uEnd + uAlignment - 1) & ~(uAlignment - 1);
		}
		ppLink = &(*ppLink)->pNext;
	}
	if(uStart >= PROCESS_MEMORY_LIMIT || uBytes > PROCESS_MEMORY_LIMIT - uStart)
	{
		return 0;
	}

	REGION *pRegion = (REGION *)malloc(sizeof(REGION));
	if(!pRegion)
	{
		return 0;
	}
	pRegion->uStart = uStart;
	pRegion->uEnd = uStart + uBytes;
	pRegion->pNext = *ppLink;
	*ppLink = pRegion;
	pProcess->uRegions++;
	return uStart;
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
			if(!IsReserved(pProcess, uAddress, uEnd))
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
	if(!IsReserved(pProcess, uAddress, uEnd))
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
		free(pRegion);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
