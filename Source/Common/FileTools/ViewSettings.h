////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETOOLS_VIEWSETTINGS_H_
#define _FILETOOLS_VIEWSETTINGS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What the user wants to see of files, in Explore and on the desktop. The settings are in AppData\Desktop\Settings.yaml, and the View menu of Explore
        changes them:

        if(ViewSettings::IsDisplayed(&Info)) ...    //Not a hidden file, or the user wants to see those too.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

namespace ViewSettings {
	bool ShowExtensions(void);				//Is ".lnk" displayed? showShortcutExtensions
	bool ShowHidden(void);					//Are files with FILEATTRIB_HIDDEN displayed? showHiddenFiles
	bool SetShowExtensions(bool bShow);		//Writes it to the file. False with FileSystem::LastErrorText().
	bool SetShowHidden(bool bShow);
	bool Check(void);						//Reads them again if the file has changed. True if one of them is another one now.

	bool IsHidden(const SYSFILEINFO *pInfo);
	bool IsDisplayed(const SYSFILEINFO *pInfo);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
