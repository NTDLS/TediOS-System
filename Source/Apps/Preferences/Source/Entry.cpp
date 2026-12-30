////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PREFERENCES_ENTRY_CPP_
#define _PREFERENCES_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Preferences: the settings of the user, a Forms application that Desktop and Explore start, see DesktopSettings::OpenPreferences().

        PREFERENCES         Opens it.
        PREFERENCES Files   Opens it on that tab: Appearance, Display, Mouse, Clock, "Task menu" or Files.

    There is one of them. Another start brings that one to the front, and leaves the name of the tab in PREFERENCES_REQUEST_FILE for it.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/Application/API.h"

#include "PreferencesForm.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	const int iPage = DesktopSettings::PageOf(GetArguments());
	if(!Application::Initialize())
	{
		return 1; //Not started from Desktop.
	}
	char sRequest[APPLICATION_MAX_PATH];
	AppSettings::GetPath("Preferences", PREFERENCES_REQUEST_FILE, sRequest);
	if(!Instance::Claim("Preferences"))
	{
		if(iPage >= 0)
		{
			const SETTING Setting = { "page", DesktopSettings::PageName(iPage) };
			(void)SettingsFile::Write(sRequest, &Setting, 1);	//On a CD the tab stays as it is.
		}
		return 0;
	}
	(void)FileSystem::DeleteFile(sRequest);	//One that is left over.

	PreferencesForm *pMain = new PreferencesForm(); //Too large for the stack.
	pMain->Open(iPage);
	const int iResult = Application::Run(pMain);
	delete pMain;
	return iResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
