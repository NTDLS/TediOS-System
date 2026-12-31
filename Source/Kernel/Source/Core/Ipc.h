////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _IPC_H_
#define _IPC_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What processes use to work together: channels, which carry messages between two ends, and shared memory. A process names each by a handle
        that only it has. A message can have handles: a channel end moves to the process that receives it, which gets shared memory too while the
        sender keeps it. All that a process has is closed when it ends, so the other end of its channels sees that. See SYS_CHANNEL_CREATE.
    A channel that has a channel waiting to be received can not be sent. So two channels can never each be in a message of the other, which
        nobody could receive or close any more.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Types.H"
#include "../../../Common/SysCall.H"
#include "Scheduler.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

struct _tag_Shared;

//A message that was received.
typedef struct _tag_Ipc_Received {
	byte *pData;		//Allocated with malloc(), the caller frees it.
	uint uBytes;		//In: the room. Out: what came, or what is needed.
	uint uHandles;		//The same.
	uint uHandle[CHANNEL_MAX_HANDLES];
} IPCRECEIVED;

//All for the process that calls, unless they say otherwise.
namespace Ipc {
	bool CreateChannel(uint *pTwo);
	uint Start(const char *sPath, const char *sArguments, uint *pChannel, uint *pId, const char *sDirectory);	//See SYS_CHANNEL_START.
	//pData is allocated with malloc(). With CHANNEL_OK it belongs to the message, otherwise still to the caller.
	uint Send(uint uChannel, byte *pData, uint uBytes, const uint *pHandles, uint uHandles, uint uTimeout);
	uint Receive(uint uChannel, IPCRECEIVED *pOut, uint uTimeout);
	uint Wait(const uint *pChannels, uint uCount, uint uTimeout);
	uint CreateShared(uintptr_t uBytes);
	uintptr_t Map(uint uShared, uint uAccess);
	uintptr_t SharedSize(uint uShared);
	uint DuplicateShared(uint uShared);
	bool Close(uint uHandle);

	//A channel that the kernel sends to, see SYS_FILE_WATCH. sPath is a normalized path, see FileWatch.cpp. 0 without memory.
	uint CreateWatch(const char *sPath, uint uFlags);
	//Tells every watch that sees sPath what happened to it, FILEEVENT_*.
	void PostFileEvent(uint uAction, const char *sPath);
	bool HasWatches(void);		//Without a lock: is there anybody to tell?

	void *const *SharedPages(struct _tag_Shared *pShared, uint *pCount);	//They do not change.
	void ReleaseShared(struct _tag_Shared *pShared);	//A mapping of it is gone.
	bool Give(uint uHandle, uint uProcessId);			//A handle of the caller becomes one of that process.
	void CloseProcess(uint uProcessId);					//It has ended.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
