////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DESKTOP_TASKMENU_H_
#define _DESKTOP_TASKMENU_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    TaskMenuForm: the menu of the Task button, in two columns. At the left what is pinned (see FileTools/TaskPins.h), "All applications" with the
        directory TaskMenu, and a box to search them: what is typed there displays the 5 best matches, and Enter opens the marked one. At the right the
        places and system items, and Shutdown.

    The right button on an item at the left has a menu to open, pin, unpin, rename and move it. Pinned items can also be dragged to another place.

    It only pins and chooses: when something was chosen it closes and raises Chosen, and Command() and Entry() say what. The taskbar does it.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/Forms/Forms.h"
#include "Common/FileTools/TaskPins.h"
#include "Common/Forms/RecentItems.h"
#include "Common/FileTools/TaskMenuSettings.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TASKMENU_MAX_NODES		256		//Files and directories in Menu.
#define TASKMENU_MAX_HITS		5		//Of a search.
#define TASKMENU_MAX_RIGHT		12		//Items of the column at the right.

//What was chosen, the others are in TaskMenuSettings.h.
#define TASKMENU_NONE			0
#define TASKMENU_ENTRY			1		//A file of Menu, see Entry().
#define TASKMENU_RENAME			12		//The pinned item Entry().
#define TASKMENU_PROPERTIES		13		//Of Entry().
#define TASKMENU_TO_TASKBAR		14		//A shortcut for Entry() in the directory Taskbar.
#define TASKMENU_RECENT_FILE	15		//ChosenFile() with the application of Entry().
#define TASKMENU_LOCATION		16		//Of the shortcut Entry().

struct DesktopEntry;

//A file or directory of Menu. The ones in a directory follow it.
struct TaskNode {
	const DesktopEntry *pEntry;
	int iParent;		//-1 in Menu itself.
	int iDepth;
	bool bFolder;
	bool bExpanded;
	bool bNew;			//Not opened yet, a directory when something in it is.
};

//A line of one of the columns.
struct TaskRow {
	const char *sText;
	uint uCommand;		//TASKMENU_*, TASKMENU_NONE for a directory.
	int iNode;			//-1 for one that is not of Menu.
	int iPin;			//-1 for one that is not pinned.
	int iRecent;		//-1 for one that is not of the recent ones.
	int iFound;			//-1 for one that the search did not find outside the menu.
};

//Without the menu of the right button: that would close the Task menu.
class TaskSearchBox : public TextBox {
protected:
	virtual ContextMenu *ClickMenu(void) { return NULL; }
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class TaskMenuForm : public Form {
public:
	TaskMenuForm(void);
	virtual ~TaskMenuForm(void);

	void Open(bool bSelectFirst);	//Above the taskbar. bSelectFirst marks the first item, for the keys.
	bool WasJustClosed(void);		//By the press that is being handled now.

	//Reads Menu when it was not yet, or its files have changed. Not while it is open.
	void Check(void);
	void Forget(void) { this->uSignature = 0; }	//Check() then reads it again.
	void Opened(const char *sApplication);		//Its items are not new any more.

	uint Command(void) { return this->uCommand; }		//TASKMENU_*, after Chosen.
	const DesktopEntry *Entry(void) { return this->pEntry; }
	int ChosenPage(void) { return this->iPage; }		//For TASKMENU_PAGE.
	const char *ChosenFile(void) { return this->sFile; }		//For TASKMENU_RECENT_FILE.
	EventHandler Chosen;

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);
	virtual void OnMouseMove(const MOUSEEVENT *pMouse);
	virtual void OnMouseUp(const MOUSEEVENT *pMouse);
	virtual bool OnMouseWheel(const MOUSEEVENT *pMouse);
	virtual bool OnPreviewKey(const KEYPRESS *pKey);
	virtual void OnClosed(void);

private:
	//What the column at the left displays.
	enum VIEW { VIEW_HOME, VIEW_ALL, VIEW_SEARCH };

	void Free(void);
	void ReadDirectory(const char *sDirectory, int iParent, int iDepth);
	void ReadPins(void);
	void SearchMore(const char *sWords);	//Applications, preference pages and files, under headings.
	void SearchTyped(const char *sWords);	//The text as a path or a command line.
	void AddGroup(const char *sHeading, TaskIndex *pIndex, int iMost, const char *sWords);
	void AddPages(const char *sWords);
	TaskRow *InsertRow(int iAt, const char *sText, uint uCommand);
	int AddFound(const char *sPath);		//Its place in pFound, -1 if it is not there.
	bool CanSelect(int iRow) { return iRow >= this->iRows || this->Rows[iRow].uCommand != TASKMENU_HEADING; }
	void ReadRecent(void);
	void ReadSeen(void);			//Marks what is new.
	void SaveSeen(void);
	void MarkFolders(void);
	void Dismiss(int iNode);		//It, and what is in it, is not new any more.
	void ShowFiles(int iRow);		//The recent files of its application.
	bool HasFiles(const TaskRow *pRow);
	const DesktopEntry *EntryOf(const TaskRow *pRow);	//NULL for one without a file.
	void BuildRows(void);			//Of the left column.
	void BuildRight(void);
	void Search(const char *sWords);
	void AddHit(const char *sText, uint uCommand, int iNode, int iPin, int *piScores);
	void ShowItemMenu(int iRow);
	void Pick(uint uCommand, const DesktopEntry *pChosen);	//Closes and raises Chosen.
	void PinsChanged(void);
	void DropPin(int iRow);			//The dragged one, in front of the item at that row.
	void OnItemOpen(Component *pSender);
	void OnItemRemove(Component *pSender);
	void OnItemDismiss(Component *pSender);
	void OnFile(Component *pSender);
	void OnItemPin(Component *pSender);
	void OnItemRename(Component *pSender);
	void OnItemUp(Component *pSender);
	void OnItemDown(Component *pSender);
	void OnItemTaskbar(Component *pSender);
	void OnItemProperties(Component *pSender);
	void OnItemLocation(Component *pSender);
	void OnWatch(Component *pSender);
	bool IsVisible(int iNode);		//All directories that it is in are expanded.

	int VisibleRows(void);
	void Show(int iColumn, int iIndex);		//Marks it, and scrolls so that it is seen.
	bool Hit(int iX, int iY, int *piColumn, int *piIndex);
	int RightTop(int iIndex);
	void Choose(int iColumn, int iIndex);
	void SetView(VIEW eNew);
	void Toggle(int iNode);

	void PaintLeft(Painter *pPainter, int iRow, int iTop, bool bHot);
	void PaintRight(Painter *pPainter);

	void OnSearchChanged(Component *pSender);
	void OnDeactivated(Component *pSender);

	TaskSearchBox Box;

	TaskNode Nodes[TASKMENU_MAX_NODES];
	int iNodes;
	DesktopEntry *pBlocks[TASKMENU_MAX_NODES];	//What was read, one for each directory.
	int iBlocks;
	uint uSignature;

	TaskPins *pPins;
	DesktopEntry *pPinEntries;		//One for each pinned item, uKind is ENTRY_GONE when its file is not there.
	uint uPinSignature;

	TaskMenuSettings Settings;
	int iRowHeight;					//With large or small icons.
	int iIcon;

	DesktopEntry *pRecent;			//The recent applications that are not pinned.
	int iRecent;
	uint uRecentSignature;
	RecentPath WithFiles[RECENT_MAX_APPLICATIONS * 2];
	uint uWithFiles;

	ContextMenu ItemMenu;
	ContextMenu FileMenu;			//The recent files.
	RecentPath Files[RECENT_MAX_FILES];
	char sFile[APPLICATION_MAX_PATH];
	int iMenuRow;					//That the menu is for.
	Timer Watch;					//While that menu is open.

	int iDragRow;					//Pressed, and may be dragged. -1 for none.
	int iDragFrom;					//Where the mouse went down.
	int iDropRow;					//In front of which it would go, -1 while it is not dragged.

	VIEW eView;
	TaskRow Rows[TASKMENU_MAX_NODES];
	TaskHabits Habits;
	TaskIndex Applications;			//Read with the first search after the menu opens.
	TaskIndex FilesFound;
	bool bIndexed;
	DesktopEntry *pFound;			//What the search displays besides the menu.
	int iFound;
	char sRunText[APPLICATION_MAX_PATH];	//"Run ping google.com"
	int iPage;
	int iRows;
	int iScroll;				//The first row that is displayed.
	TaskRow Right[TASKMENU_MAX_RIGHT];
	int iRight;					//The last one is Shutdown.
	int iPlaces;				//Of them above the line.
	bool bPower;				//Restart and Exit are displayed too.

	int iHotColumn;				//0 the left, 1 the right.
	int iHot;					//-1 for none. Left: iRows is "All applications" or "Back". Right: iRight is the arrow beside Shutdown.

	uint uCommand;
	const DesktopEntry *pEntry;
	uint uClosedAt;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
