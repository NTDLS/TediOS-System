////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _EXPLORE_EXPLOREFORM_H_
#define _EXPLORE_EXPLOREFORM_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Explore, a Forms application laid out like the Explorer of Windows: the disks and their directories in a tree on the
        left, what is in the selected directory on the right.

    Above them are two rows of tool bars, as in the Explorer of Windows 7: Back, Forward, Up, the path, Refresh and the search box, and below
        them the commands for files.

    ExploreForm.cpp has the form, the tree and the list. Operations.cpp opens files, and connects the form to the commands for files that it shares
        with Desktop: FileCommands of the FileTools library. Refresh.cpp keeps the tree and the list the same as the disks.

    The directory of the Trash Bin displays another list, a TrashView, with where the files were. The tree does not open that directory.

    Where the bar between the tree and the list is, the widths of the columns, and the column that the list is sorted by, are kept in
        Settings.yaml.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "ExploreFormDesign.h"
#include "Common/FileTools/FileCommands.h"
#include "Common/FileTools/TrashView.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_PATH_SIZE		512
#define MAX_DISKS			16
#define TREE_WIDTH			210
#define NAV_HEIGHT			32		//The row of Back, Forward and the path,
#define COMMAND_HEIGHT		30		//and below it the one of the commands for files.
#define SEARCH_WIDTH		190		//Less in a narrow form.
#define SEARCH_SIZE			64
#define HISTORY_SIZE		32		//How far Back goes.

struct DIRECTORYWATCH;
struct LOCALWATCH;

//Of what the list displays of an item, see Refresh.cpp.
uint ItemNumber(const SYSFILEINFO *pInfo);

class ExploreForm : public ExploreFormDesign, private FileView {
public:
	ExploreForm(void);
	virtual ~ExploreForm(void);

	//Empty: the first hard disk. False if another Explore displays it: that one is in front. With bSelect, sPath is a file or directory: its
	//	directory is displayed with it selected, also when another Explore has that one.
	bool Start(const char *sPath, bool bSelect);

private:
	//ExploreForm.cpp, the disks, the tree and the list:
	const SYSDISKINFO *DiskOf(const char *sPath);
	bool IsReadOnly(void);					//The current directory can not be changed.
	void NodePath(TreeNode *pNode, char *sOut);
	TreeNode *FindNode(const char *sPath, bool bRead = true);	//NULL if it is not there.
	bool Navigate(const char *sPath, bool bQuiet = false);
	bool Before(const SYSFILEINFO *pA, const SYSFILEINFO *pB);	//In the list.
	void SortItems(SYSFILEINFO *pItems, int iCount);
	bool ReadItems(SYSFILEINFO **pOut, int *iOut);	//Those that the search box does not leave out.
	bool MatchesSearch(const SYSFILEINFO *pInfo);
	void FillList(void);					//The rows, from pItems.
	void LoadList(void);
	void PlaceControls(void);
	void ShowTrash(bool bShow);				//The list of the Trash Bin instead of the normal one.
	void FocusItems(void);					//The list that is displayed.
	void ChooseMenu(void);					//For the right button on the list and the tree: of what is selected.
	void SaveView(void);					//To Settings.yaml.
	void SelectName(const char *sName);		//In the list.
	void UpdateStatus(void);
	void UpdatePanels(void);
	bool TreeIsSource(void);				//The tree has the focus: commands work on the current directory.
	void UpdateButtons(void);				//Enables those of the tool bars that can be used now.
	void RunCommand(uint uCommand);			//A button of the command bar.
	void ClearSearch(void);
	void Travel(bool bBack);				//Back or Forward.
	void TravelSteps(bool bBack, int iSteps);	//Over several directories at once.
	void ApplyView(void);					//What the settings of the tab "Files" of Preferences say.
	void CheckTypedPaths(void);				//Forgets them when Preferences has deleted the file.
	void RememberDirectory(void);			//For the next start, see VIEW_START_IN_LAST.
	void OpenDirectory(const char *sPath);	//Here, or in another Explore, see VIEW_NEW_FORM.
	void OnPreferences(Component *pSender);
	void LoadTypedPaths(void);				//The paths that the user typed, for the path at the top,
	void SaveTypedPaths(void);				//from and to TypedPaths.yaml.

	//Refresh.cpp:
	void Refresh(void);
	void UpdateDisks(void);
	void UpdateDirectories(TreeNode *pNode);
	void UpdateOpen(TreeNode *pNode);
	void SyncNodes(TreeNode *pParent, char **sNames, const uint *pIcons, int iCount);
	bool UpdateList(void);
	void StartWatching(void);
	void Watch(const char *sPath);
	bool HasChanged(LOCALWATCH *pLocal);	//What a directory of this PC has to be read for again.
	void EndWatch(LOCALWATCH *pLocal);
	void EndUnwanted(void);					//The watches of directories that are closed now.
	void WatchOpen(TreeNode *pNode);
	bool CompareWatched(DIRECTORYWATCH *pWatch);
	void CheckChanges(void);
	bool IsSilent(const char *sPath);

	void OnTreeSelect(Component *pSender);
	void OnTreeExpand(Component *pSender);
	void OnListSelect(Component *pSender);
	void OnListActivate(Component *pSender);
	void OnListSort(Component *pSender);
	void OnColumnResized(Component *pSender);
	void OnBar(Component *pSender);
	void OnViewOpening(Component *pSender);
	void OnViewButton(Component *pSender);
	void OnBack(Component *pSender);
	void OnForward(Component *pSender);
	void OnSearch(Component *pSender);
	void OnFind(Component *pSender);
	void OnFocusMoved(Component *pSender);
	void OnNewDirectory(Component *pSender);
	void OnCut(Component *pSender);
	void OnCopy(Component *pSender);
	void OnPaste(Component *pSender);
	void OnRename(Component *pSender);
	void OnDelete(Component *pSender);
	void OnProperties(Component *pSender);
	void OnShowExtensions(Component *pSender);
	void OnShowHidden(Component *pSender);
	void OnTrashActivate(Component *pSender);
	void OnRestore(Component *pSender);
	void OnEmpty(Component *pSender);
	void OnExit(Component *pSender);
	void OnDiskTimer(Component *pSender);
	void OnUp(Component *pSender);
	void OnRefresh(Component *pSender);
	void OnAddress(Component *pSender);
	void OnAddressChosen(Component *pSender);
	void OnAddressCancelled(Component *pSender);
	void OnHistory(Component *pSender);
	void OnHistoryItem(Component *pSender);
	void OnKeys(Component *pSender);
	void OnAbout(Component *pSender);
	void OnItemDrag(Component *pSender);
	void OnFilesOver(Component *pSender);
	void OnFilesDrop(Component *pSender);

protected:
	virtual bool OnKeyDown(const KEYPRESS *pKey);
	virtual void OnResize(void);

private:
	//Operations.cpp, a FileView:
	virtual Form *OwnerForm(void) { return this; }
	virtual void SelectedFiles(PathList *pOut);
	virtual void CurrentDirectory(char *sOut);
	virtual bool CanOpen(uint uSelected);
	virtual void OpenSelected(void);
	virtual void FileMoved(const char *sFrom, const char *sTo);
	virtual void FilesChanged(const char *sSelect);
	virtual void ShowStatus(const char *sText);
	virtual bool ShowFile(const char *sPath);

	void Open(int iItem);
	void OpenFile(const char *sPath);
	void OpenAddress(void);				//What the user typed as the path, or clicked in it.
	void GoUp(void);
	bool DropDirectory(Component *pTarget, char *sOut);	//The directory that a drop on the tree or the list goes into.
	char **ReadNames(const char *sDirectory, int *iCount);	//The names in a directory, NULL if it failed.
	void FreeNames(char **sNames, int iCount);
	void Fail(const char *sWhat, const char *sPath);	//Displays the last error of the file system.

	FileCommands Files;
	ContextMenu ItemMenu;		//On the list and the tree.
	ContextMenu DiskMenu;		//On a disk in the tree.
	ContextMenu TrashMenu;		//On the directory of the Trash Bin,
	ContextMenu TrashItemMenu;	//and on what is in it.
	ContextMenu HistoryMenu;	//The directories that Back and Forward go to.
	bool bTrash;				//It is displayed.
	int iTreeWidth;

	SYSDISKINFO Disks[MAX_DISKS];
	int iDiskCount;
	bool bSyncing;				//The tree is being changed by Navigate(), not by the user.

	char sDirectory[MAX_PATH_SIZE];
	SYSFILEINFO *pItems;		//What is in it, in the order of the list: directories first.
	int iItemCount;
	char sListed[MAX_PATH_SIZE];	//The directory that they are of. sDirectory can be another one until Refresh().
	uint uSettingChecked;		//When the settings of the View menu were read.
	uint uListedSum;			//Of ItemNumber() of everything in the directory, also what the search box leaves out.
	char sSearch[SEARCH_SIZE];	//What the items in the list have in their name, "" for all.
	bool bPasteable;			//There were files on the clipboard when the buttons were updated.
	char *pBack[HISTORY_SIZE];	//The directories that were displayed before, the last one at the end,
	int iBack;
	char *pForward[HISTORY_SIZE];	//and those that Back left.
	int iForward;
	bool bPathsSaved;			//The typed paths are in their file.
	bool bTravelling;			//Navigate() is called by Back or Forward.
	DIRECTORYWATCH *pWatches[2];	//For the disks of this PC, and the drives of a Remote Desktop client. NULL without memory.
	LOCALWATCH *pLocal;				//What the kernel tells about the directories of this PC. NULL without memory.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
