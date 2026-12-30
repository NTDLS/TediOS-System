////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _EXPLORE_ENTRY_CPP_
#define _EXPLORE_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Explore, a Forms application laid out like the Explorer of Windows.

        EXPLORE /desktop    The desktop and the taskbar, see Desktop.h. System\Startup.yaml starts it, in its own process.
        EXPLORE             Starts on the first hard disk.
        EXPLORE <directory>    Starts in that directory, like "EXPLORE C:\Games".
        EXPLORE /select <path>    Starts in the directory of that file or directory, with it selected.

    The test picture that used to be here is in VidTest.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/Application/API.h"

#include "ExploreForm.h"
#include "Desktop.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The path after "/select", with or without quotes. False if the arguments are something else.
static bool GetSelectArgument(char *sOut)
{
	const char *sFrom = GetArguments();
	while(*sFrom == ' ')
	{
		sFrom++;
	}
	if(strnicmp(sFrom, "/select ", 8) != 0)
	{
		return false;
	}
	for(sFrom += 8; *sFrom == ' ' || *sFrom == '"'; sFrom++)
	{
	}
	uint uLength = 0;
	while(sFrom[uLength] && sFrom[uLength] != '"' && uLength < APPLICATION_MAX_PATH - 1)
	{
		sOut[uLength] = sFrom[uLength];
		uLength++;
	}
	sOut[uLength] = '\0';
	return true;
}

//Is "/desktop" all of the arguments?
static bool IsDesktopArgument(void)
{
	const char *sFrom = GetArguments();
	while(*sFrom == ' ')
	{
		sFrom++;
	}
	if(strnicmp(sFrom, DESKTOP_ARGUMENT, sizeof(DESKTOP_ARGUMENT) - 1) != 0)
	{
		return false;
	}
	for(sFrom += sizeof(DESKTOP_ARGUMENT) - 1; *sFrom == ' '; sFrom++)
	{
	}
	return *sFrom == '\0';
}

extern "C" int ApplicationMain(void)
{
	if(IsDesktopArgument())
	{
		return DesktopMain();
	}
	if(!Application::Initialize())
	{
		return 1; //Not started from Desktop.
	}
	ExploreForm *pMain = new ExploreForm(); //Too large for the stack.
	char sPath[APPLICATION_MAX_PATH];
	const bool bSelect = GetSelectArgument(sPath);
	if(!bSelect)
	{
		(void)GetFileArgument(sPath);
	}
	const int iResult = pMain->Start(sPath, bSelect) ? Application::Run(pMain) : 0; //Another one displays it already.
	delete pMain;
	return iResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
