////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_RECENTITEMS_H_
#define _FORMS_RECENTITEMS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What was used lately, for the Task menu: the applications, and for each of them the files that it has opened and saved. Kept in Recent.yaml of
        Desktop. The Open and Save forms, files that are dropped on a form and FileOpener record the files, the taskbar records the applications:
        an application only needs AddFile() when it opens files in another way.

        RecentItems::AddOwnFile("C:\\Files\\Notes.txt");

    Nothing is recorded when the user has turned it off: taskMenuRecent in Settings.yaml of the desktop is 0 then.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define RECENT_MAX_APPLICATIONS		20
#define RECENT_MAX_FILES			10		//Of one application.
#define RECENT_DEFAULT				5		//Applications that the Task menu displays.
#define RECENT_FILE					"Recent.yaml"
#define RECENT_SETTING				"taskMenuRecent"

struct RecentPath {
	char sPath[APPLICATION_MAX_PATH];
};

namespace RecentItems {
	uint Limit(void);		//The applications that the Task menu displays, 0 when nothing is recorded.

	//The name by which an application is known, in small letters: "notepad" for "C:\Apps\Notepad\Notepad.bxe". Room for FILE_MAX_NAME.
	void NameOf(const char *sApplication, char *sOut);

	void AddApplication(const char *sPath);		//The complete path of its file. It is the first one now.
	void RemoveApplication(const char *sPath);
	//sApplication is a name or a path. Directories, applications and shortcuts are not recorded. The file
	//does not have to be there yet, like one that is about to be saved.
	void AddFile(const char *sApplication, const char *sFile);
	void AddOwnFile(const char *sFile);			//For the application that calls it.
	void Clear(void);							//Forgets all of it.

	//The newest first. How many there are, at most uMax.
	uint Applications(RecentPath *pOut, uint uMax);
	uint Files(const char *sApplication, RecentPath *pOut, uint uMax);
	//The names of the applications that have files, in sPath.
	uint WithFiles(RecentPath *pOut, uint uMax);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
