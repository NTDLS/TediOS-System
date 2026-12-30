////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _EXPLORE_EXPLOREFORM_CPP_
#define _EXPLORE_EXPLOREFORM_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The form of Explore: the menus, the tool bars, the tree of disks and directories, the list of the current directory and the status
        bar. See ExploreForm.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/sprintf.H"
#include "Common/Application/API.h"

#include "Common/FileTools/ViewSettings.h"
#include "Common/Forms/FileIcons.h"
#include "Common/FileTools/Shortcut.h"
#include "Common/Trash/Trash.h"
#include "ExploreForm.h"
#include "Common/FileTools/DesktopSettings.h"
#include "TOSVersion.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

enum{
	COLUMN_NAME,
	COLUMN_SIZE,
	COLUMN_TYPE,
	COLUMN_MODIFIED,
	COLUMNS
};

#define MIN_TREE_WIDTH	80
#define MIN_LIST_WIDTH	160
#define ADDRESS_TOP		4
#define ADDRESS_HEIGHT	24
#define NAV_WIDTH		92		//Of Back, Forward, the recent places and Up,
#define RELOAD_WIDTH	30		//and of Refresh.
#define LAST_FILE		"LastDirectory.yaml"	//In the directory of Explore.
#define HISTORY_ROWS	10		//That the menu of the recent places has of Back and of Forward.
#define MIN_SEARCH		90

//The names in Settings.yaml. The first column gets the rest of the width.
static const char *gWidthSettings[COLUMNS] = { "", "sizeWidth", "typeWidth", "modifiedWidth" };

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ExploreForm::ExploreForm(void)
{
	this->sDirectory[0] = '\0';
	this->pItems = NULL;
	this->iItemCount = 0;
	this->bTrash = false;
	this->iDiskCount = 0;
	this->bSyncing = false;
	this->sListed[0] = '\0';
	this->uSettingChecked = GetTickCount();
	this->uListedSum = 0;
	this->sSearch[0] = '\0';
	this->bPasteable = false;
	this->iBack = 0;
	this->iForward = 0;
	this->bTravelling = false;
	this->bPathsSaved = false;
	this->pLocal = NULL;
	(void)ViewSettings::Check();	//Before the threads use them.

	//The menus. The commands for files are the same ones on the menu bar and on the menus of the right button.
	this->Files.SetView(this);
	this->Files.AddTo(this->FileMenu, FILECOMMAND_OPEN | FILECOMMAND_RUN | FILECOMMAND_OPEN_WITH | FILECOMMAND_NEW_DIRECTORY | FILECOMMAND_RESTORE | FILECOMMAND_RENAME
		| FILECOMMAND_DELETE | FILECOMMAND_DELETE_FOREVER | FILECOMMAND_EMPTY_TRASH | FILECOMMAND_EXTRACT | FILECOMMAND_ADD_TO_ZIP | FILECOMMAND_DISK_PROPERTIES | FILECOMMAND_PROPERTIES, true);
	this->FileMenu->AddSeparator();
	this->FileMenu->Add("E&xit", this, &ExploreForm::OnExit);
	this->Files.AddTo(this->EditMenu, FILECOMMAND_CUT | FILECOMMAND_COPY | FILECOMMAND_PASTE | FILECOMMAND_COPY_NAME | FILECOMMAND_COPY_PATH, true);

	this->Files.AddTo(&this->ItemMenu, FILECOMMANDS_ITEM, false);
	this->Files.AddTo(&this->DiskMenu, FILECOMMAND_OPEN | FILECOMMAND_PASTE | FILECOMMAND_COPY_PATH | FILECOMMAND_NEW_DIRECTORY
		| FILECOMMAND_DISK_PROPERTIES, false);
	this->Files.AddTo(&this->TrashMenu, FILECOMMANDS_TRASH, false);
	this->Files.AddTo(&this->TrashItemMenu, FILECOMMANDS_IN_TRASH, false);

	AppSettings Settings("Explore");
	this->iTreeWidth = Settings.Get("treeWidth", TREE_WIDTH);
	this->Tree.SetContextMenu(&this->ItemMenu);
	const int iTimeWidth = Painter::TextWidth("0") * (Application::Prefs()->FileTimeWidth() + 2) + 8;
	this->List.SetColumnUnits(COLUMN_SIZE);
	for(int iColumn = COLUMN_SIZE; iColumn < COLUMNS; iColumn++)
	{
		this->List.SetColumnWidth(iColumn, Settings.Get(gWidthSettings[iColumn], (iColumn == COLUMN_MODIFIED) ? iTimeWidth : this->List.ColumnWidth(iColumn)));
	}
	const int iSort = Settings.Get("sortColumn", COLUMN_NAME);
	this->List.SetSort((iSort >= 0 && iSort < COLUMNS) ? iSort : COLUMN_NAME, Settings.Get("sortDown", 0) != 0);
	this->List.SetContextMenu(&this->ItemMenu);
	this->Trash.SelectedRowChanged.Add(this, &ExploreForm::OnListSelect);
	this->Trash.RowActivated.Add(this, &ExploreForm::OnTrashActivate);
	this->Trash.SetContextMenu(&this->TrashItemMenu);
	this->Trash.GotFocus.Add(this, &ExploreForm::OnFocusMoved);
	this->LoadTypedPaths();
	this->ApplyView();
	this->StartWatching();
}

ExploreForm::~ExploreForm(void)
{
	free(this->pItems);
	for(int i = 0; i < this->iBack; i++)
	{
		free(this->pBack[i]);
	}
	for(int i = 0; i < this->iForward; i++)
	{
		free(this->pForward[i]);
	}
}

void ExploreForm::PlaceControls(void)
{
	const Rect rContent = this->ContentRect();
	const int iTop = rContent.iY + NAV_HEIGHT + COMMAND_HEIGHT;
	const int iHeight = rContent.iHeight - NAV_HEIGHT - COMMAND_HEIGHT;
	const int iMost = rContent.iWidth - MIN_LIST_WIDTH - SPLITTER_SIZE;
	int iTree = (this->iTreeWidth > iMost) ? iMost : this->iTreeWidth;
	iTree = (iTree < MIN_TREE_WIDTH) ? MIN_TREE_WIDTH : iTree;

	//Back, Forward, Up, the path, Refresh and the search box.
	int iSearch = rContent.iWidth / 4;
	iSearch = (iSearch > SEARCH_WIDTH) ? SEARCH_WIDTH : (iSearch < MIN_SEARCH) ? MIN_SEARCH : iSearch;
	const int iSearchLeft = rContent.iWidth - iSearch - 6;
	this->NavBar.SetBounds(rContent.iX, rContent.iY + 2, NAV_WIDTH, TOOLBAR_DEFAULT_HEIGHT);
	this->Address.SetBounds(rContent.iX + NAV_WIDTH, rContent.iY + ADDRESS_TOP, iSearchLeft - NAV_WIDTH - RELOAD_WIDTH - 2, ADDRESS_HEIGHT);
	this->ReloadBar.SetBounds(rContent.iX + iSearchLeft - RELOAD_WIDTH - 2, rContent.iY + 2, RELOAD_WIDTH, TOOLBAR_DEFAULT_HEIGHT);
	this->Search.SetBounds(rContent.iX + iSearchLeft, rContent.iY + ADDRESS_TOP, iSearch, ADDRESS_HEIGHT);
	this->CommandBar.SetBounds(rContent.iX, rContent.iY + NAV_HEIGHT, rContent.iWidth, TOOLBAR_DEFAULT_HEIGHT);

	const bool bTree = ViewSettings::Get(VIEW_SHOW_TREE);
	this->Tree.SetVisible(bTree);
	this->Bar.SetVisible(bTree);
	this->Tree.SetBounds(rContent.iX, iTop, iTree, iHeight);
	this->Bar.SetLimits(rContent.iX + MIN_TREE_WIDTH, rContent.iX + iMost);
	this->Bar.SetBounds(rContent.iX + iTree, iTop, SPLITTER_SIZE, iHeight);
	const int iLeft = bTree ? iTree + SPLITTER_SIZE : 0;
	this->List.SetBounds(rContent.iX + iLeft, iTop, rContent.iWidth - iLeft, iHeight);
	this->Trash.SetBounds(rContent.iX + iLeft, iTop, rContent.iWidth - iLeft, iHeight);
}

//The files are displayed again by the caller, see Refresh().
void ExploreForm::ApplyView(void)
{
	this->Status.SetVisible(ViewSettings::Get(VIEW_SHOW_STATUS));
	this->List.SetSingleClick(ViewSettings::Get(VIEW_SINGLE_CLICK));
	this->PlaceControls();
	if(this->Tree.Focused() && !ViewSettings::Get(VIEW_SHOW_TREE))
	{
		this->FocusItems();
	}
	if(!ViewSettings::Get(VIEW_REMEMBER_PATHS))
	{
		this->Address.ClearRecent();
		this->bPathsSaved = false;
	}
	else if(!this->Address.RecentCount())
	{
		this->LoadTypedPaths();
	}
	this->FillList();
}

void ExploreForm::RememberDirectory(void)
{
	if(!ViewSettings::Get(VIEW_START_IN_LAST))
	{
		return;
	}
	char sFile[APPLICATION_MAX_PATH];
	AppSettings::GetPath("Explore", LAST_FILE, sFile);
	const SETTING Setting = { "directory", this->sDirectory };
	(void)SettingsFile::Write(sFile, &Setting, 1);	//On a CD it can not be kept.
}

//The directory that was displayed last, "" if it is not wanted or not there.
static void LastDirectory(char *sOut)
{
	sOut[0] = '\0';
	if(!ViewSettings::Get(VIEW_START_IN_LAST))
	{
		return;
	}
	char sFile[APPLICATION_MAX_PATH];
	AppSettings::GetPath("Explore", LAST_FILE, sFile);
	char *sText = SettingsFile::Read(sFile);
	if(!sText)
	{
		return;
	}
	char *pNext = sText;
	char *sName;
	char *sValue;
	if(SettingsFile::Next(&pNext, &sName, &sValue) && FilePaths::IsDirectory(sValue))
	{
		snprintf(sOut, MAX_PATH_SIZE, "%s", sValue);
	}
	delete [] sText;
}

void ExploreForm::ShowTrash(bool bShow)
{
	if(bShow == this->bTrash)
	{
		return;
	}
	const bool bFocused = this->List.Focused() || this->Trash.Focused();
	this->bTrash = bShow;
	this->List.SetVisible(!bShow);
	this->Trash.SetVisible(bShow);
	//The command bar has what can be done there.
	this->NewDirectoryButton->SetVisible(!bShow);
	this->PasteButton->SetVisible(!bShow);
	this->RenameButton->SetVisible(!bShow);
	this->RestoreButton->SetVisible(bShow);
	this->EmptyButton->SetVisible(bShow);
	this->Search.SetEnabled(!bShow);	//That list is not searched.
	this->PlaceControls();
	if(bFocused)
	{
		this->FocusItems();
	}
}

void ExploreForm::FocusItems(void)
{
	this->bTrash ? this->Trash.Focus() : this->List.Focus();
}

//The directory of the Trash Bin has a menu of its own, and so have the disks in the tree.
void ExploreForm::ChooseMenu(void)
{
	char sPath[MAX_PATH_SIZE] = "";
	TreeNode *pNode = this->Tree.SelectedNode();
	if(pNode)
	{
		this->NodePath(pNode, sPath);
	}
	this->Tree.SetContextMenu((pNode && !pNode->Parent()) ? &this->DiskMenu : TrashBin::IsTrash(sPath) ? &this->TrashMenu : &this->ItemMenu);

	const int iRow = this->List.SelectedRow();
	sPath[0] = '\0';
	if(iRow >= 0 && iRow < this->iItemCount && this->List.IsSelected(iRow))
	{
		FilePaths::Join(sPath, this->sDirectory, this->pItems[iRow].sName);
	}
	this->List.SetContextMenu(TrashBin::IsTrash(sPath) ? &this->TrashMenu : &this->ItemMenu);
}

void ExploreForm::OnResize(void)
{
	Form::OnResize();
	this->PlaceControls();
}

void ExploreForm::OnBar(Component *pSender)
{
	this->iTreeWidth = this->Bar.Position() - this->ContentRect().iX;
	this->PlaceControls();
	this->SaveView();
}

void ExploreForm::OnColumnResized(Component *pSender)
{
	this->SaveView();
}

void ExploreForm::SaveView(void)
{
	AppSettings Settings("Explore");
	Settings.Set("treeWidth", this->iTreeWidth);
	for(int iColumn = COLUMN_SIZE; iColumn < COLUMNS; iColumn++)
	{
		Settings.Set(gWidthSettings[iColumn], this->List.ColumnWidth(iColumn));
	}
	Settings.Set("sortColumn", this->List.SortColumn());
	Settings.Set("sortDown", this->List.SortDown() ? 1 : 0);
	(void)Settings.Save();	//On a CD it can not be kept.
}

//A directory as it is displayed and compared: "C:\Games", but "C:\". sOut has room for MAX_PATH_SIZE.
static void Normalize(const char *sPath, char *sOut)
{
	strncpy(sOut, sPath, MAX_PATH_SIZE - 1);
	sOut[MAX_PATH_SIZE - 1] = '\0';
	const int iLength = strlen(sOut);
	if(iLength > 3 && sOut[iLength - 1] == '\\')
	{
		sOut[iLength - 1] = '\0';
	}
	if(strlen(sOut) == 2 && sOut[1] == ':')
	{
		strcat(sOut, "\\");
	}
}

bool ExploreForm::Start(const char *sStart, bool bSelect)
{
	this->UpdateDisks();

	char sPath[MAX_PATH_SIZE];
	sPath[0] = '\0';
	if(sStart[0] && !FullPath(sStart, sPath))
	{
		sPath[0] = '\0';
	}
	char sSelect[FILE_MAX_NAME] = "";
	if(bSelect && sPath[0] && !FilePaths::IsRoot(sPath))
	{
		char sParent[MAX_PATH_SIZE];
		snprintf(sSelect, sizeof(sSelect), "%s", FilePaths::NameOf(sPath));
		FilePaths::ParentOf(sPath, sParent);
		strcpy(sPath, sParent);
	}
	if(!sPath[0])
	{
		LastDirectory(sPath);
	}
	if(!sPath[0])
	{
		for(int iDisk = 0; iDisk < this->iDiskCount && !sPath[0]; iDisk++)
		{
			if(this->Disks[iDisk].uType == DISKTYPE_HARD)
			{
				snprintf(sPath, sizeof(sPath), "%c:\\", this->Disks[iDisk].cLetter);
			}
		}
	}
	if(!sPath[0] && this->iDiskCount > 0)
	{
		snprintf(sPath, sizeof(sPath), "%c:\\", this->Disks[0].cLetter);
	}
	//Before anything is displayed: the Explore that has this directory comes to the front instead.
	char sKey[MAX_PATH_SIZE];
	Normalize(sPath, sKey);
	if(sKey[0] && !sSelect[0] && !Instance::Claim(sKey))
	{
		return false;
	}
	if(sPath[0] && !this->Navigate(sPath) && sPath[3])
	{
		sPath[3] = '\0'; //The directory is not there: its disk.
		this->Navigate(sPath);
	}
	if(this->Tree.SelectedNode())
	{
		this->Tree.SelectedNode()->Expand();
	}
	if(sSelect[0])
	{
		this->SelectName(sSelect);
	}
	this->FocusItems();
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The disks and the tree:

const SYSDISKINFO *ExploreForm::DiskOf(const char *sPath)
{
	for(int iDisk = 0; iDisk < this->iDiskCount; iDisk++)
	{
		if(this->Disks[iDisk].cLetter == ToUpper(sPath[0]))
		{
			return &this->Disks[iDisk];
		}
	}
	return NULL;
}

bool ExploreForm::IsReadOnly(void)
{
	const SYSDISKINFO *pDisk = this->DiskOf(this->sDirectory);
	return !pDisk || pDisk->bReadOnly;
}

void ExploreForm::NodePath(TreeNode *pNode, char *sOut)
{
	if(!pNode->Parent())
	{
		snprintf(sOut, MAX_PATH_SIZE, "%c:\\", pNode->Text()[0]);
		return;
	}
	char *sParent = (char *)malloc(MAX_PATH_SIZE);
	this->NodePath(pNode->Parent(), sParent);
	FilePaths::Join(sOut, sParent, pNode->Text());
	free(sParent);
}

static TreeNode *FindChild(TreeNode *pNode, const char *sName)
{
	TreeNode *pChild = pNode->FirstChild();
	while(pChild && strcmpi(pChild->Text(), sName) != 0)
	{
		pChild = pChild->Next();
	}
	return pChild;
}

//With bRead, directories that the tree does not have yet are read. The tree is only right about those that are open.
TreeNode *ExploreForm::FindNode(const char *sPath, bool bRead)
{
	TreeNode *pNode = this->Tree.FirstNode();
	while(pNode && ToUpper(pNode->Text()[0]) != ToUpper(sPath[0]))
	{
		pNode = pNode->Next();
	}
	if(!pNode || strlen(sPath) <= 3)
	{
		return pNode;
	}

	//Each directory in the path, after "C:\".
	const char *sRest = sPath + 3;
	while(pNode && *sRest)
	{
		char sName[FILE_MAX_NAME];
		int iLength = 0;
		while(*sRest && *sRest != '\\' && iLength < FILE_MAX_NAME - 1)
		{
			sName[iLength++] = *sRest++;
		}
		sName[iLength] = '\0';
		sRest += (*sRest == '\\') ? 1 : 0;

		TreeNode *pChild = FindChild(pNode, sName);
		if(!pChild && bRead)
		{
			this->UpdateDirectories(pNode);
			pChild = FindChild(pNode, sName);
		}
		pNode = pChild;
	}
	return pNode;
}

void ExploreForm::OnTreeExpand(Component *pSender)
{
	TreeNode *pNode = this->Tree.ExpandingNode();
	if(pNode)
	{
		this->UpdateDirectories(pNode); //Also if it was open before: it can have changed since.
	}
}

void ExploreForm::OnTreeSelect(Component *pSender)
{
	TreeNode *pNode = this->Tree.SelectedNode();
	this->ChooseMenu();
	if(this->bSyncing || !pNode)
	{
		return;
	}
	char sPath[MAX_PATH_SIZE];
	this->NodePath(pNode, sPath);
	if(strcmpi(sPath, this->sDirectory) != 0)
	{
		this->Navigate(sPath);
	}
	const int iSelected = this->Tree.SelectedCount();
	if(iSelected > 1)
	{
		snprintf(sPath, sizeof(sPath), "%d directories selected", iSelected);
		this->Status.SetText(sPath);
	}
	this->UpdateButtons();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The list:

//Adds a directory to those of Back or Forward. The oldest one goes when there is no room.
static void Remember(char **pList, int *iCount, const char *sDirectory)
{
	if(*iCount >= HISTORY_SIZE)
	{
		free(pList[0]);
		memmove(pList, pList + 1, (HISTORY_SIZE - 1) * sizeof(char *));
		(*iCount)--;
	}
	char *sCopy = (char *)malloc(strlen(sDirectory) + 1);
	if(sCopy)
	{
		strcpy(sCopy, sDirectory);
		pList[(*iCount)++] = sCopy;
	}
}

//Goes to the last directory of Back or Forward that is still there, and remembers this one in the other list.
void ExploreForm::Travel(bool bBack)
{
	char **pFrom = bBack ? this->pBack : this->pForward;
	int *iFrom = bBack ? &this->iBack : &this->iForward;
	char sLeft[MAX_PATH_SIZE];
	strcpy(sLeft, this->sDirectory);
	while(*iFrom)
	{
		char *sTarget = pFrom[--(*iFrom)];
		this->bTravelling = true;
		const bool bThere = strcmpi(sTarget, sLeft) != 0 && this->Navigate(sTarget, true);
		this->bTravelling = false;
		free(sTarget);
		if(!bThere)
		{
			continue;
		}
		Remember(bBack ? this->pForward : this->pBack, bBack ? &this->iForward : &this->iBack, sLeft);
		//Coming back out of a directory, that one is selected, as with Up.
		char sParent[MAX_PATH_SIZE];
		FilePaths::ParentOf(sLeft, sParent);
		if(strcmpi(sParent, this->sDirectory) == 0)
		{
			this->SelectName(FilePaths::NameOf(sLeft));
		}
		this->FocusItems();
		break;
	}
	this->UpdateButtons();
}

//The directories that are passed go to the other list, in the order that Back and Forward would have put them there. The
//	history stays as it is when the directory is not there any more.
void ExploreForm::TravelSteps(bool bBack, int iSteps)
{
	char **pFrom = bBack ? this->pBack : this->pForward;
	int *iFrom = bBack ? &this->iBack : &this->iForward;
	char **pTo = bBack ? this->pForward : this->pBack;
	int *iTo = bBack ? &this->iForward : &this->iBack;
	if(iSteps < 1 || iSteps > *iFrom)
	{
		return;
	}
	char sLeft[MAX_PATH_SIZE];
	strcpy(sLeft, this->sDirectory);
	this->bTravelling = true;
	const bool bThere = this->Navigate(pFrom[*iFrom - iSteps]);
	this->bTravelling = false;
	if(bThere)
	{
		Remember(pTo, iTo, sLeft);
		for(int i = 1; i < iSteps; i++)
		{
			char *sPassed = pFrom[--(*iFrom)];
			Remember(pTo, iTo, sPassed);
			free(sPassed);
		}
		free(pFrom[--(*iFrom)]);
		this->FocusItems();
	}
	this->UpdateButtons();
}

//With bQuiet, it does not say why it failed.
bool ExploreForm::Navigate(const char *sPath, bool bQuiet)
{
	char sNew[MAX_PATH_SIZE];
	Normalize(sPath, sNew);

	if(TrashBin::IsTrash(sNew))
	{
		(void)TrashBin::Prepare();	//Until something is deleted it is not there.
	}
	uint uPosition = 0;
	SYSFILEINFO Probe;
	if(FileSystem::ReadDirectory(sNew, &uPosition, &Probe, 1) == FILE_ERROR)
	{
		if(!bQuiet)
		{
			this->Fail("Could not open", sNew);
		}
		return false;
	}

	if(strcmpi(this->sDirectory, sNew) != 0)
	{
		if(!this->bTravelling && this->sDirectory[0])
		{
			Remember(this->pBack, &this->iBack, this->sDirectory);
			while(this->iForward)
			{
				free(this->pForward[--this->iForward]);
			}
		}
		this->ClearSearch();
	}
	strcpy(this->sDirectory, sNew);
	(void)Instance::SetKey(this->sDirectory);
	this->Address.SetPath(this->sDirectory);
	this->RememberDirectory();
	char sPlaceholder[FILE_MAX_NAME + 16];
	snprintf(sPlaceholder, sizeof(sPlaceholder), "Search %s", FilePaths::IsRoot(this->sDirectory) ? this->sDirectory : FilePaths::NameOf(this->sDirectory));
	this->Search.SetPlaceholder(sPlaceholder);
	this->LoadList();

	this->bSyncing = true;
	TreeNode *pNode = this->FindNode(this->sDirectory);
	if(pNode)
	{
		if(this->Tree.SelectedNode() != pNode) //Else a Ctrl+click in the tree would lose the others.
		{
			this->Tree.SetSelectedNode(pNode);
		}
		//It does not open here: closing a directory selects it, which comes here too, and a double click would close it again.
		this->UpdateDirectories(pNode); //For the "+", which it only has with directories in it.
		this->Tree.EnsureVisible(pNode);
	}
	else{
		this->Tree.SetSelectedNode(NULL);	//A hidden directory, or in the Trash Bin: the tree does not have it.
	}
	this->bSyncing = false;
	this->UpdateStatus();
	return true;
}

//What the list displays of the current directory, in its order. False if it could not be read. Free *pOut.
bool ExploreForm::ReadItems(SYSFILEINFO **pOut, int *iOut)
{
	SYSFILEINFO *pItems = NULL;
	int iItemCount = 0;
	int iSpace = 0;
	bool bResult = true;

	uint uSum = 0;
	SYSFILEINFO Batch[8];
	uint uPosition = 0;
	while(true)
	{
		const uint uCount = FileSystem::ReadDirectory(this->sDirectory, &uPosition, Batch, 8);
		if(uCount == 0 || uCount == FILE_ERROR)
		{
			bResult = (uCount == 0);
			break;
		}
		for(uint uItem = 0; uItem < uCount; uItem++)
		{
			if(!ViewSettings::IsDisplayed(&Batch[uItem]))
			{
				continue;
			}
			uSum += ItemNumber(&Batch[uItem]);
			if(!this->MatchesSearch(&Batch[uItem]))
			{
				continue;
			}
			if(iItemCount >= iSpace)
			{
				SYSFILEINFO *pNew = (SYSFILEINFO *)realloc(pItems, (iSpace + 64) * sizeof(SYSFILEINFO));
				if(!pNew)
				{
					break;
				}
				iSpace += 64;
				pItems = pNew;
			}
			pItems[iItemCount++] = Batch[uItem];
		}
	}
	if(!bResult)
	{
		free(pItems);
		pItems = NULL;
		iItemCount = 0;
	}
	else{
		this->uListedSum = uSum;
	}
	this->SortItems(pItems, iItemCount);
	*pOut = pItems;
	*iOut = iItemCount;
	return bResult;
}

//The name as the list displays it has what is in the search box, in upper or lower case.
bool ExploreForm::MatchesSearch(const SYSFILEINFO *pInfo)
{
	if(!this->sSearch[0])
	{
		return true;
	}
	char sName[FILE_MAX_NAME + 8];
	if(pInfo->uAttributes & FILEATTRIB_DIRECTORY)
	{
		strcpy(sName, pInfo->sName);
	}
	else{
		FilePaths::DisplayName(pInfo->sName, sName);
	}
	for(const char *sStart = sName; *sStart; sStart++)
	{
		int i = 0;
		while(this->sSearch[i] && ToUpper(sStart[i]) == ToUpper(this->sSearch[i]))
		{
			i++;
		}
		if(!this->sSearch[i])
		{
			return true;
		}
	}
	return false;
}

static int CompareTimes(const SYSFILETIME *pA, const SYSFILETIME *pB)
{
	const int iA[6] = { pA->uYear, pA->uMonth, pA->uDay, pA->uHour, pA->uMinute, pA->uSecond };
	const int iB[6] = { pB->uYear, pB->uMonth, pB->uDay, pB->uHour, pB->uMinute, pB->uSecond };
	int iPart = 0;
	while(iPart < 5 && iA[iPart] == iB[iPart])
	{
		iPart++;
	}
	return iA[iPart] - iB[iPart];
}

//Directories first, then by the column that the user chose, and items that are the same there by name.
bool ExploreForm::Before(const SYSFILEINFO *pA, const SYSFILEINFO *pB)
{
	const bool bDirectoryA = (pA->uAttributes & FILEATTRIB_DIRECTORY) != 0;
	const bool bDirectoryB = (pB->uAttributes & FILEATTRIB_DIRECTORY) != 0;
	if(bDirectoryA != bDirectoryB)
	{
		return bDirectoryA;
	}
	int iCompare = 0;
	const int iColumn = this->List.SortColumn();
	if(iColumn == COLUMN_SIZE)
	{
		iCompare = (pA->uSize < pB->uSize) ? -1 : (pA->uSize > pB->uSize) ? 1 : 0;
	}
	else if(iColumn == COLUMN_TYPE)
	{
		char sA[FILE_MAX_NAME + 8];
		char sB[FILE_MAX_NAME + 8];
		FilePaths::TypeText(pA, sA, sizeof(sA));
		FilePaths::TypeText(pB, sB, sizeof(sB));
		iCompare = strcmpi(sA, sB);
	}
	else if(iColumn == COLUMN_MODIFIED)
	{
		iCompare = CompareTimes(&pA->Modified, &pB->Modified);
	}
	if(iCompare == 0)
	{
		const int iNames = strcmpi(pA->sName, pB->sName);
		return (iColumn == COLUMN_NAME && this->List.SortDown()) ? iNames > 0 : iNames < 0;
	}
	return this->List.SortDown() ? iCompare > 0 : iCompare < 0;
}

//A merge sort: pieces of one, two, four and so on that are in order become one that is.
void ExploreForm::SortItems(SYSFILEINFO *pFiles, int iCount)
{
	SYSFILEINFO *pOther = (iCount > 1) ? (SYSFILEINFO *)malloc(iCount * sizeof(SYSFILEINFO)) : NULL;
	if(!pOther)
	{
		return;
	}
	for(int iPiece = 1; iPiece < iCount; iPiece *= 2)
	{
		for(int iStart = 0; iStart < iCount; iStart += 2 * iPiece)
		{
			const int iMiddle = (iStart + iPiece < iCount) ? iStart + iPiece : iCount;
			const int iEnd = (iStart + 2 * iPiece < iCount) ? iStart + 2 * iPiece : iCount;
			int iLeft = iStart;
			int iRight = iMiddle;
			for(int iTo = iStart; iTo < iEnd; iTo++)
			{
				const bool bRight = iLeft >= iMiddle || (iRight < iEnd && this->Before(&pFiles[iRight], &pFiles[iLeft]));
				pOther[iTo] = bRight ? pFiles[iRight++] : pFiles[iLeft++];
			}
		}
		memcpy(pFiles, pOther, iCount * sizeof(SYSFILEINFO));
	}
	free(pOther);
}

void ExploreForm::FillList(void)
{
	char sText[FILE_MAX_NAME + 8];
	this->List.SetRowCount(this->iItemCount);
	for(int iItem = 0; iItem < this->iItemCount; iItem++)
	{
		const SYSFILEINFO *pInfo = &this->pItems[iItem];
		const bool bDirectory = (pInfo->uAttributes & FILEATTRIB_DIRECTORY) != 0;
		char sPath[MAX_PATH_SIZE];
		FilePaths::Join(sPath, this->sDirectory, pInfo->sName);
		const bool bBin = bDirectory && TrashBin::IsTrash(sPath);
		this->List.SetRowDim(iItem, ViewSettings::IsHidden(pInfo));
		this->List.SetRowIcon(iItem, bBin ? ICON_TRASH : bDirectory ? ICON_DIRECTORY : FilePaths::IsApplication(pInfo->sName) ? ICON_APPLICATION : ICON_FILE);
		this->List.SetRowImage(iItem, bDirectory ? NULL : FileIcons::Get(sPath, ICON_SIZE));
		if(bDirectory)
		{
			strcpy(sText, pInfo->sName);
		}
		else{
			FilePaths::DisplayName(pInfo->sName, sText);
		}
		this->List.SetCell(iItem, COLUMN_NAME, sText);
		sText[0] = '\0';
		if(!bDirectory)
		{
			FileSizeText(sText, sizeof(sText), pInfo->uSize);
		}
		this->List.SetCell(iItem, COLUMN_SIZE, sText);
		FilePaths::TypeText(pInfo, sText, sizeof(sText));
		this->List.SetCell(iItem, COLUMN_TYPE, bBin ? "Trash Bin" : sText);
		Application::Prefs()->FormatFileTime(&pInfo->Modified, sText, sizeof(sText));
		this->List.SetCell(iItem, COLUMN_MODIFIED, sText);
	}
}

//The same files, in another order.
void ExploreForm::OnListSort(Component *pSender)
{
	(void)this->UpdateList();
	this->SaveView();
}

//The current directory is another one.
void ExploreForm::LoadList(void)
{
	free(this->pItems);
	this->pItems = NULL;
	this->iItemCount = 0;
	strcpy(this->sListed, this->sDirectory);
	this->ShowTrash(TrashBin::IsTrash(this->sDirectory));
	if(this->bTrash)
	{
		this->List.SetRowCount(0);
		(void)this->UpdateList();
		return;
	}
	(void)this->ReadItems(&this->pItems, &this->iItemCount);

	this->List.SetRowCount(0);
	this->FillList();
	if(this->iItemCount > 0)
	{
		this->List.SetSelectedRow(0);
	}
}

void ExploreForm::SelectName(const char *sName)
{
	for(int iItem = 0; iItem < this->iItemCount; iItem++)
	{
		if(strcmpi(this->pItems[iItem].sName, sName) == 0)
		{
			this->List.SetSelectedRow(iItem);
			return;
		}
	}
}

void ExploreForm::UpdateStatus(void)
{
	char sText[MAX_PATH_SIZE];
	this->ChooseMenu();
	if(this->bTrash)
	{
		const TRASHITEM *pItem = this->Trash.Item(this->Trash.SelectedRow());
		const int iSelected = this->Trash.SelectedCount();
		sText[0] = '\0';
		if(iSelected > 1)
		{
			snprintf(sText, sizeof(sText), "%d items selected", iSelected);
		}
		else if(iSelected == 1 && pItem && this->Trash.IsSelected(this->Trash.SelectedRow()))
		{
			char sParent[MAX_PATH_SIZE];
			FilePaths::ParentOf(pItem->sOriginal, sParent);
			snprintf(sText, sizeof(sText), "%s was in %s", FilePaths::NameOf(pItem->sOriginal), sParent);
		}
		this->Status.SetText(this->Trash.RowCount() ? sText : "The Trash Bin is empty.");
		this->UpdatePanels();
		this->UpdateButtons();
		return;
	}
	const int iCount = this->List.SelectedCount();
	const int iSelected = this->List.SelectedRow();
	if(iCount > 1)
	{
		snprintf(sText, sizeof(sText), "%d items selected", iCount);
		this->Status.SetText(sText);
	}
	else if(iCount == 1 && iSelected >= 0 && iSelected < this->iItemCount && this->List.IsSelected(iSelected))
	{
		const SYSFILEINFO *pInfo = &this->pItems[iSelected];
		if(pInfo->uAttributes & FILEATTRIB_DIRECTORY)
		{
			snprintf(sText, sizeof(sText), "%s, a directory", pInfo->sName);
		}
		else{
			char sSize[24];
			FileSizeText(sSize, sizeof(sSize), pInfo->uSize);
			snprintf(sText, sizeof(sText), "%s, %s", pInfo->sName, sSize);
		}
		this->Status.SetText(sText);
	}
	else{
		this->Status.SetText(this->iItemCount ? "" : this->sSearch[0] ? "No items match the search." : "This directory is empty.");
	}
	this->UpdatePanels();
	this->UpdateButtons();
}

//How many items there are, and the disk.
void ExploreForm::UpdatePanels(void)
{
	char sText[MAX_PATH_SIZE];
	const int iItems = this->bTrash ? this->Trash.RowCount() : this->iItemCount;
	snprintf(sText, sizeof(sText), (iItems == 1) ? "%d item" : "%d items", iItems);
	this->Status.SetPanelText(this->CountPanel, sText);

	const SYSDISKINFO *pDisk = this->DiskOf(this->sDirectory);
	if(!pDisk)
	{
		sText[0] = '\0';
	}
	else if(pDisk->bReadOnly)
	{
		snprintf(sText, sizeof(sText), "%c: %s, read-only", pDisk->cLetter,
			(pDisk->uType == DISKTYPE_CD) ? "CD" : (pDisk->uType == DISKTYPE_BOOT) ? "boot disk" : pDisk->sName);
	}
	else{
		char sFree[24];
		FileSizeText(sFree, sizeof(sFree), pDisk->uFree);
		snprintf(sText, sizeof(sText), "%c: %s free", pDisk->cLetter, sFree);
	}
	this->Status.SetPanelText(this->DiskPanel, sText);
}

void ExploreForm::OnListSelect(Component *pSender)
{
	this->UpdateStatus();
}

void ExploreForm::OnListActivate(Component *pSender)
{
	this->Open(this->List.SelectedRow());
}

//What is in the trash is not opened there: it can be restored first.
void ExploreForm::OnTrashActivate(Component *pSender)
{
	this->Files.Run(FILECOMMAND_PROPERTIES);
}

//What can not be done now is pale. Cut and Copy are for what is selected, in the tree when that has the focus.
void ExploreForm::UpdateButtons(void)
{
	const uint uUsable = this->sDirectory[0] && !this->IsSilent(this->sDirectory) ? this->Files.Usable() : 0;
	this->bPasteable = Clipboard::HasFiles();
	this->BackButton->SetEnabled(this->iBack > 0);
	this->ForwardButton->SetEnabled(this->iForward > 0);
	this->HistoryButton->SetEnabled(this->iBack > 0 || this->iForward > 0);
	this->UpButton->SetEnabled(strlen(this->sDirectory) > 3);
	this->NewDirectoryButton->SetEnabled((uUsable & FILECOMMAND_NEW_DIRECTORY) != 0);
	this->CutButton->SetEnabled((uUsable & FILECOMMAND_CUT) != 0);
	this->CopyButton->SetEnabled((uUsable & FILECOMMAND_COPY) != 0);
	this->PasteButton->SetEnabled((uUsable & FILECOMMAND_PASTE) != 0);
	this->RenameButton->SetEnabled((uUsable & FILECOMMAND_RENAME) != 0);
	this->DeleteButton->SetEnabled((uUsable & (this->bTrash ? FILECOMMAND_DELETE_FOREVER : FILECOMMAND_DELETE)) != 0);
	this->DeleteButton->SetHint(this->bTrash ? "Delete for good (Del)" : "Delete (Del)");
	this->PropertiesButton->SetEnabled((uUsable & FILECOMMAND_PROPERTIES) != 0);
	this->RestoreButton->SetEnabled((uUsable & FILECOMMAND_RESTORE) != 0);
	this->EmptyButton->SetEnabled((uUsable & FILECOMMAND_EMPTY_TRASH) != 0);
}

void ExploreForm::OnFocusMoved(Component *pSender)
{
	this->UpdateButtons();
}

void ExploreForm::RunCommand(uint uCommand)
{
	this->Files.Run(uCommand);
	this->UpdateButtons();
}

void ExploreForm::OnNewDirectory(Component *pSender)
{
	this->RunCommand(FILECOMMAND_NEW_DIRECTORY);
}

void ExploreForm::OnCut(Component *pSender)
{
	this->RunCommand(FILECOMMAND_CUT);
}

void ExploreForm::OnCopy(Component *pSender)
{
	this->RunCommand(FILECOMMAND_COPY);
}

void ExploreForm::OnPaste(Component *pSender)
{
	this->RunCommand(FILECOMMAND_PASTE);
}

void ExploreForm::OnRename(Component *pSender)
{
	this->RunCommand(FILECOMMAND_RENAME);
}

void ExploreForm::OnDelete(Component *pSender)
{
	this->RunCommand(this->bTrash ? FILECOMMAND_DELETE_FOREVER : FILECOMMAND_DELETE);
}

void ExploreForm::OnProperties(Component *pSender)
{
	this->RunCommand(FILECOMMAND_PROPERTIES);
}

void ExploreForm::OnRestore(Component *pSender)
{
	this->FocusItems();	//Else the tree can be what it works on.
	this->RunCommand(FILECOMMAND_RESTORE);
}

void ExploreForm::OnEmpty(Component *pSender)
{
	this->RunCommand(FILECOMMAND_EMPTY_TRASH);
}

bool ExploreForm::TreeIsSource(void)
{
	return this->Tree.Focused();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The commands:

void ExploreForm::OnViewOpening(Component *pSender)
{
	this->ExtensionsItem->SetChecked(ViewSettings::ShowExtensions());
	this->HiddenItem->SetChecked(ViewSettings::ShowHidden());
	this->DropExtensionsItem->SetChecked(ViewSettings::ShowExtensions());
	this->DropHiddenItem->SetChecked(ViewSettings::ShowHidden());
}

//Its menu drops down below the button. A second click closes it, as with the menu bar.
void ExploreForm::OnViewButton(Component *pSender)
{
	if(this->ViewDrop.WasJustClosed())
	{
		return;
	}
	const Rect rButton = this->ViewButton->Area();
	this->ViewDrop.Show(&this->CommandBar, rButton.iX, rButton.Bottom());
}

void ExploreForm::OnBack(Component *pSender)
{
	this->Travel(true);
}

void ExploreForm::OnForward(Component *pSender)
{
	this->Travel(false);
}

void ExploreForm::OnFind(Component *pSender)
{
	if(!this->bTrash)
	{
		this->Search.Focus();
		this->Search.SelectAll();
	}
}

//For another directory: it starts with all of its items.
void ExploreForm::ClearSearch(void)
{
	this->sSearch[0] = '\0';	//First: OnSearch() then has nothing to do.
	this->Search.SetText("");
}

void ExploreForm::OnSearch(Component *pSender)
{
	if(strcmp(this->sSearch, this->Search.Text()) == 0)
	{
		return;
	}
	strncpy(this->sSearch, this->Search.Text(), sizeof(this->sSearch) - 1);
	this->sSearch[sizeof(this->sSearch) - 1] = '\0';
	(void)this->UpdateList();
	this->UpdateStatus();
}

//These two are for Desktop too: the settings are its own.
void ExploreForm::OnShowExtensions(Component *pSender)
{
	if(!ViewSettings::SetShowExtensions(!ViewSettings::ShowExtensions()))
	{
		this->Fail("Could not write", "the settings of Desktop");
		return;
	}
	this->FillList();
}

void ExploreForm::OnShowHidden(Component *pSender)
{
	if(!ViewSettings::SetShowHidden(!ViewSettings::ShowHidden()))
	{
		this->Fail("Could not write", "the settings of Desktop");
		return;
	}
	this->Refresh();
}

void ExploreForm::OnAddress(Component *pSender)
{
	this->Address.SetShowHidden(ViewSettings::ShowHidden());
	this->Address.Edit();
}

void ExploreForm::OnAddressChosen(Component *pSender)
{
	this->OpenAddress();
}

void ExploreForm::OnAddressCancelled(Component *pSender)
{
	this->FocusItems();
}

//The oldest first.
void ExploreForm::LoadTypedPaths(void)
{
	if(!ViewSettings::Get(VIEW_REMEMBER_PATHS))
	{
		return;
	}
	char sFile[APPLICATION_MAX_PATH];
	AppSettings::GetPath("Explore", TYPED_PATHS_FILE, sFile);
	char *sText = SettingsFile::Read(sFile);
	if(!sText)
	{
		return;
	}
	char *pValues[PATHBAR_RECENT];
	int iCount = 0;
	char *pNext = sText;
	char *sName;
	char *sValue;
	while(iCount < PATHBAR_RECENT && SettingsFile::Next(&pNext, &sName, &sValue))
	{
		pValues[iCount++] = sValue;
	}
	while(iCount)
	{
		this->Address.AddRecent(pValues[--iCount]);
	}
	delete [] sText;
	this->bPathsSaved = true;
}

void ExploreForm::SaveTypedPaths(void)
{
	char sFile[APPLICATION_MAX_PATH];
	AppSettings::GetPath("Explore", TYPED_PATHS_FILE, sFile);
	char sNames[PATHBAR_RECENT][12];
	SETTING Settings[PATHBAR_RECENT];
	for(int i = 0; i < this->Address.RecentCount(); i++)
	{
		snprintf(sNames[i], sizeof(sNames[i]), "path%d", i);
		Settings[i].sName = sNames[i];
		Settings[i].sValue = this->Address.Recent(i);
	}
	this->bPathsSaved = SettingsFile::Write(sFile, Settings, this->Address.RecentCount());	//On a CD it can not be kept.
}

void ExploreForm::CheckTypedPaths(void)
{
	char sFile[APPLICATION_MAX_PATH];
	SYSFILEINFO Info;
	AppSettings::GetPath("Explore", TYPED_PATHS_FILE, sFile);
	if(this->bPathsSaved && !FileSystem::GetFileInfo(sFile, &Info))
	{
		this->Address.ClearRecent();
		this->bPathsSaved = false;
	}
}

void ExploreForm::OnPreferences(Component *pSender)
{
	uint uId;
	if(DesktopSettings::OpenPreferences(PREFERENCES_PAGE_FILES, &uId) != PROCESS_EXITED)
	{
		MessageBox::Show(this, "Preferences could not be started.", "Explore", MB_OK, ICON_ERROR);
	}
}

//Forward at the top, the current directory with a check mark, Back below it, the nearest ones next to it.
void ExploreForm::OnHistory(Component *pSender)
{
	if(this->HistoryMenu.WasJustClosed())
	{
		return;
	}
	this->HistoryMenu.Clear();
	const int iFirst = (this->iForward > HISTORY_ROWS) ? this->iForward - HISTORY_ROWS : 0;
	const int iAll = (this->iForward - iFirst) + 1 + ((this->iBack > HISTORY_ROWS) ? HISTORY_ROWS : this->iBack);
	for(int iRow = 0; iRow < iAll; iRow++)
	{
		//Below zero: so far Forward. Above zero: so far Back.
		const int iSteps = iRow - (this->iForward - iFirst);
		const char *sPath = (iSteps < 0) ? this->pForward[this->iForward + iSteps] : (iSteps > 0) ? this->pBack[this->iBack - iSteps] : this->sDirectory;
		char sItem[2 * MAX_PATH_SIZE];
		int iTo = 0;
		for(int iFrom = 0; sPath[iFrom]; iFrom++)
		{
			sItem[iTo++] = sPath[iFrom];
			if(sPath[iFrom] == '&')
			{
				sItem[iTo++] = '&';	//Not the letter of the item.
			}
		}
		sItem[iTo] = '\0';
		MenuItem *pItem = this->HistoryMenu.Add(sItem, this, &ExploreForm::OnHistoryItem);
		pItem->SetTag((void *)(size_t)(iSteps + HISTORY_SIZE));
		pItem->SetChecked(iSteps == 0);
	}
	const Rect rButton = this->HistoryButton->Area();
	this->HistoryMenu.Show(&this->NavBar, rButton.iX, rButton.Bottom());
}

void ExploreForm::OnHistoryItem(Component *pSender)
{
	const int iSteps = (int)(size_t)((MenuItem *)pSender)->Tag() - HISTORY_SIZE;
	if(iSteps)
	{
		this->TravelSteps(iSteps > 0, (iSteps > 0) ? iSteps : -iSteps);
	}
}

void ExploreForm::OnExit(Component *pSender)
{
	this->Close();
}

void ExploreForm::OnUp(Component *pSender)
{
	this->GoUp();
}

void ExploreForm::OnRefresh(Component *pSender)
{
	(void)ViewSettings::Check();
	this->Refresh();
}

void ExploreForm::OnKeys(Component *pSender)
{
	MessageBox::Show(this, "Enter opens, Backspace goes up, Alt+Left goes back and Alt+Right forward, Ctrl+F searches the directory, F2 renames, Del moves to the Trash Bin, Shift+Del deletes for good, F5 refreshes. Alt+Enter displays the properties, Ctrl+Shift+N makes a directory. Ctrl+X, Ctrl+C and "
		"Ctrl+V cut, copy and paste files, Ctrl+Shift+C copies their paths. Ctrl+L goes to the path at the top, where you can type another one, with Tab to complete it. Click a directory in the path to go there.", "Keys", MB_OK, ICON_INFORMATION);
}

void ExploreForm::OnAbout(Component *pSender)
{
	char sVerBlurb[255];
	char sVerTitle[255];

	snprintf(sVerBlurb, sizeof(sVerBlurb), "%s v%s by %s\n\n%s", TOS_APP_NAME, TOS_APP_VERSION, TOS_APP_COMPANY, TOS_APP_DESCRIPTION);
	snprintf(sVerTitle, sizeof(sVerTitle), "About %s", TOS_APP_NAME);

	MessageBox::Show(this, sVerBlurb, sVerTitle, MB_OK, ICON_INFORMATION);
}

bool ExploreForm::OnKeyDown(const KEYPRESS *pKey)
{
	if(this->Search.Focused() && pKey->uKey == KEY_ESCAPE)
	{
		this->ClearSearch();
		(void)this->UpdateList();
		this->UpdateStatus();
		this->FocusItems();
		return true;
	}
	if(this->Search.Focused() && (pKey->uKey == KEY_RETURN || pKey->uKey == KEY_ARROWDOWN))
	{
		if(this->iItemCount && !this->List.SelectedCount())
		{
			this->List.SetSelectedRow(0);
		}
		this->FocusItems();
		return true;
	}
	if(pKey->uKey == KEY_BACKSPACE && !this->Address.Editing() && !this->Search.Focused() && !(pKey->uModifiers & (KEYMOD_CTRL | KEYMOD_ALT)))
	{
		this->GoUp();
		return true;
	}
	return Form::OnKeyDown(pKey);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
