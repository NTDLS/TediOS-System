////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_MEMORY_H_
#define _API_MEMORY_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Memory that the application manages itself, a page at a time: first it reserves addresses, which costs no memory, then it
        commits the pages that it uses. For allocators, garbage collectors and compilers from others. The heap (Heap.h) is
        simpler and what everything else uses.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SystemCall.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////

//Addresses and sizes are those of whole pages (MEMORY_PAGE_SIZE); a size is rounded up to them. uAccess is MEMORYACCESS_NONE, MEMORYACCESS_READ or
//	MEMORYACCESS_WRITE, which includes reading. Code can run from every page that can be read. 128 GB of addresses, and all is freed with the process.
namespace Memory {
	//Addresses that nothing else gets, NULL if it failed. uAlignment is a power of 2, 0 for a page. pAt is where they have to be, NULL for anywhere.
	void *Reserve(uintptr_t uBytes, uintptr_t uAlignment = 0, void *pAt = NULL);
	//Zeroed memory for the reserved pages that have none. Those that have memory keep what is in it, and their access. False without memory.
	bool Commit(void *pAddress, uintptr_t uBytes, uint uAccess = MEMORYACCESS_WRITE);
	bool Decommit(void *pAddress, uintptr_t uBytes);	//Frees the memory, the addresses stay reserved.
	//Changes what can be done with committed pages. With MEMORYACCESS_NONE they keep what is in them, and pages that are not committed are allowed.
	bool Protect(void *pAddress, uintptr_t uBytes, uint uAccess);
	bool Release(void *pAddress, uintptr_t uBytes);		//Frees memory and addresses, all of a reservation or a part of it.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
