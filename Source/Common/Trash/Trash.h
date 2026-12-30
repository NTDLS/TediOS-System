////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TRASH_TRASH_H_
#define _TRASH_TRASH_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The Trash Bin: deleted files and directories that can be restored. Explore and Desktop put there what the user deletes, and any application can:

        FILEOPERATION Operation;
        memset(&Operation, 0, sizeof(Operation));
        if(!TrashBin::Put("C:\\Files\\Notes.txt", &Operation))
        {
            printf("%s %s: %s\n", Operation.sFailed, Operation.sPath, FileSystem::ErrorText(Operation.uError));
        }

    What is in it, and restoring:

        TrashList Items;
        if(TrashBin::List(&Items) && Items.Count())
        {
            TrashBin::Restore(Items.Get(0));    //To where it was.
        }

    The trash is a directory, trashDirectory in System\Preferences.yaml, which is C:\Trash. Everything that was deleted has a directory of its own in
        it with a number as its name, so that two files with the same name can be there: C:\Trash\17\Notes.txt. Trash.db, a hidden SQLite database,
        has where each of them was. See Documentation/API/Trash.md.

    Several applications can use it at the same time. These functions can take long: files on other disks are copied into the trash. The callback of
        the FILEOPERATION can display how far it is, or stop it. There is nothing in here that needs forms.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Trash_Item {
	uint uId;								//Never given to another one, also not after this one is gone.
	char sOriginal[APPLICATION_MAX_PATH];	//The complete path that it had.
	char sPath[APPLICATION_MAX_PATH];		//Where it is now, in the trash.
	bool bDirectory;
	ui64 uSize;								//Of a directory: of everything in it.
	SYSFILETIME Deleted;					//When it was put there.
} TRASHITEM;

class TrashList {
public:
	TrashList(void);
	~TrashList(void);

	uint Count(void) const { return this->uCount; }
	const TRASHITEM *Get(uint uIndex) const { return &this->pItems[uIndex]; }
	const TRASHITEM *Find(const char *sPath) const;	//By where it is now. NULL if there is none.
	TRASHITEM *Add(void);							//All zeros. NULL without memory.
	void Clear(void);

private:
	TrashList(const TrashList &);
	TrashList &operator=(const TrashList &);

	TRASHITEM *pItems;
	uint uCount;
	uint uSpace;

private:
	void *pReserved[2];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Where a FILEOPERATION can be given, it has the reason when the result is false. All paths are complete ones.
namespace TrashBin {
	void Directory(char *sOut);				//"C:\Trash", also when it is not there yet. Room for APPLICATION_MAX_PATH.
	bool Prepare(void);						//Makes the directory if it is not there. False with FileSystem::LastErrorText().
	bool IsTrash(const char *sPath);		//Is it that directory?
	bool IsInside(const char *sPath);		//Is it something in that directory?

	//Can this be put there? Not what is in the trash already, not a directory that has the trash in it, and nothing when the disk of the trash can not
	//	be written: then it can only be deleted for good.
	bool CanPut(const char *sPath);
	//Moves a file, or a directory with everything in it, to the trash. If it is on another disk it is copied, and then deleted.
	bool Put(const char *sPath, FILEOPERATION *pOperation = NULL);

	bool List(TrashList *pOut);				//The newest first. False if it can not be read.
	bool IsEmpty(void);						//Quick, it does not open the database.
	uint Signature(void);					//Another number when something was added or taken away. Quick too.

	//Moves it back to where it was, or to sTo. Makes the directories of the path again that are gone. Never replaces anything: that is
	//	SFSERROR_EXISTS, and FreePath() finds another name.
	bool Restore(const TRASHITEM *pItem, const char *sTo = NULL, FILEOPERATION *pOperation = NULL);
	bool FreePath(const char *sPath, char *sOut);	//"C:\Files\Notes (2).txt" when Notes.txt is there. False if it gets too long.

	//For good:
	bool Delete(const TRASHITEM *pItem, FILEOPERATION *pOperation = NULL);
	bool Empty(FILEOPERATION *pOperation = NULL);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
