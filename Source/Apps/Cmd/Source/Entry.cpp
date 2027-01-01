////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CMD_ENTRY_CPP_
#define _CMD_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Cmd: the command line in a form of the desktop. It is the shell itself, on a console that a ConsoleView displays, so
        everything works as it does without a desktop: its commands, PATH, and the applications that it starts. "Exit"
        closes the form, and closing the form ends the shell and what it runs.

        cmd                 The prompt.
        cmd <command>       Only runs this command. The form stays until a key is pressed, so its text can be read.
        cmd /RUN <application> [arguments]
                            The same for one application, without the shell: no character in its path or its arguments has a meaning, like & and %
                                in a command. FileOpener::StartOnDesktop() starts applications without forms like this.
        cmd /ATTACH <id>    The console that the process with this id runs on already, as TaskMan does. Closing the form
                                only lets go of it: the application goes on.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/sprintf.H"
#include "Common/FileTools/FilePaths.h"
#include "CmdForm.h"
#include "Resources.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	if(!Application::Initialize())
	{
		return 1; //Not on a desktop.
	}
	CmdForm Main;
	return Main.Start() ? Application::Run(&Main) : 1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
