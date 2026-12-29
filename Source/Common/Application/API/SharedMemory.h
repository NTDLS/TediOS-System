////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_SHAREDMEMORY_H_
#define _API_SHAREDMEMORY_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Memory that several processes have at the same time, each at its own address. Create it, and send its handle over a channel (Channel.h): the
        receiver maps it too. It is freed once no process has its handle or a mapping of it.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SystemCall.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

namespace SharedMemory {
	//New zeroed memory, rounded up to whole pages (MEMORY_PAGE_SIZE), at most SHARED_MAX_BYTES. Returns its handle, 0 if it failed.
	uint Create(uintptr_t uBytes);
	//Where all of it is in this process from now on, NULL if it failed. uAccess is MEMORYACCESS_READ or MEMORYACCESS_WRITE, which includes
	//	reading. Each call makes another mapping.
	void *Map(uint uShared, uint uAccess = MEMORYACCESS_WRITE);
	bool Unmap(void *pAddress, uintptr_t uBytes);	//All of a mapping, with the size that Size() gave.
	uintptr_t Size(uint uShared);					//Its bytes, 0 if it is not shared memory.
	bool Close(uint uShared);						//The mappings stay.
	uint Duplicate(uint uShared);					//Another handle of the same memory, to be closed on its own. 0 if it failed.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
