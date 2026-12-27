////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MCPSERV_LAUNCHER_H_
#define _MCPSERV_LAUNCHER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Starts applications in any directory. A process starts in the directory of the one that starts it, so only one call at a time can do that.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "ToolCall.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//sDirectory can be "" for the one of this server.
namespace Launcher {
	//A name in the directory or in PATH, or a path. Fail() was called if it is not there.
	bool Find(ToolCall *pCall, const char *sName, const char *sDirectory, char *sOut);
	uint Start(const char *sPath, const char *sArguments, const char *sDirectory, uint *pId);	//A PROCESSRESULT, PROCESS_EXITED when it runs.
	uint StartConsole(const char *sPath, const char *sArguments, const char *sDirectory, uint uColumns, uint uLines, uint *pId);
	//By the shell. Fail() was called if it did not start.
	bool StartCommand(ToolCall *pCall, PipedProcess *pProcess, const char *sCommand, const char *sDirectory, const char *sInput);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
