////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MCPSERV_ENTRY_CPP_
#define _MCPSERV_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    MCPSERV: lets a language model debug TediOS and develop for it, over the network. See McpServer.h, and Documentation/Guide/McpServ.md. Its settings are in
        AppData\McpServ\Settings.yaml. It runs until CTRL+C.

    The server is a second process with the argument /Serve: when a tool makes it crash, the first one starts it again.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/sprintf.H"

#include "DebugSession.h"
#include "McpServer.h"
#include "Symbols.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SERVE_ARGUMENT		"/Serve"
#define RESTART_WAIT		1000	//Milliseconds.
#define MAX_CLIENTS			32
#define IDLE_TIME			300000	//Milliseconds. A client can think for a while between two calls.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static int Serve(void)
{
	char sPath[APPLICATION_MAX_PATH];
	AppSettings::GetPath(MCP_NAME, "Settings.yaml", sPath);
	DataDocument Settings;
	if(!Settings.Load(sPath) && Settings.Error() != DATA_ERROR_FILE)	//Without the file, everything has its default.
	{
		printf("%s, line %u: %s\n", sPath, Settings.ErrorLine(), Settings.ErrorText());
		return 1;
	}
	const int iPort = Settings.GetInt("port", MCP_DEFAULT_PORT);
	const int iRestart = Settings.GetInt("restartSeconds", MCP_DEFAULT_RESTART);
	if(iPort < 1 || iPort > 65535 || iRestart < 0 || iRestart > 3600)
	{
		printf("%s: port is 1 to 65535, and restartSeconds 0 to 3600.\n", sPath);
		return 1;
	}
	SYSNETINFO Info;
	if(!Network::WaitForAddress(&Info))
	{
		return 1;
	}
	McpServer Server(Settings.GetBool("log", true));
	if(!Server.SetAllowed(Settings.GetText("allow", HTTP_EVERYONE)))
	{
		printf("%s: allow is %s for everyone, one address, or a network like 10.0.0.0/24.\n", sPath, HTTP_EVERYONE);
		return 1;
	}
	Server.SetIdleTime(IDLE_TIME);
	Symbols::Start();
	DebugSession::Start();
	if(!Server.Start(iPort, MAX_CLIENTS))
	{
		printf("Port %d is in use.\n", iPort);
		return 1;
	}
	Diagnostics::SetCrashRestart(iRestart);
	char sIp[IP_TEXT_SIZE];
	Network::FormatIp(Info.uIp, sIp);
	printf("\nMCPSERV on http://%s:%d/mcp. CTRL+C stops.\n", sIp, iPort);
	printf("For Claude Code: claude mcp add --transport http tedios http://%s:%d/mcp\n\n", sIp, iPort);
	Server.Run();
	Diagnostics::SetCrashRestart(0);
	printf("Stopped.\n");
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	if(strcmpi(GetArguments(), SERVE_ARGUMENT) == 0)
	{
		return Serve();
	}
	int iExitCode = 0;
	uint uResult;
	for(;;)
	{
		uResult = RunApplication(GetApplicationPath(), SERVE_ARGUMENT, &iExitCode);
		if((uResult != PROCESS_CRASHED && (uResult != PROCESS_EXITED || iExitCode != RESTART_CODE)) || !Sleep(RESTART_WAIT))
		{
			break;
		}
		printf("MCPSERV starts again.\n");
	}
	if(uResult != PROCESS_EXITED && uResult != PROCESS_CRASHED && uResult != PROCESS_KILLED)
	{
		printf("MCPSERV %s.\n", StartErrorText(uResult));
		return 1;
	}
	return iExitCode;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
