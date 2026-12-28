////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _APPLICATION_SHELLCOMMANDS_H_
#define _APPLICATION_SHELLCOMMANDS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The names of the commands that are built into the shell, for what has to know whether a text is a command line. They are those of
        Source\Apps\Shell\Source: CommandShell.cpp takes its own from here, FileCommands.cpp has the file commands with what each of them does.

        static const char *const sNames[] = { SHELL_COMMAND_NAMES, SHELL_STATEMENT_NAMES, SHELL_FILE_COMMAND_NAMES };
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SHELL_COMMAND_NAMES			"Now", "Date", "Time", "Memory", "@Crash", "@Crash2", "prints", "@CreateFiles", "Ver", "Cls", "Reboot", "TickCount", \
									"Exit", "Setlocal", "Endlocal", "Shift", "Pause", "Where", "Set", "Path", "Libs", "Ps", "Kill", "Switch", "Wait", \
									"Start", "Help"
#define SHELL_STATEMENT_NAMES		"Goto", "Call", "Echo", "If", "For", "Rem"	//What can follow them is different.
#define SHELL_FILE_COMMAND_NAMES	"Dir", "Tree", "Cd", "Md", "Rd", "Type", "Write", "Copy", "Move", "Ren", "Del"

////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
