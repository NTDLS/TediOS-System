////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_SHAREDMEMORY_CPP_
#define _API_SHAREDMEMORY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SharedMemory.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint SharedMemory::Create(uintptr_t uBytes)
{
	return SysCall(SYS_SHARED_CREATE, uBytes);
}

void *SharedMemory::Map(uint uShared, uint uAccess)
{
	return (void *)SysCall(SYS_SHARED_MAP, uShared, uAccess);
}

bool SharedMemory::Unmap(void *pAddress, uintptr_t uBytes)
{
	return SysCall(SYS_MEM_RELEASE, (uintptr_t)pAddress, uBytes) != 0;
}

uintptr_t SharedMemory::Size(uint uShared)
{
	return SysCall(SYS_SHARED_GETSIZE, uShared);
}

uint SharedMemory::Duplicate(uint uShared)
{
	return SysCall(SYS_SHARED_DUPLICATE, uShared);
}

bool SharedMemory::Close(uint uShared)
{
	return SysCall(SYS_HANDLE_CLOSE, uShared) != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
