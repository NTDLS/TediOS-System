////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_HOSTEDCONSOLE_CPP_
#define _API_HOSTEDCONSOLE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of HostedConsole.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "HostedConsole.h"
#include "Applications.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint HostedConsole::Start(const char *sPath, const char *sArguments, uint *pId, const SYSCONSOLESTART *pOptions, const char *sDirectory)
{
	char sReal[APPLICATION_MAX_PATH];
	return SysCall(SYS_CONSOLE_START, (uintptr_t)sPath, (uintptr_t)sArguments, (uintptr_t)pId, (uintptr_t)pOptions,
		(uintptr_t)RealStartDirectory(sDirectory, sReal));
}

bool HostedConsole::Attach(uint uProcessId, uint *pId)
{
	return SysCall(SYS_CONSOLE_ATTACH, uProcessId, (uintptr_t)pId) != 0;
}

bool HostedConsole::Detach(uint uId)
{
	return SysCall(SYS_CONSOLE_DETACH, uId) != 0;
}

bool HostedConsole::GetInfo(uint uId, SYSCONSOLEINFO *pOut)
{
	return SysCall(SYS_CONSOLE_GETINFO, uId, (uintptr_t)pOut) != 0;
}

bool HostedConsole::ReadLines(uint uId, uint uLine, uint uCount, SCREENCELL *pOut)
{
	return SysCall(SYS_CONSOLE_READ, uId, uLine, uCount, (uintptr_t)pOut) != 0;
}

bool HostedConsole::SendKey(uint uId, const KEYPRESS *pKey)
{
	return SysCall(SYS_CONSOLE_SENDKEY, uId, (uintptr_t)pKey) != 0;
}

bool HostedConsole::Break(uint uId)
{
	return SysCall(SYS_CONSOLE_BREAK, uId) != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool HostedConsole::WaitForChange(uint uId, uint uTimeout)
{
	return SysCall(SYS_CONSOLE_WAIT, uId, uTimeout) != 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
