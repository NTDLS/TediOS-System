////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _VIRTUALMEMORY_H_
#define _VIRTUALMEMORY_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Memory that a process manages itself, see SYS_MEM_RESERVE. It reserves addresses between PROCESS_MEMORY_ADDRESS and
        PROCESS_MEMORY_LIMIT, which costs nothing but an entry in a list, and then commits the pages of them that it uses. What a
        page has and who can access it is only in the page tables.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Loader.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////

//All for the process that calls, and all fail with addresses or sizes that do not fit. See SysCall.H.
namespace VirtualMemory {
	uintptr_t Reserve(uintptr_t uAt, uintptr_t uBytes, uintptr_t uAlignment);
	bool Commit(uintptr_t uAddress, uintptr_t uBytes, uint uAccess);
	bool Decommit(uintptr_t uAddress, uintptr_t uBytes);
	bool Protect(uintptr_t uAddress, uintptr_t uBytes, uint uAccess);
	bool Release(uintptr_t uAddress, uintptr_t uBytes);

	void FreeList(PROCESS *pProcess);	//When it has ended. The pages go with the address space.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
