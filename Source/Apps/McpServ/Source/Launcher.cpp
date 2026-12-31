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

bool Launcher::Find(ToolCall *pCall, const char *sName, const char *sDirectory, char *sOut)
{
	char sPath[APPLICATION_MAX_PATH];
	strncpy(sPath, sName, sizeof(sPath) - 1);
	sPath[sizeof(sPath) - 1] = '\0';
	for(char *pChar = sPath; *pChar; pChar++)
	{
		*pChar = (*pChar == '/') ? '\\' : *pChar;
	}
	//One in the directory comes first. The current directory of this server stays as it is: other requests start applications meanwhile.
	if(sDirectory[0] && sPath[1] != ':')
	{
		char sThere[2 * APPLICATION_MAX_PATH];
		if(sPath[0] == '\\')
		{
			snprintf(sThere, sizeof(sThere), "%.2s%s", sDirectory, sPath);
		}
		else{
			snprintf(sThere, sizeof(sThere), "%s\\%s", sDirectory, sPath);
		}
		if(strlen(sThere) < APPLICATION_MAX_PATH && FindApplication(sThere, sOut))
		{
			return true;
		}
	}
	return FindApplication(sPath, sOut) || FindInstalledApplication(sPath, sOut) || pCall->Fail("There is no application \"%s\", also not in PATH.", sName);
}

uint Launcher::Start(const char *sPath, const char *sArguments, const char *sDirectory, uint *pId)
{
	return StartApplication(sPath, sArguments, pId, *sDirectory ? sDirectory : NULL);
}

uint Launcher::StartConsole(const char *sPath, const char *sArguments, const char *sDirectory, uint uColumns, uint uLines, uint *pId)
{
	SYSCONSOLESTART Options;
	memset(&Options, 0, sizeof(Options));
	Options.uWidth = (ushort)uColumns;
	Options.uHeight = (ushort)uLines;
	Options.bTextOnly = true;
	return HostedConsole::Start(sPath, sArguments, pId, &Options, *sDirectory ? sDirectory : NULL);
}

bool Launcher::StartCommand(ToolCall *pCall, PipedProcess *pProcess, const char *sCommand, const char *sDirectory, const char *sInput)
{
	char sShell[APPLICATION_MAX_PATH];
	if(!FindInstalledApplication("Shell", sShell))
	{
		return pCall->Fail("Shell.bxe is missing.");
	}
	const String Arguments = String("/C ") + sCommand;
	const uint uResult = pProcess->Start(sShell, Arguments.Text(), *sInput ? sInput : NULL, strlen(sInput), *sDirectory ? sDirectory : NULL);
	if(uResult == PROCESS_NO_DIRECTORY)
	{
		return pCall->Fail("There is no directory %s.", sDirectory);
	}
	return uResult == PROCESS_EXITED || pCall->Fail("%s %s.", sShell, StartErrorText(uResult));
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
