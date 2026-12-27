////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MCPSERV_DEBUGSESSION_CPP_
#define _MCPSERV_DEBUGSESSION_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See DebugSession.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "DebugSession.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define POLL_TIME	10		//Milliseconds.

static Debugger *gTarget;
static Mutex gTargetLock;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool IsRunning(void)
{
	return gTarget->State() == DEBUG_STARTING || gTarget->State() == DEBUG_RUNNING;
}

static int WatchThread(void *pArgument)
{
	(void)pArgument;
	for(;;)
	{
		{
			MutexGuard Guard(&gTargetLock);
			if(IsRunning())
			{
				(void)gTarget->Poll();
			}
		}
		if(!Sleep(POLL_TIME))	//CTRL+C
		{
			return 0;
		}
	}
}

void DebugSession::Start(void)
{
	uint uThread;
	gTarget = new Debugger();
	(void)CreateThread(WatchThread, NULL, &uThread);
}

Debugger *DebugSession::Lock(void)
{
	gTargetLock.Lock();
	return gTarget;
}

void DebugSession::Unlock(void)
{
	gTargetLock.Unlock();
}

bool DebugSession::WaitStopped(uint uTimeout)
{
	const uint uStart = GetTickCount();
	for(;;)
	{
		gTargetLock.Lock();
		const bool bRuns = IsRunning();
		gTargetLock.Unlock();
		if(!bRuns || GetTickCount() - uStart >= uTimeout)
		{
			return !bRuns;
		}
		(void)Sleep(POLL_TIME);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
