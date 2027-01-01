////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SETUP_SETUPFILES_H_
#define _SETUP_SETUPFILES_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What the parts of the Setup library share. Applications use Setup.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Text/TextParser.h"
#include "Setup.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Kinds of what a setup does, the keys of Uninstall.yaml.
#define SETUP_FILE		0	//A file, or a shortcut.
#define SETUP_KEPT		1	//A file that stays, unless the data is removed too.
#define SETUP_SHARED		2	//A file outside the directory of the application, which other setups can have too.
#define SETUP_DIRECTORY	3	//A directory that was made.
//The kinds above have a path, those below what was registered.
#define SETUP_ASSOCIATION	4	//"extension|application".
#define SETUP_ICON		5	//"extension|small picture".
#define SETUP_MENU		6	//The application that has items in the context menus.
#define SETUP_PATH		7	//A directory in PATH.
#define SETUP_STARTUP	8	//The name of an entry of System\Startup.yaml.
#define SETUP_BEFORE	9	//A batch file to run before removing.
#define SETUP_PIN		10	//The path of a shortcut that is pinned to the Task menu.
#define SETUP_KINDS		11

//The name in the setup file of a file that goes outside the directory of the application starts with this, then comes its path on the disk
//	that TightOS started from.
#define SETUP_SYSTEM_PREFIX		"$system\\"

typedef struct _tag_Setup_Action {
	uint uKind;
	char *sPath;
} SETUPACTION;

//The actions of Uninstall.yaml, each path once.
class SetupActions {
public:
	SetupActions(void);
	~SetupActions(void);

	bool Add(uint uKind, const char *sPath);	//False without memory. Nothing for one that is there.
	//-1 if it is not there. Files and directories are found by their path, the others only with their own kind.
	int Find(const char *sPath, uint uKind = SETUP_FILE) const;
	uint Count(void) const { return this->uCount; }
	const SETUPACTION *Get(uint uIndex) const { return &this->pActions[uIndex]; }

private:
	SetupActions(const SetupActions &);
	SetupActions &operator=(const SetupActions &);

	SETUPACTION *pActions;
	uint uCount;
	uint uSpace;
};

namespace SetupFiles {
	char BootDisk(void);
	void ExploreDirectory(char *sOut);			//Apps\Explore of the boot disk.
	bool ValidName(const char *sName);			//Can be the name of an application and of its directory.
	bool ValidTarget(const char *sPath);		//A relative path that stays in the directory.
	bool IsInside(const char *sPath, const char *sDirectory);
	bool MayTouch(const char *sPath, const char *sApplicationDirectory);	//Removing an application may only delete there.
	bool UsedByOthers(const char *sPath, const char *sName);	//The shared file sPath is also of another installed application than sName.
	//Whether removing sName, or a new version of it, deletes the file of this action.
	bool MayDeleteFile(const SETUPACTION *pAction, const char *sApplicationDirectory, const char *sName);
	bool IsRunning(const char *sDirectory);		//A process of an application in it, other than this one.
	bool ReadVersion(const char *sText, uint *puMajor, uint *puMinor);	//"1" or "1.2".
	bool Exists(const char *sPath);
	bool IsDirectory(const char *sPath);
	void DeleteEmpty(const SetupActions *pActions, const char *sApplicationDirectory);	//Directories of the actions that have nothing in them.

	bool AddText(DataText *pOut, const char *sText);
	bool AddQuoted(DataText *pOut, const char *sText);	//In single quotes, where a ' is written twice.
	bool AddKey(DataText *pOut, const char *sKey, const char *sValue);	//A line "sKey'sValue'", nothing without a value.
	bool WriteText(const char *sPath, const DataText *pText);	//To a temporary file first.

	bool ReadActions(const char *sPath, SetupActions *pActions);
	bool AddAction(DataText *pOut, uint uKind, const char *sPath);
	bool WriteActions(const char *sPath, const SETUPINFO *pInfo, const SetupActions *pActions);

	void Unregister(const SETUPACTION *pAction);	//Takes back what an action of a kind with registrations did.
	bool RunBatch(const char *sPath, const char *sDirectory);	//With the shell, and waits. False if it failed.

	bool WriteInstalled(const SETUPINSTALLED *pList, uint uCount);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
