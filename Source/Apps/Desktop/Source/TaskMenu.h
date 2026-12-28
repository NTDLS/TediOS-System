////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DESKTOP_TASKMENU_H_
#define _DESKTOP_TASKMENU_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    TaskMenuForm: the menu of the Task button, in two columns. At the left what is pinned (see FileTools/TaskPins.h), "All applications" with the
        directory Menu, and a box to search them: what is typed there displays the 5 best matches, and Enter opens the marked one. At the right the
        places and system items, and Shutdown.

    The right button on an item at the left has a menu to open, pin, unpin, rename and move it. Pinned items can also be dragged to another place.

    It only pins and chooses: when something was chosen it closes and raises Chosen, and Command() and Entry() say what. The taskbar does it.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/Forms/Forms.h"
#include "Common/FileTools/TaskPins.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TASKMENU_MAX_NODES		256		//Files and directories in Menu.
#define TASKMENU_MAX_HITS		5		//Of a search.
#define TASKMENU_MAX_RIGHT		12		//Items of the column at the right.

//What was chosen.
#define TASKMENU_NONE			0
#define TASKMENU_ENTRY			1		//A file of Menu, see Entry().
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
#define TASKMENU_RENAME			12		//The pinned item Entry().
#define TASKMENU_PROPERTIES		13		//Of Entry().
#define TASKMENU_TO_TASKBAR		14		//A shortcut for Entry() in the directory Taskbar.

struct DesktopEntry;

//A file or directory of Menu. The ones in a directory follow it.
struct TaskNode {
	const DesktopEntry *pEntry;
	int iParent;		//-1 in Menu itself.
	int iDepth;
	bool bFolder;
	bool bExpanded;
};

//A line of one of the columns.
struct TaskRow {
	const char *sText;
	uint uCommand;		//TASKMENU_*, TASKMENU_NONE for a directory.
	int iNode;			//-1 for one that is not of Menu.
	int iPin;			//-1 for one that is not pinned.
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

	uint Command(void) { return this->uCommand; }		//TASKMENU_*, after Chosen.
	const DesktopEntry *Entry(void) { return this->pEntry; }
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
	void OnItemPin(Component *pSender);
	void OnItemRename(Component *pSender);
	void OnItemUp(Component *pSender);
	void OnItemDown(Component *pSender);
	void OnItemTaskbar(Component *pSender);
	void OnItemProperties(Component *pSender);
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

	ContextMenu ItemMenu;
	MenuItem *pPinItem;
	MenuItem *pRenameItem;
	MenuItem *pUpItem;
	MenuItem *pDownItem;
	int iMenuRow;					//That the menu is for.
	Timer Watch;					//While that menu is open.

	int iDragRow;					//Pressed, and may be dragged. -1 for none.
	int iDragFrom;					//Where the mouse went down.
	int iDropRow;					//In front of which it would go, -1 while it is not dragged.

	VIEW eView;
	TaskRow Rows[TASKMENU_MAX_NODES];
	int iRows;
	int iScroll;				//The first row that is displayed.
	TaskRow Right[TASKMENU_MAX_RIGHT];
	int iRight;					//The last one is Shutdown.
	bool bPower;				//Restart and Exit are displayed too.

	int iHotColumn;				//0 the left, 1 the right.
	int iHot;					//-1 for none. Left: iRows is "All applications" or "Back". Right: iRight is the arrow beside Shutdown.

	uint uCommand;
	const DesktopEntry *pEntry;
	uint uClosedAt;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
