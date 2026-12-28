////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DESKTOP_ENDSESSION_CPP_
#define _DESKTOP_ENDSESSION_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Shutdown, Restart and Exit of the Task menu, see Desktop.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Desktop.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool Confirm(const char *sQuestion, const char *sCaption)
{
	return MessageBox::Show(NULL, sQuestion, sCaption, MB_YESNO, ICON_QUESTION) == DIALOG_YES;
}

void Session::Exit(void)
{
	if(Confirm("Exit the desktop?\n\nAll applications on it are closed. Changes that are not saved are lost.", "Exit"))
	{
		Application::Exit(); //The kernel terminates the processes on the desktop when it closes.
	}
}

void Session::Restart(void)
{
	if(Confirm("Restart the system?\n\nApplications can ask you to save changes first. After 15 seconds, it restarts anyway.", "Restart"))
	{
		::ShutDown(true);
	}
}

void Session::ShutDown(void)
{
	if(Confirm("Shut down the system?\n\nApplications can ask you to save changes first. After 15 seconds, it shuts down anyway.", "Shutdown"))
	{
		::ShutDown(false);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
