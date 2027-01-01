////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _ADDREMOVE_ENTRY_CPP_
#define _ADDREMOVE_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Add / Remove Programs: lists the applications that setups installed, and removes them, see Documentation/Libraries/Setup.md.

        ADDREMOVE                   The list.
        ADDREMOVE /remove <name>    Removes that application right away and keeps its data, and prints what goes wrong.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Forms/Forms.h"
#include "../../../Common/FileTools/FileJob.h"
#include "../../../Common/Setup/Setup.h"
#include "AddRemoveForm.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	const char *sArguments = GetArguments();
	char sWord[SETUP_TEXT_SIZE];
	if(NextArgument(&sArguments, sWord, sizeof(sWord)) && strcmpi(sWord, "/remove") == 0)
	{
		char sWhy[SETUP_WHY_SIZE];
		printf("\n");
		if(!NextArgument(&sArguments, sWord, sizeof(sWord)))
		{
			printf("ADDREMOVE /remove <name>\n");
			return 1;
		}
		if(!Setup::Remove(sWord, false, NULL, NULL, sWhy))
		{
			printf("%s\n", sWhy);
			return 1;
		}
		printf("%s is removed.\n", sWord);
		return 0;
	}
	if(!Application::Initialize())
	{
		return 1; //Not on a desktop.
	}
	AddRemoveForm *pForm = new AddRemoveForm();
	const int iResult = Application::Run(pForm);
	delete pForm;
	return iResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
