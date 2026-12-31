////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_HOSTEDCONSOLE_H_
#define _API_HOSTEDCONSOLE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The console of a process that this one starts and displays itself, like Cmd does in a form. The ConsoleView of the Forms
        library is the control for it, with these.
    After GetInfo(), the next change posts a FORMEVENT_CONSOLE, see Desktop::WaitEvent(). When this process exits, so does
        the other one. KillProcess() ends it before that, and frees the text of one that ended.
    Attach() makes this process the host of a console that runs already. Its processes go on when this one ends, or after
        Detach().
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SystemCall.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

namespace HostedConsole {
	uint Start(const char *sPath, const char *sArguments, uint *pId, const SYSCONSOLESTART *pOptions = NULL, const char *sDirectory = NULL);	//Like StartApplication().
	//The console that a process is on, see PROCESSINFO::uConsoleFlags. *pId is for the functions below. The history of
	//	lines that scrolled off starts now.
	bool Attach(uint uProcessId, uint *pId);
	bool Detach(uint uId);							//Only one that was attached.
	bool GetInfo(uint uId, SYSCONSOLEINFO *pOut);	//False once the process was killed.
	//uWidth characters for each line: the low byte is the character, the high one its colors.
	bool ReadLines(uint uId, uint uLine, uint uCount, SCREENCELL *pOut);
	bool SendKey(uint uId, const KEYPRESS *pKey);
	bool Break(uint uId);							//CTRL+C
	//For an application without forms: waits for the next change after GetInfo(). False if the time was up, or it is gone.
	bool WaitForChange(uint uId, uint uTimeout);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
