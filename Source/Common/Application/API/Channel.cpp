////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_CHANNEL_CPP_
#define _API_CHANNEL_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../STDLib.H"
#include "Channel.h"
#include "Applications.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Channel::Create(uint *pFirst, uint *pSecond)
{
	uint uTwo[2];
	if(!SysCall(SYS_CHANNEL_CREATE, (uintptr_t)uTwo))
	{
		return false;
	}
	*pFirst = uTwo[0];
	*pSecond = uTwo[1];
	return true;
}

uint Channel::Start(const char *sPath, const char *sArguments, uint *pChannel, uint *pProcessId, const char *sDirectory)
{
	uint uId = 0;
	char sReal[APPLICATION_MAX_PATH];
	const uint uResult = SysCall(SYS_CHANNEL_START, (uintptr_t)sPath, (uintptr_t)sArguments, (uintptr_t)pChannel, (uintptr_t)&uId,
		(uintptr_t)RealStartDirectory(sDirectory, sReal));
	if(pProcessId)
	{
		*pProcessId = uId;
	}
	return uResult;
}

uint Channel::Parent(void)
{
	return SysCall(SYS_CHANNEL_GETPARENT);
}

uint Channel::Send(uint uChannel, const void *pData, uint uBytes, const uint *pHandles, uint uHandles, uint uTimeout)
{
	CHANNELMESSAGE Message;
	memset(&Message, 0, sizeof(Message));
	Message.pData = (void *)pData;
	Message.uBytes = uBytes;
	Message.pHandles = (uint *)pHandles;
	Message.uHandles = uHandles;
	return SysCall(SYS_CHANNEL_SEND, uChannel, (uintptr_t)&Message, uTimeout);
}

uint Channel::Receive(uint uChannel, void *pData, uint *puBytes, uint *pHandles, uint *puHandles, uint uTimeout)
{
	CHANNELMESSAGE Message;
	memset(&Message, 0, sizeof(Message));
	Message.pData = pData;
	Message.uBytes = *puBytes;
	Message.pHandles = pHandles;
	Message.uHandles = puHandles ? *puHandles : 0;
	const uint uResult = SysCall(SYS_CHANNEL_RECEIVE, uChannel, (uintptr_t)&Message, uTimeout);
	if(uResult == CHANNEL_OK || uResult == CHANNEL_TOO_SMALL)
	{
		*puBytes = Message.uBytes;
		if(puHandles)
		{
			*puHandles = Message.uHandles;
		}
	}
	return uResult;
}

uint Channel::Wait(const uint *pChannels, uint uCount, uint uTimeout)
{
	return SysCall(SYS_CHANNEL_WAIT, (uintptr_t)pChannels, uCount, uTimeout);
}

bool Channel::Close(uint uChannel)
{
	return SysCall(SYS_HANDLE_CLOSE, uChannel) != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
