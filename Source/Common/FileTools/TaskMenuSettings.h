////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETOOLS_TASKMENUSETTINGS_H_
#define _FILETOOLS_TASKMENUSETTINGS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What the user can choose about the Task menu, on its tab of the preferences. Kept in Settings.yaml of the desktop, in the lines "taskMenu...".
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Application/API.h"
#include "TaskSearch.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////

//The places and commands of the column at the right. They follow each other.
#define TASKMENU_COMPUTER		2
#define TASKMENU_DESKTOP		3
#define TASKMENU_TRASH			4
#define TASKMENU_PREFERENCES	5
#define TASKMENU_TASKMANAGER	6
#define TASKMENU_RUN			7
#define TASKMENU_HELP			8
#define TASKMENU_SHUTDOWN		9
#define TASKMENU_RESTART		10
#define TASKMENU_EXIT			11		//Ends Desktop.

#define TASKMENU_HEADING		16		//Over a group of what the search found, it can not be chosen.
#define TASKMENU_COMMAND		17		//The command line that was typed.
#define TASKMENU_PAGE			18		//A tab of the preferences.

#define TASKMENU_PLACES			(TASKMENU_HELP - TASKMENU_COMPUTER + 1)	//That can be turned off.

struct TaskMenuSettings {
	uint uRecent;					//Recent applications that are displayed, 0 records nothing.
	bool bSmallIcons;
	bool bMarkNew;
	bool bShow[TASKMENU_PLACES];	//From TASKMENU_COMPUTER on.
	bool bSearchAll;				//All applications.
	bool bSearchRecent;
	bool bSearchPlaces;				//Places and commands.
	bool bSearchMore;				//All installed applications, preference pages and files.
	char sFolders[TASK_FOLDERS_SIZE];	//The directories with the files, with ";" between them.
	uint uShutdown;					//What the large button does: TASKMENU_SHUTDOWN, TASKMENU_RESTART or TASKMENU_EXIT.

	TaskMenuSettings(void);			//As without a file.
	void Load(void);
	bool Save(void) const;			//False with FileSystem::LastErrorText().

	static const char *Text(uint uCommand);		//What the menu calls a TASKMENU_* from TASKMENU_COMPUTER on.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
