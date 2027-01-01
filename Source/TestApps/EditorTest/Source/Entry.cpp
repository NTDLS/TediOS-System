////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _EDITORTEST_ENTRY_CPP_
#define _EDITORTEST_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    EditorTest: tests ScintillaEditor, the control of the Scintilla library.

        EDITORTEST          A small piece of C++, to try the keys and the mouse.
        EDITORTEST <file>   Displays the file, with the colors for its language. Nothing is ever saved.
        EDITORTEST /TEST    Tests everything that needs no mouse and no keyboard, see SelfTest.cpp.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"
#include "Resources.h"
#include "SelfTest.h"
#include "MainForm.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	char sFile[APPLICATION_MAX_PATH];
	const bool bArgument = GetFileArgument(sFile) && sFile[0];
	if(!Application::Initialize())
	{
		return 1; //Not started from Desktop.
	}
	MainForm *pMain = new MainForm(); //Too large for the stack.
	if(bArgument && strcmpi(sFile, "/test") == 0)
	{
		const int iFailed = pMain->SelfTest();
		delete pMain;
		return iFailed ? 1 : 0;
	}
	if(bArgument)
	{
		pMain->Load(sFile);
	}
	const int iResult = Application::Run(pMain);
	delete pMain;
	return iResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
