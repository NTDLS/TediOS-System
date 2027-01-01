////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SETUPSTUB_ENTRY_CPP_
#define _SETUPSTUB_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The application that a setup file starts with, see Documentation/Libraries/Setup.md. It installs the zip file after it.

        <setup file>            A wizard: the license, the options, and what to do at the end.
        <setup file> /silent    Installs right away, with all shortcuts and without asking about the license, and prints what goes wrong.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Forms/Forms.h"
#include "../../../Common/FileTools/FileJob.h"
#include "../../../Common/Setup/Setup.h"
#include "SetupForm.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	const bool bSilent = strcmpi(GetArguments(), "/silent") == 0;
	if(!bSilent && !Application::Initialize())
	{
		return 1; //Not on a desktop.
	}
	char sWhy[SETUP_WHY_SIZE];
	if(bSilent)
	{
		printf("\n");
	}
	SetupPackage *pPackage = new SetupPackage();
	int iResult = 1;
	if(!pPackage->Open(GetApplicationPath(), sWhy))
	{
		if(bSilent)
		{
			printf("%s\n", sWhy);
		}
		else{
			MessageBox::Show(NULL, sWhy, "Setup", MB_OK, ICON_ERROR);
		}
	}
	else if(bSilent)
	{
		if(pPackage->Install(true, NULL, NULL, sWhy))
		{
			printf("%s %s is installed.\n", pPackage->Info()->sName, pPackage->Info()->sVersion);
			iResult = 0;
		}
		else{
			printf("%s\n", sWhy);
		}
	}
	else{
		SetupForm *pForm = new SetupForm(pPackage);
		iResult = Application::Run(pForm);
		delete pForm;
	}
	delete pPackage;
	return iResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
