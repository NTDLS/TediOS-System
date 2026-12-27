////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MCPSERV_SYMBOLS_H_
#define _MCPSERV_SYMBOLS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Names for addresses, and addresses for names: in the kernel, its drivers, and every process. The symbols come from the files on the disk, and stay in memory.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/Application/API.h"
#include "Common/Debugger/DebugFile.h"

#include "ToolCall.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define KERNEL_SYMBOLS	"System\\Kernel.sym"

namespace Symbols {
	void Start(void);		//Once, before anything else.

	//"Form::Paint+0x24 in FORMS.BXL, C:\...\Form.cpp:660". uProcess is 0 for the kernel. Without a name it is only the address.
	String Describe(uint uProcess, ui64 uAddress);
	//The same for an address in a file: of the application sApplication, or of a library that it uses.
	String DescribeInFile(const char *sApplication, const char *sModule, ui64 uOffset);

	//"0x401000", "gScheduler" or "Form::Paint+0x10". With uSpace as in Diagnostics::ReadMemory(). False with the reason in pCall.
	bool Resolve(ToolCall *pCall, uint uSpace, const char *sText, ui64 *pAddress);

	//Prints those with sPart in their name.
	void Search(ToolCall *pCall, uint uSpace, const char *sPart, uint uMaxCount);

	bool FindProcessPath(uint uProcess, char *sOut);	//PROCESSINFO_PATH. False if there is no such process.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
