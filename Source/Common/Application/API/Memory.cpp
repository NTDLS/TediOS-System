////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_MEMORY_CPP_
#define _API_MEMORY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Memory.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////

void *Memory::Reserve(uintptr_t uBytes, uintptr_t uAlignment, void *pAt)
{
	return (void *)SysCall(SYS_MEM_RESERVE, (uintptr_t)pAt, uBytes, uAlignment);
}

bool Memory::Commit(void *pAddress, uintptr_t uBytes, uint uAccess)
{
	return SysCall(SYS_MEM_COMMIT, (uintptr_t)pAddress, uBytes, uAccess) != 0;
}

bool Memory::Decommit(void *pAddress, uintptr_t uBytes)
{
	return SysCall(SYS_MEM_DECOMMIT, (uintptr_t)pAddress, uBytes) != 0;
}

bool Memory::Protect(void *pAddress, uintptr_t uBytes, uint uAccess)
{
	return SysCall(SYS_MEM_PROTECT, (uintptr_t)pAddress, uBytes, uAccess) != 0;
}

bool Memory::Release(void *pAddress, uintptr_t uBytes)
{
	return SysCall(SYS_MEM_RELEASE, (uintptr_t)pAddress, uBytes) != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
