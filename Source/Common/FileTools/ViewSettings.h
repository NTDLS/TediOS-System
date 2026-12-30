////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETOOLS_VIEWSETTINGS_H_
#define _FILETOOLS_VIEWSETTINGS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    How the user wants files to be displayed and handled, in Explore and on the desktop: the tab "Files" of Preferences. The settings are in
        Settings.yaml of Desktop, and the View menu of Explore changes two of them:

        if(ViewSettings::IsDisplayed(&Info)) ...                    //Not a hidden file, or the user wants to see those too.
        if(ViewSettings::Get(VIEW_SINGLE_CLICK)) ...
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//For Get() and Set(), with the names in the file.
#define VIEW_HIDE_EXTENSIONS	0	//hideExtensions: known types are displayed without them. On by default.
#define VIEW_SHOW_HIDDEN		1	//showHiddenFiles: files with FILEATTRIB_HIDDEN are displayed.
#define VIEW_SINGLE_CLICK		2	//singleClick: one click opens a file or a directory.
#define VIEW_CONFIRM_TRASH		3	//confirmTrash: ask before moving to the Trash Bin.
#define VIEW_NEW_FORM			4	//newFormPerDirectory: a directory opens in another Explore.
#define VIEW_START_IN_LAST		5	//startInLastDirectory: Explore without a path opens where it was.
#define VIEW_SHOW_TREE			6	//showDirectoryTree. On by default.
#define VIEW_SHOW_STATUS		7	//showStatusBar. On by default.
#define VIEW_REMEMBER_PATHS		8	//rememberTypedPaths. On by default.
#define VIEW_SETTINGS			9

#define TYPED_PATHS_FILE		"TypedPaths.yaml"	//In the directory of Explore: what was typed in its path bar.

namespace ViewSettings {
	bool Get(uint uSetting);				//VIEW_*
	bool Set(uint uSetting, bool bValue);	//Writes it to the file. False with FileSystem::LastErrorText().
	bool Check(void);						//Reads them again if the file has changed. True if one of them is another one now.

	inline bool ShowExtensions(void) { return !Get(VIEW_HIDE_EXTENSIONS); }
	inline bool ShowHidden(void) { return Get(VIEW_SHOW_HIDDEN); }
	inline bool SetShowExtensions(bool bShow) { return Set(VIEW_HIDE_EXTENSIONS, !bShow); }
	inline bool SetShowHidden(bool bShow) { return Set(VIEW_SHOW_HIDDEN, bShow); }

	bool IsHidden(const SYSFILEINFO *pInfo);
	bool IsDisplayed(const SYSFILEINFO *pInfo);

	bool ClearTypedPaths(void);				//Forgets them. False with FileSystem::LastErrorText().
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
