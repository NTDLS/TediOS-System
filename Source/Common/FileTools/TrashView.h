////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETOOLS_TRASHVIEW_H_
#define _FILETOOLS_TRASHVIEW_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    TrashView: a ListView with what is in the Trash Bin: the name, the size, when it was deleted and where it was. Explore displays it for the directory
        of the trash.

        this->Trash.Load();
        this->Trash.SelectedFiles(&Paths);      //For FileCommands: their paths in the trash.

    A click on the head of a column sorts it. Check() is for a timer: other applications delete and restore too.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Forms/Forms.h"
#include "../Trash/Trash.h"
#include "FilePaths.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class TrashView : public ListView {
public:
	TrashView(void);
	virtual ~TrashView(void);

	bool Load(void);						//Reads it. What was selected stays selected. False if it can not be read.
	bool Check(void);						//Reads it again if something was added or taken away, true if so.
	void SelectedFiles(PathList *pOut);
	const TRASHITEM *Item(int iRow);		//NULL if there is no such row.

private:
	bool Before(const TRASHITEM *pA, const TRASHITEM *pB);
	void Fill(void);						//The rows, in the order that the user has chosen.
	void OnSort(Component *pSender);

	TrashList Items;
	uint uSignature;						//Of the trash when it was read.
	uint uWatch;							//Of the directory of the trash, 0 if it can not be watched.

protected:
	//Room for new virtual functions, see Documentation\Kernel\Compatibility.md.
	virtual void ReservedTrashView1(void);
	virtual void ReservedTrashView2(void);

private:
	void *pReserved[4];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
