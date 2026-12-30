////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETOOLS_TASKSEARCH_H_
#define _FILETOOLS_TASKSEARCH_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What the search box of the Task menu knows: how well a name fits what was typed, what the user chooses most, whether the text is a command line
        or a path, and the applications and files that it finds besides what is in the menu.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TASKSEARCH_NO_MATCH		100
#define TASKHABITS_MAX			100		//Things that are counted.
#define TASKHABITS_FILE			"Habits.yaml"
#define TASKINDEX_MAX			3000	//Applications, files and directories.
#define TASKINDEX_DEPTH			6		//Directories in a searched directory.
#define TASK_FOLDERS_SIZE		512		//Of the list of searched directories, with ";" between them.

//Less is better: 0 the name starts with it, 1 a word of it does, 2 the first letters of its words do ("vd" for "Visual Dev" and "VisualDev"),
//	3 it is somewhere in it, TASKSEARCH_NO_MATCH not at all.
int TaskScore(const char *sName, const char *sWords);

//Does it start with a command of the shell, an application or a batch file?
bool IsCommandLine(const char *sText);

//The complete path of what was typed, if it is a path ("C:\Files", "\Files") and something is there. sOut has room for APPLICATION_MAX_PATH.
bool IsTypedPath(const char *sText, char *sOut);

//A directory of the list of searched directories as a complete path: one without a disk is in the directory of Desktop, one that starts
//	with "\" is on the disk of Desktop.
void TaskFolderPath(const char *sFolder, char *sOut);

//How often each thing was chosen from the menu. Kept in Habits.yaml of Desktop.
class TaskHabits {
public:
	TaskHabits(void) { this->uCount = 0; }

	void Load(void);
	uint Uses(const char *sKey) const;
	void Used(const char *sKey);		//Once more, and saved.

	static void Clear(void);			//Forgets all of them.

private:
	struct HABIT { char sKey[APPLICATION_MAX_PATH]; uint uUses; };

	void Save(void) const;
	int Find(const char *sKey) const;	//-1 if it is not counted.

	HABIT Habits[TASKHABITS_MAX];
	uint uCount;
};

//The applications in Apps, or the files and directories of the searched directories.
class TaskIndex {
public:
	TaskIndex(void);
	~TaskIndex(void);

	void Free(void);
	void ReadApplications(void);					//Adds them.
	void ReadFolders(const char *sFolders);			//Adds what is in them, with ";" between them.

	int Count(void) const { return this->iCount; }
	const char *Path(int iItem) const { return this->pPaths[iItem]; }
	const char *Name(int iItem) const;				//The name of the file.

private:
	void Add(const char *sPath);
	void ReadDirectory(const char *sDirectory, int iDepth, bool bApplications);

	char **pPaths;
	int iCount;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
