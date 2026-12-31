////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_CHANNEL_H_
#define _API_CHANNEL_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Channels: messages between two ends, in one process or in two. Each message arrives whole and in order, and can carry handles of
        channel ends and shared memory (SharedMemory.h). A process starts another one with a channel between them like this:

        uint uChannel, uId;
        if(Channel::Start(sPath, "worker", &uChannel, &uId) == PROCESS_EXITED)
        {
            Channel::Send(uChannel, "hello", 5);
        }

    and the other one gets its end with Channel::Parent(). When a process ends, its ends close: the other side gets what was sent, and then
        CHANNEL_CLOSED.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SystemCall.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A channel is a handle: a number of this process, never 0.
namespace Channel {
	bool Create(uint *pFirst, uint *pSecond);	//The two ends of a new channel. False without memory.
	//Starts an application like StartApplication(), and returns PROCESS_EXITED if it started. It runs on a console that is not displayed.
	uint Start(const char *sPath, const char *sArguments, uint *pChannel, uint *pProcessId = NULL, const char *sDirectory = NULL);
	uint Parent(void);							//To the process that started this one with Start(), 0 if none did.

	//uBytes up to CHANNEL_MAX_BYTES, uHandles up to CHANNEL_MAX_HANDLES. Waits while the other end has too much that it did not receive.
	//	Returns CHANNEL_*. A channel end in pHandles is gone here once it was sent, shared memory stays. One that has a channel waiting
	//	to be received can not be sent, and neither can the two ends of uChannel.
	uint Send(uint uChannel, const void *pData, uint uBytes, const uint *pHandles = NULL, uint uHandles = 0, uint uTimeout = WAIT_FOREVER);
	//The next message. *puBytes is the room in pData, and then what came; *puHandles the same for pHandles. With CHANNEL_TOO_SMALL they
	//	are what the message needs, and it stays. The handles that came are of this process now: close them.
	uint Receive(uint uChannel, void *pData, uint *puBytes, uint *pHandles = NULL, uint *puHandles = NULL, uint uTimeout = WAIT_FOREVER);
	//The index of the first one that has a message or whose other end is closed. CHANNEL_WAIT_NONE when the time is up, or if one of them
	//	is not a channel. Up to CHANNEL_MAX_WAIT.
	uint Wait(const uint *pChannels, uint uCount, uint uTimeout = WAIT_FOREVER);
	bool Close(uint uChannel);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
