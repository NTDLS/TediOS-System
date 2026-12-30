////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MCPSERV_LAUNCHER_CPP_
#define _MCPSERV_LAUNCHER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See Launcher.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"

#include "Launcher.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static Mutex gDirectoryLock;

//The directory of this process is another one as long as this is there.
class InDirectory {
public:
	InDirectory(const char *sDirectory) : Guard(&gDirectoryLock)
	{
		strcpy(this->sBefore, GetCurrentDirectory());
		this->bOK = !*sDirectory || SetCurrentDirectory(sDirectory);
	}
	~InDirectory(void) { (void)SetCurrentDirectory(this->sBefore); }
	bool IsOK(void) const { return this->bOK; }

private:
	MutexGuard Guard;
	char sBefore[APPLICATION_MAX_PATH];
	bool bOK;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Launcher::Find(ToolCall *pCall, const char *sName, const char *sDirectory, char *sOut)
{
	InDirectory There(sDirectory);
	if(!There.IsOK())
	{
		return pCall->Fail("There is no directory %s.", sDirectory);
	}
	char sPath[APPLICATION_MAX_PATH];
	strncpy(sPath, sName, sizeof(sPath) - 1);
	sPath[sizeof(sPath) - 1] = '\0';
	for(char *pChar = sPath; *pChar; pChar++)
	{
		*pChar = (*pChar == '/') ? '\\' : *pChar;
	}
	return FindApplication(sPath, sOut) || FindInstalledApplication(sPath, sOut) || pCall->Fail("There is no application \"%s\", also not in PATH.", sName);
}

uint Launcher::Start(const char *sPath, const char *sArguments, const char *sDirectory, uint *pId)
{
	InDirectory There(sDirectory);
	return There.IsOK() ? StartApplication(sPath, sArguments, pId) : (uint)PROCESS_FILE_ERROR;
}

uint Launcher::StartConsole(const char *sPath, const char *sArguments, const char *sDirectory, uint uColumns, uint uLines, uint *pId)
{
	SYSCONSOLESTART Options;
	memset(&Options, 0, sizeof(Options));
	Options.uWidth = (ushort)uColumns;
	Options.uHeight = (ushort)uLines;
	Options.bTextOnly = true;
	InDirectory There(sDirectory);
	return There.IsOK() ? HostedConsole::Start(sPath, sArguments, pId, &Options) : (uint)PROCESS_FILE_ERROR;
}

bool Launcher::StartCommand(ToolCall *pCall, PipedProcess *pProcess, const char *sCommand, const char *sDirectory, const char *sInput)
{
	char sShell[APPLICATION_MAX_PATH];
	if(!FindInstalledApplication("Shell", sShell))
	{
		return pCall->Fail("Shell.bxe is missing.");
	}
	InDirectory There(sDirectory);
	if(!There.IsOK())
	{
		return pCall->Fail("There is no directory %s.", sDirectory);
	}
	const String Arguments = String("/C ") + sCommand;
	const uint uResult = pProcess->Start(sShell, Arguments.Text(), *sInput ? sInput : NULL, strlen(sInput));
	return uResult == PROCESS_EXITED || pCall->Fail("%s %s.", sShell, StartErrorText(uResult));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
