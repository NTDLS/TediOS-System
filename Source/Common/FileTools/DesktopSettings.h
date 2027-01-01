////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETOOLS_DESKTOPSETTINGS_H_
#define _FILETOOLS_DESKTOPSETTINGS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Settings.yaml of the desktop (in Apps\Explore), and the application Preferences that changes the settings of the user. Desktop and Preferences both use these:

        uint uWidth, uHeight;
        DesktopSettings::Resolution(&uWidth, &uHeight);
        DesktopSettings::OpenPreferences(PREFERENCES_PAGE_FILES, &uId);    //Or bring it to the front, on that tab.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PREFERENCES_PAGE_APPEARANCE	0
#define PREFERENCES_PAGE_DISPLAY	1
#define PREFERENCES_PAGE_MOUSE		2
#define PREFERENCES_PAGE_CLOCK		3
#define PREFERENCES_PAGE_TASKMENU	4	//The tab "Task menu".
#define PREFERENCES_PAGE_FILES		5
#define PREFERENCES_PAGE_WALLPAPER	6
#define PREFERENCES_PAGES			7

#define PREFERENCES_REQUEST_FILE	"Page.txt"	//In the directory of Preferences: the tab that the one which runs should display.

namespace DesktopSettings {
	//The color of the desktop, COLOR_DESKTOP if the file says none.
	uint Color(void);
	bool SaveColor(uint uColor);							//False with FileSystem::LastErrorText().
	//The size of the desktop. DESKTOP_WIDTH and DESKTOP_HEIGHT if the file says none, or if it can not be read.
	void Resolution(uint *pWidth, uint *pHeight);
	bool SaveResolution(uint uWidth, uint uHeight);
	//One line of the file, the rest stays as it is.
	bool Save(const char *sName, const char *sValue);

	//What the tab is called, "Task menu". "" for a number that is none.
	const char *PageName(int iPage);
	//The tab with this name, without regard to capitals and spaces. -1 if there is none.
	int PageOf(const char *sName);
	//Starts Preferences on a tab, PREFERENCES_PAGE_* or -1 for any. If it runs already it comes to the front with that tab. *pId is the new
	//process. Returns a PROCESSRESULT, PROCESS_EXITED if it started.
	uint OpenPreferences(int iPage, uint *pId);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
