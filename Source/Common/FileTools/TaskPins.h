////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETOOLS_TASKPINS_H_
#define _FILETOOLS_TASKPINS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What is pinned to the Task menu: applications, files, directories and shortcuts, in the order that the user wants. Kept in TaskMenu.yaml of
        Desktop, which Desktop and Explore both write:

        pinned:
          - path: 'TaskMenu\Browser.lnk'        A path without a disk is in the directory of Explore.
          - path: 'C:\Files\Notes.txt'
            name: 'My notes'                Displayed instead of the name of the file.

    TaskPins *pPins = new TaskPins;     //Large for the stack.
    pPins->Load();
    pPins->Add("C:\\Files\\Notes.txt");
    pPins->Save();
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "FilePaths.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TASKPINS_MAX		32
#define TASKPINS_FILE		"TaskMenu.yaml"

struct TaskPin {
	char sPath[APPLICATION_MAX_PATH];	//Complete.
	char sName[FILE_MAX_NAME];			//"" for that of the file.
};

class TaskPins {
public:
	TaskPins(void) { this->uCount = 0; }

	void Load(void);							//None if there is no file.
	bool Save(void) const;						//False with FileSystem::LastErrorText().

	uint Count(void) const { return this->uCount; }
	const TaskPin *Get(uint uIndex) const { return &this->Pins[uIndex]; }
	int Find(const char *sPath) const;			//-1 if it is not pinned.
	bool Add(const char *sPath);				//At the end. True if it is pinned now, false if there is no room.
	void Remove(uint uIndex);
	void Move(uint uFrom, uint uTo);			//It is at uTo afterwards, the others move up.
	void Rename(uint uIndex, const char *sName);
	uint Signature(void) const;					//Changes with what is pinned.

	//For commands on one file: they read the file, change it and write it.
	static bool IsPinned(const char *sPath);
	static bool Pin(const char *sPath);			//False if it could not be.
	static bool Unpin(const char *sPath);

private:
	TaskPin Pins[TASKPINS_MAX];
	uint uCount;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
