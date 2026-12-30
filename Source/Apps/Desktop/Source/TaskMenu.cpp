////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DESKTOP_TASKMENU_CPP_
#define _DESKTOP_TASKMENU_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The menu of the Task button, see TaskMenu.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"
#include "Desktop.h"
#include "Common/FileTools/FilePaths.h"
#include "Common/Text/Text.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define LEFT_WIDTH		260
#define RIGHT_WIDTH		170
#define MENU_HEIGHT		446		//Less when the screen is not that high.
#define RIGHT_HEIGHT	30
#define RIGHT_GAP		9		//The line under the places.
#define LIST_TOP		6
#define BOTTOM_HEIGHT	74		//"All applications" and the search box, below the list.
#define BOX_HEIGHT		26
#define MARGIN			8
#define INDENT			18
#define ARROW_WIDTH		32		//Beside Shutdown.
#define REOPEN_TIME		250		//Milliseconds: the press that closed it does not open it again.
#define MAX_FOUND		16		//Of what the search finds besides the menu.
#define MAX_APPS_FOUND	3
#define MAX_PAGES_FOUND	3
#define MAX_FILES_FOUND	4
#define DRAG_DISTANCE	5		//Pixels before a press becomes a drag.
#define WATCH_TIME		100
#define ENTRY_GONE		0xFF	//A pinned file that is not there.
#define ARROW_AREA		28		//At the right of a row, for the recent files.
#define SEEN_FILE		"Seen.yaml"	//What of Menu is not new.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//What a thing is counted by: the application that it starts, else its path.
static const char *HabitKey(const DesktopEntry *pEntry)
{
	return pEntry->sProgram[0] ? pEntry->sProgram : pEntry->sPath;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

TaskMenuForm::TaskMenuForm(void)
{
	this->iNodes = 0;
	this->iBlocks = 0;
	this->uSignature = 0;
	this->eView = VIEW_HOME;
	this->iRows = 0;
	this->iScroll = 0;
	this->iRight = 0;
	this->bPower = false;
	this->iHotColumn = 0;
	this->iHot = -1;
	this->uCommand = TASKMENU_NONE;
	this->pEntry = NULL;
	this->uClosedAt = 0;
	this->pPins = new TaskPins;
	this->pPinEntries = new DesktopEntry[TASKPINS_MAX];
	this->uPinSignature = 0;
	this->iMenuRow = -1;
	this->iDragRow = -1;
	this->iDragFrom = 0;
	this->iDropRow = -1;
	this->iRowHeight = 32;
	this->iIcon = ICONS_LARGE;
	this->pRecent = new DesktopEntry[RECENT_MAX_APPLICATIONS];
	this->iRecent = 0;
	this->uRecentSignature = 0;
	this->uWithFiles = 0;
	this->sFile[0] = '\0';
	this->pFound = new DesktopEntry[MAX_FOUND];
	this->iFound = 0;
	this->bIndexed = false;
	this->iPage = -1;
	this->sRunText[0] = '\0';

	this->Watch.SetInterval(WATCH_TIME);
	this->Watch.Tick.Add(this, &TaskMenuForm::OnWatch);

	this->SetBorderStyle(FORMBORDER_NONE);
	this->SetLayer(FORM_TOPMOST);
	this->SetShowInTaskbar(false);
	this->SetMinimumSize(1, 1);
	this->SetText("Task Menu");
	this->Deactivated.Add(this, &TaskMenuForm::OnDeactivated);

	this->Box.SetPlaceholder("Search...");
	this->Box.SetMaxLength(63);
	this->Box.TextChanged.Add(this, &TaskMenuForm::OnSearchChanged);
	this->Add(&this->Box);
}

TaskMenuForm::~TaskMenuForm(void)
{
	this->Free();
	delete this->pPins;
	delete[] this->pPinEntries;
	delete[] this->pRecent;
	delete[] this->pFound;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The files of Menu:

void TaskMenuForm::Free(void)
{
	while(this->iBlocks > 0)
	{
		DesktopFiles::FreeEntries(this->pBlocks[--this->iBlocks]);
	}
	this->iNodes = 0;
	this->iRows = 0;
}

void TaskMenuForm::ReadDirectory(const char *sDirectory, int iParent, int iDepth)
{
	uint uCount = 0;
	DesktopEntry *pEntries = DesktopFiles::ReadEntries(sDirectory, this->iIcon, &uCount);
	if(!pEntries || this->iBlocks >= TASKMENU_MAX_NODES)
	{
		DesktopFiles::FreeEntries(pEntries);
		return;
	}
	this->pBlocks[this->iBlocks++] = pEntries;
	for(uint uEntry = 0; uEntry < uCount && this->iNodes < TASKMENU_MAX_NODES; uEntry++)
	{
		const int iNode = this->iNodes++;
		TaskNode *pNode = &this->Nodes[iNode];
		pNode->pEntry = &pEntries[uEntry];
		pNode->iParent = iParent;
		pNode->iDepth = iDepth;
		pNode->bFolder = pEntries[uEntry].uKind == ENTRY_DIRECTORY && iDepth + 1 < MAX_MENU_DEPTH;
		pNode->bExpanded = false;
		pNode->bNew = false;
		if(pNode->bFolder)
		{
			this->ReadDirectory(pEntries[uEntry].sPath, iNode, iDepth + 1);
		}
	}
}

void TaskMenuForm::ReadPins(void)
{
	this->pPins->Load();
	this->uPinSignature = this->pPins->Signature();
	for(uint uPin = 0; uPin < this->pPins->Count(); uPin++)
	{
		const TaskPin *pPin = this->pPins->Get(uPin);
		DesktopEntry *pEntry = &this->pPinEntries[uPin];
		if(!DesktopFiles::ReadEntry(pPin->sPath, this->iIcon, pEntry))
		{
			pEntry->uKind = ENTRY_GONE;
		}
		else if(pPin->sName[0])
		{
			snprintf(pEntry->sLabel, sizeof(pEntry->sLabel), "%s", pPin->sName);
		}
	}
}

void TaskMenuForm::Check(void)
{
	if(this->IsOpen())
	{
		return;
	}
	TaskMenuSettings Now;
	Now.Load();
	const bool bResized = Now.bSmallIcons != (this->iIcon == ICONS_SMALL);
	this->Settings = Now;
	this->iIcon = Now.bSmallIcons ? ICONS_SMALL : ICONS_LARGE;
	this->iRowHeight = Now.bSmallIcons ? 24 : 32;

	TaskPins *pNow = new TaskPins;
	pNow->Load();
	const bool bSamePins = pNow->Signature() == this->uPinSignature;
	delete pNow;
	const bool bSameMenu = !bResized && this->uSignature && DesktopFiles::Signature(DESKTOP_MENU, true) == this->uSignature;
	if(!bSameMenu)
	{
		this->Free();
		this->uSignature = DesktopFiles::Signature(DESKTOP_MENU, true);
		char sDirectory[APPLICATION_MAX_PATH];
		DesktopFiles::Directory(DESKTOP_MENU, sDirectory);
		this->ReadDirectory(sDirectory, -1, 0);
		this->ReadSeen();
	}
	if(!bSamePins || !bSameMenu) //A pinned shortcut of Menu may have changed with it.
	{
		this->ReadPins();
	}
	this->ReadRecent(); //Small, and it changes with every application that starts.
}

//Those that are not pinned, as many as are asked for. With the name and the icon that Menu has for it.
void TaskMenuForm::ReadRecent(void)
{
	this->uWithFiles = 0;
	this->iRecent = 0;
	if(!this->Settings.uRecent)
	{
		return;
	}
	//Only the applications with a file that is still there get the arrow.
	const uint uNames = RecentItems::WithFiles(this->WithFiles, sizeof(this->WithFiles) / sizeof(this->WithFiles[0]));
	for(uint uName = 0; uName < uNames; uName++)
	{
		const uint uFiles = RecentItems::Files(this->WithFiles[uName].sPath, this->Files, RECENT_MAX_FILES);
		for(uint uFile = 0; uFile < uFiles; uFile++)
		{
			if(FilePaths::Exists(this->Files[uFile].sPath))
			{
				this->WithFiles[this->uWithFiles++] = this->WithFiles[uName];
				break;
			}
		}
	}
	RecentPath *pPaths = new RecentPath[RECENT_MAX_APPLICATIONS];
	const uint uPaths = RecentItems::Applications(pPaths, RECENT_MAX_APPLICATIONS);
	for(uint uPath = 0; uPath < uPaths && this->iRecent < (int)this->Settings.uRecent; uPath++)
	{
		char sProgram[FILE_MAX_NAME];
		RecentItems::NameOf(pPaths[uPath].sPath, sProgram);
		bool bPinned = strcmpi(sProgram, "desktop") == 0;
		for(uint uPin = 0; uPin < this->pPins->Count() && !bPinned; uPin++)
		{
			bPinned = strcmpi(this->pPinEntries[uPin].sProgram, sProgram) == 0;
		}
		if(bPinned)
		{
			continue;
		}
		DesktopEntry *pEntry = &this->pRecent[this->iRecent];
		if(!DesktopFiles::ReadEntry(pPaths[uPath].sPath, this->iIcon, pEntry))
		{
			continue;
		}
		const int iLength = (int)strlen(pEntry->sLabel);
		if(iLength > 4 && strcmpi(pEntry->sLabel + iLength - 4, ".bxe") == 0)
		{
			pEntry->sLabel[iLength - 4] = '\0';
		}
		for(int iNode = 0; iNode < this->iNodes; iNode++)
		{
			if(!this->Nodes[iNode].bFolder && strcmpi(this->Nodes[iNode].pEntry->sProgram, sProgram) == 0)
			{
				*pEntry = *this->Nodes[iNode].pEntry;
				break;
			}
		}
		this->iRecent++;
	}
	delete[] pPaths;
}

bool TaskMenuForm::HasFiles(const TaskRow *pRow)
{
	const DesktopEntry *pFile = (pRow->uCommand == TASKMENU_ENTRY) ? this->EntryOf(pRow) : NULL;
	for(uint uName = 0; pFile && uName < this->uWithFiles; uName++)
	{
		if(strcmpi(this->WithFiles[uName].sPath, pFile->sProgram) == 0)
		{
			return true;
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//What is new: the files of Menu that are not in Seen.yaml, which has their paths without the directory Menu.

void TaskMenuForm::ReadSeen(void)
{
	char sFile[APPLICATION_MAX_PATH];
	char sMenu[APPLICATION_MAX_PATH];
	AppSettings::GetPath("Desktop", SEEN_FILE, sFile);
	DesktopFiles::Directory(DESKTOP_MENU, sMenu);
	const uint uMenu = strlen(sMenu) + 1;
	DataDocument Document;
	if(!Document.Load(sFile))
	{
		this->SaveSeen(); //The first time: nothing is new.
		return;
	}
	const DataNode *pSeen = Document.Find("seen");
	for(int iNode = 0; iNode < this->iNodes; iNode++)
	{
		TaskNode *pNode = &this->Nodes[iNode];
		if(pNode->bFolder || strlen(pNode->pEntry->sPath) <= uMenu)
		{
			continue;
		}
		const DataNode *pItem = pSeen ? pSeen->First() : NULL;
		while(pItem && (!pItem->Text() || strcmpi(pItem->Text(), pNode->pEntry->sPath + uMenu) != 0))
		{
			pItem = pItem->Next();
		}
		pNode->bNew = !pItem;
	}
	this->MarkFolders();
}

void TaskMenuForm::SaveSeen(void)
{
	char sFile[APPLICATION_MAX_PATH];
	char sMenu[APPLICATION_MAX_PATH];
	char sLine[2 * APPLICATION_MAX_PATH + 16];
	AppSettings::GetPath("Desktop", SEEN_FILE, sFile);
	DesktopFiles::Directory(DESKTOP_MENU, sMenu);
	const uint uMenu = strlen(sMenu) + 1;
	File Output;
	if(!Output.Open(sFile, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE))
	{
		return; //Like on a CD: then nothing stays marked, which is no harm.
	}
	strcpy(sLine, "#The items of the Task menu that are not new.\r\nseen:\r\n");
	Output.Write(sLine, strlen(sLine));
	for(int iNode = 0; iNode < this->iNodes; iNode++)
	{
		const TaskNode *pNode = &this->Nodes[iNode];
		if(pNode->bFolder || pNode->bNew || strlen(pNode->pEntry->sPath) <= uMenu)
		{
			continue;
		}
		uint uAt = 0;
		strcpy(sLine, "  - '");
		uAt = strlen(sLine);
		for(const char *pChar = pNode->pEntry->sPath + uMenu; *pChar; pChar++)
		{
			if(*pChar == '\'')
			{
				sLine[uAt++] = '\'';
			}
			sLine[uAt++] = *pChar;
		}
		strcpy(sLine + uAt, "'\r\n");
		Output.Write(sLine, strlen(sLine));
	}
}

//A directory follows the files before it, so from the end each one is complete when its own directory gets it.
void TaskMenuForm::MarkFolders(void)
{
	for(int iNode = 0; iNode < this->iNodes; iNode++)
	{
		this->Nodes[iNode].bNew = this->Nodes[iNode].bNew && !this->Nodes[iNode].bFolder;
	}
	for(int iNode = this->iNodes - 1; iNode >= 0; iNode--)
	{
		if(this->Nodes[iNode].bNew && this->Nodes[iNode].iParent >= 0)
		{
			this->Nodes[this->Nodes[iNode].iParent].bNew = true;
		}
	}
}

void TaskMenuForm::Dismiss(int iNode)
{
	for(int iOther = 0; iOther < this->iNodes; iOther++)
	{
		int iUp = iOther;
		while(iUp >= 0 && iUp != iNode)
		{
			iUp = this->Nodes[iUp].iParent;
		}
		if(iUp == iNode && !this->Nodes[iOther].bFolder)
		{
			this->Nodes[iOther].bNew = false;
		}
	}
	this->MarkFolders();
	this->SaveSeen();
	this->Invalidate();
}

void TaskMenuForm::Opened(const char *sApplication)
{
	char sProgram[FILE_MAX_NAME];
	RecentItems::NameOf(sApplication, sProgram);
	bool bChanged = false;
	for(int iNode = 0; iNode < this->iNodes; iNode++)
	{
		if(this->Nodes[iNode].bNew && !this->Nodes[iNode].bFolder && strcmpi(this->Nodes[iNode].pEntry->sProgram, sProgram) == 0)
		{
			this->Nodes[iNode].bNew = false;
			bChanged = true;
		}
	}
	if(bChanged)
	{
		this->MarkFolders();
		this->SaveSeen();
		this->Invalidate();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
//The rows:

bool TaskMenuForm::IsVisible(int iNode)
{
	for(int iParent = this->Nodes[iNode].iParent; iParent >= 0; iParent = this->Nodes[iParent].iParent)
	{
		if(!this->Nodes[iParent].bExpanded)
		{
			return false;
		}
	}
	return true;
}

//In order of how well they fit, the shorter name first. Two with the same name are one.
void TaskMenuForm::AddHit(const char *sText, uint uCommand, int iNode, int iPin, int *piScores)
{
	const int iFits = TaskScore(sText, this->Box.Text());
	if(iFits == TASKSEARCH_NO_MATCH)
	{
		return;
	}
	for(int iHit = 0; iHit < this->iRows; iHit++)
	{
		if(strcmpi(this->Rows[iHit].sText, sText) == 0)
		{
			return;
		}
	}
	//Among those that fit as well, what is chosen more is first.
	const DesktopEntry *pEntry = NULL;
	if(uCommand == TASKMENU_ENTRY)
	{
		pEntry = (iPin >= 0) ? &this->pPinEntries[iPin] : (iNode >= 0) ? this->Nodes[iNode].pEntry : NULL;
		for(int iRecentOne = 0; !pEntry && iRecentOne < this->iRecent; iRecentOne++)
		{
			pEntry = (this->pRecent[iRecentOne].sLabel == sText) ? &this->pRecent[iRecentOne] : NULL;
		}
	}
	const int iUses = (int)this->Habits.Uses(pEntry ? HabitKey(pEntry) : sText);
	const int iScore = iFits * 1000000 - ((iUses > 999) ? 999 : iUses) * 1000 + (int)strlen(sText);
	int iAt = this->iRows;
	while(iAt > 0 && piScores[iAt - 1] > iScore)
	{
		iAt--;
	}
	if(iAt >= TASKMENU_MAX_HITS)
	{
		return;
	}
	this->iRows += (this->iRows < TASKMENU_MAX_HITS) ? 1 : 0;
	for(int iMove = this->iRows - 1; iMove > iAt; iMove--)
	{
		this->Rows[iMove] = this->Rows[iMove - 1];
		piScores[iMove] = piScores[iMove - 1];
	}
	this->Rows[iAt].sText = sText;
	this->Rows[iAt].uCommand = uCommand;
	this->Rows[iAt].iNode = iNode;
	this->Rows[iAt].iPin = iPin;
	this->Rows[iAt].iRecent = -1;
	this->Rows[iAt].iFound = -1;
	piScores[iAt] = iScore;
}

const DesktopEntry *TaskMenuForm::EntryOf(const TaskRow *pRow)
{
	if(pRow->iFound >= 0 && pRow->uCommand != TASKMENU_PAGE)
	{
		return &this->pFound[pRow->iFound];
	}
	if(pRow->iPin >= 0)
	{
		return &this->pPinEntries[pRow->iPin];
	}
	if(pRow->iRecent >= 0)
	{
		return &this->pRecent[pRow->iRecent];
	}
	return (pRow->iNode >= 0) ? this->Nodes[pRow->iNode].pEntry : NULL;
}

//What is pinned, the recent applications and the files of Menu, then the places and commands, as far as they are searched.
void TaskMenuForm::Search(const char *sWords)
{
	int iScores[TASKMENU_MAX_HITS];
	for(uint uPin = 0; uPin < this->pPins->Count(); uPin++)
	{
		if(this->pPinEntries[uPin].uKind != ENTRY_GONE)
		{
			this->AddHit(this->pPinEntries[uPin].sLabel, TASKMENU_ENTRY, -1, (int)uPin, iScores);
		}
	}
	for(int iEntry = 0; iEntry < this->iRecent && this->Settings.bSearchRecent; iEntry++)
	{
		this->AddHit(this->pRecent[iEntry].sLabel, TASKMENU_ENTRY, -1, -1, iScores);
		for(int iHit = 0; iHit < this->iRows; iHit++)
		{
			if(this->Rows[iHit].sText == this->pRecent[iEntry].sLabel)
			{
				this->Rows[iHit].iRecent = iEntry;
			}
		}
	}
	for(int iNode = 0; iNode < this->iNodes && this->Settings.bSearchAll; iNode++)
	{
		if(!this->Nodes[iNode].bFolder && this->Nodes[iNode].pEntry->uKind != ENTRY_DIRECTORY)
		{
			this->AddHit(this->Nodes[iNode].pEntry->sLabel, TASKMENU_ENTRY, iNode, -1, iScores);
		}
	}
	for(uint uCommand = TASKMENU_COMPUTER; uCommand <= TASKMENU_EXIT && this->Settings.bSearchPlaces; uCommand++)
	{
		this->AddHit(TaskMenuSettings::Text(uCommand), uCommand, -1, -1, iScores);
	}
	this->iFound = 0;
	if(this->Settings.bSearchMore)
	{
		this->SearchMore(sWords);
	}
	this->SearchTyped(sWords);
}

int TaskMenuForm::AddFound(const char *sPath)
{
	if(this->iFound >= MAX_FOUND || !DesktopFiles::ReadEntry(sPath, this->iIcon, &this->pFound[this->iFound]))
	{
		return -1;
	}
	return this->iFound++;
}

TaskRow *TaskMenuForm::InsertRow(int iAt, const char *sText, uint uCommand)
{
	for(int iMove = this->iRows++; iMove > iAt; iMove--)
	{
		this->Rows[iMove] = this->Rows[iMove - 1];
	}
	TaskRow Row = { sText, uCommand, -1, -1, -1, -1 };
	this->Rows[iAt] = Row;
	return &this->Rows[iAt];
}

//The best ones of an index, under a heading: what fits best, then what is chosen most, then the shorter name.
void TaskMenuForm::AddGroup(const char *sHeading, TaskIndex *pIndex, int iMost, const char *sWords)
{
	int iBest[MAX_FILES_FOUND + MAX_APPS_FOUND];
	int iScores[MAX_FILES_FOUND + MAX_APPS_FOUND];
	int iCount = 0;
	const bool bApplications = pIndex == &this->Applications;
	for(int iItem = 0; iItem < pIndex->Count(); iItem++)
	{
		char sName[FILE_MAX_NAME];
		snprintf(sName, sizeof(sName), "%s", pIndex->Name(iItem));
		if(bApplications)
		{
			char sProgram[FILE_MAX_NAME];
			RecentItems::NameOf(sName, sProgram);
			bool bThere = strcmpi(sProgram, "desktop") == 0;
			for(int iRow = 0; iRow < this->iRows && !bThere; iRow++)
			{
				const DesktopEntry *pShown = (this->Rows[iRow].uCommand == TASKMENU_ENTRY) ? this->EntryOf(&this->Rows[iRow]) : NULL;
				bThere = pShown && strcmpi(pShown->sProgram, sProgram) == 0;
			}
			if(bThere)
			{
				continue;
			}
			sName[strlen(sName) - (sizeof(APPLICATION_EXTENSION) - 1)] = '\0';
		}
		const int iFits = TaskScore(sName, sWords);
		if(iFits == TASKSEARCH_NO_MATCH)
		{
			continue;
		}
		char sProgram[FILE_MAX_NAME];
		RecentItems::NameOf(pIndex->Path(iItem), sProgram);
		const int iUses = (int)this->Habits.Uses(bApplications ? sProgram : pIndex->Path(iItem));
		const int iScore = iFits * 1000000 - ((iUses > 999) ? 999 : iUses) * 1000 + (int)strlen(sName);
		int iAt = iCount;
		while(iAt > 0 && iScores[iAt - 1] > iScore)
		{
			iAt--;
		}
		if(iAt >= iMost)
		{
			continue;
		}
		iCount += (iCount < iMost) ? 1 : 0;
		for(int iMove = iCount - 1; iMove > iAt; iMove--)
		{
			iBest[iMove] = iBest[iMove - 1];
			iScores[iMove] = iScores[iMove - 1];
		}
		iBest[iAt] = iItem;
		iScores[iAt] = iScore;
	}
	for(int iHit = 0; iHit < iCount; iHit++)
	{
		const int iSlot = this->AddFound(pIndex->Path(iBest[iHit]));
		if(iSlot < 0)
		{
			continue;
		}
		DesktopEntry *pEntry = &this->pFound[iSlot];
		//A shortcut with the name of what is there already, like "Computer" on the desktop, would be it a second time.
		bool bTwice = false;
		for(int iRow = 0; iRow < this->iRows && !bTwice && FilePaths::HasExtension(pEntry->sPath, ".lnk"); iRow++)
		{
			bTwice = strcmpi(this->Rows[iRow].sText, pEntry->sLabel) == 0;
		}
		if(bTwice)
		{
			continue;
		}
		const int iLength = (int)strlen(pEntry->sLabel);
		if(bApplications && iLength > 4 && strcmpi(pEntry->sLabel + iLength - 4, APPLICATION_EXTENSION) == 0)
		{
			pEntry->sLabel[iLength - 4] = '\0';
		}
		if(sHeading)
		{
			this->InsertRow(this->iRows, sHeading, TASKMENU_HEADING);
			sHeading = NULL;
		}
		this->InsertRow(this->iRows, pEntry->sLabel, TASKMENU_ENTRY)->iFound = iSlot;
	}
}

//The tabs of the preferences, by their name or by what is on them. iFound has the number of the tab.
void TaskMenuForm::AddPages(const char *sWords)
{
	static const char *const sPages[][2] = {
		{ "Appearance", "Theme Color Font Dark mode" },
		{ "Display", "Resolution Screen size" },
		{ "Mouse", "Double click Wheel" },
		{ "Clock", "Time Date Time zone" },
		{ "Task menu", "Pinned Recent Search options" },
		{ "Files", "Hidden files Extensions Single click Trash Bin Explore Status bar Directory tree Typed paths" }
	};
	const char *sHeading = "Preferences";
	int iAdded = 0;
	for(int iTab = 0; iTab < (int)(sizeof(sPages) / sizeof(sPages[0])) && iAdded < MAX_PAGES_FOUND; iTab++)
	{
		//In the other words only what a word starts with: single letters are everywhere.
		if(TaskScore(sPages[iTab][0], sWords) == TASKSEARCH_NO_MATCH && TaskScore(sPages[iTab][1], sWords) > 1)
		{
			continue;
		}
		if(sHeading)
		{
			this->InsertRow(this->iRows, sHeading, TASKMENU_HEADING);
			sHeading = NULL;
		}
		this->InsertRow(this->iRows, sPages[iTab][0], TASKMENU_PAGE)->iFound = iTab;
		iAdded++;
	}
}

//The lists are read when they are needed first, so that neither starting nor opening the menu waits for them.
void TaskMenuForm::SearchMore(const char *sWords)
{
	if(!this->bIndexed)
	{
		this->bIndexed = true;
		this->Applications.Free();
		this->FilesFound.Free();
		this->Applications.ReadApplications();
		this->FilesFound.ReadFolders(this->Settings.sFolders);
	}
	this->AddGroup("Applications", &this->Applications, MAX_APPS_FOUND, sWords);
	this->AddPages(sWords);
	this->AddGroup("Files", &this->FilesFound, MAX_FILES_FOUND, sWords);
}

//A path that is there is first. A command line is first when it has arguments, else it is after what was found: "ping" is the application.
void TaskMenuForm::SearchTyped(const char *sWords)
{
	char sPath[APPLICATION_MAX_PATH];
	if(IsTypedPath(sWords, sPath))
	{
		int iSlot = this->AddFound(sPath);
		if(iSlot < 0 && this->iFound < MAX_FOUND)
		{
			//The root of a disk.
			iSlot = this->iFound++;
			memset(&this->pFound[iSlot], 0, sizeof(DesktopEntry));
			snprintf(this->pFound[iSlot].sPath, sizeof(this->pFound[iSlot].sPath), "%s", sPath);
		}
		if(iSlot >= 0)
		{
			snprintf(this->sRunText, sizeof(this->sRunText), "Open %s", sPath);
			this->InsertRow(0, this->sRunText, TASKMENU_ENTRY)->iFound = iSlot;
		}
		return;
	}
	if(!IsCommandLine(sWords))
	{
		return;
	}
	snprintf(this->sRunText, sizeof(this->sRunText), "Run %s", sWords);
	char sWord[APPLICATION_MAX_PATH] = "";
	const char *sRest = sWords;
	(void)NextArgument(&sRest, sWord, sizeof(sWord));
	while(*sRest == ' ')
	{
		sRest++;
	}
	const int iAt = *sRest ? 0 : this->iRows;
	//With the icon of what runs it.
	char sApplication[APPLICATION_MAX_PATH];
	int iSlot = -1;
	if((FindInstalledApplication(sWord, sApplication) && IsFormApplication(sApplication)) || FindInstalledApplication("Cmd", sApplication))
	{
		iSlot = this->AddFound(sApplication);
	}
	this->InsertRow(iAt, this->sRunText, TASKMENU_COMMAND)->iFound = iSlot;
}

void TaskMenuForm::BuildRows(void)
{
	this->iRows = 0;
	if(this->eView == VIEW_SEARCH)
	{
		this->Search(this->Box.Text());
		return;
	}
	if(this->eView == VIEW_HOME)
	{
		for(uint uPin = 0; uPin < this->pPins->Count(); uPin++)
		{
			if(this->pPinEntries[uPin].uKind != ENTRY_GONE)
			{
				TaskRow *pRow = &this->Rows[this->iRows++];
				pRow->sText = this->pPinEntries[uPin].sLabel;
				pRow->uCommand = TASKMENU_ENTRY;
				pRow->iNode = -1;
				pRow->iPin = (int)uPin;
				pRow->iRecent = -1;
				pRow->iFound = -1;
			}
		}
		for(int iEntry = 0; iEntry < this->iRecent; iEntry++)
		{
			TaskRow *pRow = &this->Rows[this->iRows++];
			pRow->sText = this->pRecent[iEntry].sLabel;
			pRow->uCommand = TASKMENU_ENTRY;
			pRow->iNode = -1;
			pRow->iPin = -1;
			pRow->iRecent = iEntry;
			pRow->iFound = -1;
		}
		return;
	}
	for(int iNode = 0; iNode < this->iNodes; iNode++)
	{
		const TaskNode *pNode = &this->Nodes[iNode];
		if(!this->IsVisible(iNode))
		{
			continue;
		}
		TaskRow *pRow = &this->Rows[this->iRows++];
		pRow->sText = pNode->pEntry->sLabel;
		pRow->uCommand = pNode->bFolder ? TASKMENU_NONE : TASKMENU_ENTRY;
		pRow->iNode = iNode;
		pRow->iPin = -1;
		pRow->iRecent = -1;
		pRow->iFound = -1;
	}
}

//The places that the user wants, and at the bottom what Shutdown does, with the other two above it when the arrow was pressed.
void TaskMenuForm::BuildRight(void)
{
	this->iRight = 0;
	this->iPlaces = 0;
	for(uint uCommand = TASKMENU_COMPUTER; uCommand <= TASKMENU_HELP; uCommand++)
	{
		if(this->Settings.bShow[uCommand - TASKMENU_COMPUTER])
		{
			TaskRow Row = { TaskMenuSettings::Text(uCommand), uCommand, -1, -1, -1, -1 };
			this->Right[this->iRight++] = Row;
			this->iPlaces += (uCommand <= TASKMENU_TRASH) ? 1 : 0;
		}
	}
	for(uint uCommand = TASKMENU_SHUTDOWN; uCommand <= TASKMENU_EXIT && this->bPower; uCommand++)
	{
		if(uCommand != this->Settings.uShutdown)
		{
			TaskRow Row = { TaskMenuSettings::Text(uCommand), uCommand, -1, -1, -1, -1 };
			this->Right[this->iRight++] = Row;
		}
	}
	TaskRow Last = { TaskMenuSettings::Text(this->Settings.uShutdown), this->Settings.uShutdown, -1, -1, -1, -1 };
	this->Right[this->iRight++] = Last;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
//Opening and closing:

void TaskMenuForm::Open(bool bSelectFirst)
{
	this->Check();
	this->bIndexed = false;
	this->Habits.Load();
	const Rect rWork = Application::WorkArea();
	const int iHeight = (MENU_HEIGHT < rWork.iHeight) ? MENU_HEIGHT : rWork.iHeight;
	this->bPower = false;
	this->BuildRight();
	for(int iNode = 0; iNode < this->iNodes; iNode++)
	{
		this->Nodes[iNode].bExpanded = false;
	}
	this->eView = VIEW_HOME;
	this->iScroll = 0;
	this->Box.SetText("");
	this->iDragRow = -1;
	this->iDropRow = -1;
	this->BuildRows();
	this->iHotColumn = 0;
	this->iHot = (bSelectFirst && this->iRows) ? 0 : -1;
	this->SetBounds(0, rWork.Bottom() - iHeight, LEFT_WIDTH + RIGHT_WIDTH, iHeight);
	this->Box.SetBounds(MARGIN, iHeight - BOX_HEIGHT - MARGIN, LEFT_WIDTH - 2 * MARGIN, BOX_HEIGHT);
	if(Form::Show())
	{
		this->Activate();
		this->Box.Focus();
		this->Invalidate();
	}
}

bool TaskMenuForm::WasJustClosed(void)
{
	return this->uClosedAt && GetTickCount() - this->uClosedAt < REOPEN_TIME;
}

void TaskMenuForm::OnClosed(void)
{
	this->Watch.Stop();
	this->uClosedAt = GetTickCount();
	Form::OnClosed();
}

void TaskMenuForm::OnDeactivated(Component *pSender)
{
	if(!this->ItemMenu.IsOpen() && !this->FileMenu.IsOpen()) //That has the keys then, see OnWatch().
	{
		this->Close();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The menu of an item, and moving the pinned ones:

void TaskMenuForm::ShowItemMenu(int iRow)
{
	const DesktopEntry *pFile = (iRow >= 0 && iRow < this->iRows) ? this->EntryOf(&this->Rows[iRow]) : NULL;
	if(!pFile)
	{
		return;
	}
	this->iMenuRow = iRow;
	this->Show(0, iRow);
	const int iPin = this->pPins->Find(pFile->sPath);
	const int iNode = this->Rows[iRow].iNode;
	this->ItemMenu.Clear();
	this->ItemMenu.Add("&Open", this, &TaskMenuForm::OnItemOpen);
	if(FilePaths::IsShortcut(pFile->sPath))
	{
		this->ItemMenu.Add("Open &file location", this, &TaskMenuForm::OnItemLocation);
	}
	this->ItemMenu.AddSeparator();
	this->ItemMenu.Add((iPin >= 0) ? "Unpi&n from Task menu" : "Pi&n to Task menu", this, &TaskMenuForm::OnItemPin);
	if(iPin >= 0)
	{
		this->ItemMenu.Add("&Rename...", this, &TaskMenuForm::OnItemRename);
		this->ItemMenu.Add("Move &up", this, &TaskMenuForm::OnItemUp)->SetEnabled(iPin > 0);
		this->ItemMenu.Add("Move &down", this, &TaskMenuForm::OnItemDown)->SetEnabled(iPin + 1 < (int)this->pPins->Count());
	}
	if(this->Rows[iRow].iRecent >= 0)
	{
		this->ItemMenu.Add("Remove from this &list", this, &TaskMenuForm::OnItemRemove);
	}
	if(iNode >= 0 && this->Nodes[iNode].bNew && this->Settings.bMarkNew)
	{
		this->ItemMenu.Add("Dis&miss \"New\"", this, &TaskMenuForm::OnItemDismiss);
	}
	this->ItemMenu.AddSeparator();
	this->ItemMenu.Add("Pin to &taskbar", this, &TaskMenuForm::OnItemTaskbar);
	this->ItemMenu.Add("Propert&ies...", this, &TaskMenuForm::OnItemProperties);
	this->ItemMenu.Show(this, this->iIcon + 2 * MARGIN, LIST_TOP + (iRow - this->iScroll + 1) * this->iRowHeight);
	this->Watch.Start();
}

//Those that are there, beside the row.
void TaskMenuForm::ShowFiles(int iRow)
{
	const DesktopEntry *pFile = this->EntryOf(&this->Rows[iRow]);
	const uint uFiles = RecentItems::Files(pFile->sProgram, this->Files, RECENT_MAX_FILES);
	this->iMenuRow = iRow;
	this->Show(0, iRow);
	this->FileMenu.Clear();
	for(uint uFile = 0; uFile < uFiles; uFile++)
	{
		if(!FilePaths::Exists(this->Files[uFile].sPath))
		{
			continue;
		}
		//A "&" in a name is not the letter of the item.
		char sName[2 * FILE_MAX_NAME];
		uint uAt = 0;
		for(const char *pChar = FilePaths::NameOf(this->Files[uFile].sPath); *pChar && uAt + 3 < sizeof(sName); pChar++)
		{
			if(*pChar == '&')
			{
				sName[uAt++] = '&';
			}
			sName[uAt++] = *pChar;
		}
		sName[uAt] = '\0';
		this->FileMenu.Add(sName, this, &TaskMenuForm::OnFile)->SetTag(this->Files[uFile].sPath);
	}
	if(!this->FileMenu.First())
	{
		this->FileMenu.Add("The files are not there any more")->SetEnabled(false);
	}
	this->FileMenu.Show(this, LEFT_WIDTH - 4, LIST_TOP + (iRow - this->iScroll) * this->iRowHeight, true);
	this->Watch.Start();
}

void TaskMenuForm::OnFile(Component *pSender)
{
	snprintf(this->sFile, sizeof(this->sFile), "%s", (const char *)static_cast<MenuItem *>(pSender)->Tag());
	this->Pick(TASKMENU_RECENT_FILE, this->EntryOf(&this->Rows[this->iMenuRow]));
}

//From the list on the screen, the next Check() reads it again.
void TaskMenuForm::OnItemRemove(Component *pSender)
{
	const int iEntry = this->Rows[this->iMenuRow].iRecent;
	RecentPath *pPaths = new RecentPath[RECENT_MAX_APPLICATIONS];
	const uint uPaths = RecentItems::Applications(pPaths, RECENT_MAX_APPLICATIONS);
	for(uint uPath = 0; uPath < uPaths; uPath++)
	{
		char sProgram[FILE_MAX_NAME];
		RecentItems::NameOf(pPaths[uPath].sPath, sProgram);
		if(strcmpi(sProgram, this->pRecent[iEntry].sProgram) == 0)
		{
			RecentItems::RemoveApplication(pPaths[uPath].sPath);
		}
	}
	delete[] pPaths;
	this->ReadRecent();
	this->BuildRows();
	this->iHot = -1;
	this->Activate();
	this->Box.Focus();
	this->Invalidate();
}

void TaskMenuForm::OnItemDismiss(Component *pSender)
{
	this->Dismiss(this->Rows[this->iMenuRow].iNode);
	this->Activate();
	this->Box.Focus();
}

//A menu of an item has closed: without the keys, something else was clicked.
void TaskMenuForm::OnWatch(Component *pSender)
{
	if(!this->ItemMenu.IsOpen() && !this->FileMenu.IsOpen())
	{
		this->Watch.Stop();
		if(!this->IsActive())
		{
			this->Close();
		}
	}
}

void TaskMenuForm::Pick(uint uCommand, const DesktopEntry *pChosen)
{
	this->uCommand = uCommand;
	this->pEntry = pChosen;
	this->Close();
	this->Chosen.Raise(this);
}

void TaskMenuForm::PinsChanged(void)
{
	if(!this->pPins->Save())
	{
		this->Close();
		MessageBox::Show(NULL, FileSystem::LastErrorText(), "The pinned items are not saved", MB_OK, ICON_ERROR);
		return;
	}
	this->ReadPins();
	this->ReadRecent();
	const int iScrolled = this->iScroll;
	this->BuildRows();
	this->iScroll = (iScrolled < this->iRows) ? iScrolled : 0;
	this->iHot = (this->iHot <= this->iRows) ? this->iHot : this->iRows;
	this->Activate();
	this->Box.Focus();
	this->Invalidate();
}

void TaskMenuForm::OnItemOpen(Component *pSender)
{
	this->Pick(TASKMENU_ENTRY, this->EntryOf(&this->Rows[this->iMenuRow]));
}

void TaskMenuForm::OnItemRename(Component *pSender)
{
	this->Pick(TASKMENU_RENAME, this->EntryOf(&this->Rows[this->iMenuRow]));
}

void TaskMenuForm::OnItemTaskbar(Component *pSender)
{
	this->Pick(TASKMENU_TO_TASKBAR, this->EntryOf(&this->Rows[this->iMenuRow]));
}

void TaskMenuForm::OnItemProperties(Component *pSender)
{
	this->Pick(TASKMENU_PROPERTIES, this->EntryOf(&this->Rows[this->iMenuRow]));
}

void TaskMenuForm::OnItemLocation(Component *pSender)
{
	this->Pick(TASKMENU_LOCATION, this->EntryOf(&this->Rows[this->iMenuRow]));
}

void TaskMenuForm::OnItemPin(Component *pSender)
{
	const DesktopEntry *pFile = this->EntryOf(&this->Rows[this->iMenuRow]);
	const int iPin = this->pPins->Find(pFile->sPath);
	if(iPin >= 0)
	{
		this->pPins->Remove((uint)iPin);
	}
	else if(!this->pPins->Add(pFile->sPath))
	{
		this->Close();
		MessageBox::Show(NULL, "The Task menu is full.", "Pin to Task menu", MB_OK, ICON_INFORMATION);
		return;
	}
	this->PinsChanged();
}

//Past the ones whose file is not there: those are not displayed.
void TaskMenuForm::OnItemUp(Component *pSender)
{
	const int iPin = this->pPins->Find(this->EntryOf(&this->Rows[this->iMenuRow])->sPath);
	int iTo = iPin - 1;
	while(iTo > 0 && this->pPinEntries[iTo].uKind == ENTRY_GONE)
	{
		iTo--;
	}
	this->pPins->Move((uint)iPin, (uint)iTo);
	this->PinsChanged();
}

void TaskMenuForm::OnItemDown(Component *pSender)
{
	const int iPin = this->pPins->Find(this->EntryOf(&this->Rows[this->iMenuRow])->sPath);
	int iTo = iPin + 1;
	while(iTo + 1 < (int)this->pPins->Count() && this->pPinEntries[iTo].uKind == ENTRY_GONE)
	{
		iTo++;
	}
	this->pPins->Move((uint)iPin, (uint)iTo);
	this->PinsChanged();
}

void TaskMenuForm::DropPin(int iRow)
{
	const int iFrom = this->Rows[this->iDragRow].iPin;
	int iTo = (iRow < this->iRows && this->Rows[iRow].iPin >= 0) ? this->Rows[iRow].iPin : (int)this->pPins->Count();
	iTo -= (iTo > iFrom) ? 1 : 0;
	this->pPins->Move((uint)iFrom, (uint)iTo);
	this->PinsChanged();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Where things are:

int TaskMenuForm::VisibleRows(void)
{
	return (this->Height() - LIST_TOP - BOTTOM_HEIGHT) / this->iRowHeight;
}

//Shutdown is at the bottom, with Restart and Exit above it.
int TaskMenuForm::RightTop(int iIndex)
{
	const int iBottom = (this->bPower ? 3 : 1);
	if(iIndex >= this->iRight - iBottom)
	{
		return this->Height() - MARGIN - (this->iRight - iIndex) * RIGHT_HEIGHT;
	}
	return MARGIN + iIndex * RIGHT_HEIGHT + (this->iPlaces && iIndex >= this->iPlaces ? RIGHT_GAP : 0);
}

bool TaskMenuForm::Hit(int iX, int iY, int *piColumn, int *piIndex)
{
	if(iX < 0 || iY < 0 || iX >= this->Width() || iY >= this->Height())
	{
		return false;
	}
	if(iX < LEFT_WIDTH)
	{
		*piColumn = 0;
		const int iFooter = this->Height() - BOTTOM_HEIGHT;
		if(iY >= iFooter && iY < iFooter + this->iRowHeight && this->eView != VIEW_SEARCH)
		{
			*piIndex = this->iRows;
			return true;
		}
		if(iY < LIST_TOP || iY >= LIST_TOP + this->VisibleRows() * this->iRowHeight)
		{
			return false;
		}
		*piIndex = this->iScroll + (iY - LIST_TOP) / this->iRowHeight;
		return *piIndex < this->iRows;
	}
	*piColumn = 1;
	for(int iItem = 0; iItem < this->iRight; iItem++)
	{
		const int iTop = this->RightTop(iItem);
		if(iY >= iTop && iY < iTop + RIGHT_HEIGHT)
		{
			*piIndex = (iItem == this->iRight - 1 && iX >= this->Width() - MARGIN - ARROW_WIDTH) ? this->iRight : iItem;
			return true;
		}
	}
	return false;
}

void TaskMenuForm::Show(int iColumn, int iIndex)
{
	this->iHotColumn = iColumn;
	this->iHot = iIndex;
	if(iColumn == 0 && iIndex >= 0 && iIndex < this->iRows)
	{
		if(iIndex < this->iScroll)
		{
			this->iScroll = iIndex;
		}
		else if(iIndex >= this->iScroll + this->VisibleRows())
		{
			this->iScroll = iIndex - this->VisibleRows() + 1;
		}
	}
	this->Invalidate();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Choosing:

void TaskMenuForm::SetView(VIEW eNew)
{
	this->eView = eNew;
	this->iScroll = 0;
	this->BuildRows();
	//The first one that can be chosen.
	int iFirst = 0;
	while(iFirst < this->iRows && !this->CanSelect(iFirst))
	{
		iFirst++;
	}
	this->Show(0, (iFirst < this->iRows) ? iFirst : -1);
}

//Opens or closes a directory in "All applications".
void TaskMenuForm::Toggle(int iNode)
{
	this->Nodes[iNode].bExpanded = !this->Nodes[iNode].bExpanded;
	this->BuildRows();
	for(int iRow = 0; iRow < this->iRows; iRow++)
	{
		if(this->Rows[iRow].iNode == iNode)
		{
			this->Show(0, iRow);
		}
	}
}

void TaskMenuForm::Choose(int iColumn, int iIndex)
{
	if(iIndex < 0)
	{
		return;
	}
	TaskRow Row;
	if(iColumn == 0)
	{
		if(iIndex == this->iRows && this->eView != VIEW_SEARCH)
		{
			this->SetView((this->eView == VIEW_HOME) ? VIEW_ALL : VIEW_HOME);
			return;
		}
		if(iIndex >= this->iRows)
		{
			return;
		}
		Row = this->Rows[iIndex];
		if(Row.uCommand == TASKMENU_HEADING)
		{
			return;
		}
		if(Row.uCommand == TASKMENU_NONE)
		{
			this->Toggle(Row.iNode);
			return;
		}
	}
	else if(iIndex == this->iRight) //The arrow.
	{
		this->bPower = !this->bPower;
		this->BuildRight();
		this->Show(1, this->iRight);
		return;
	}
	else{
		Row = this->Right[iIndex];
	}
	const DesktopEntry *pChosen = this->EntryOf(&Row);
	if(this->Settings.uRecent) //"None, and record nothing" is for this too.
	{
		if(Row.uCommand == TASKMENU_ENTRY && pChosen)
		{
			this->Habits.Used(HabitKey(pChosen));
		}
		else if(Row.uCommand >= TASKMENU_COMPUTER && Row.uCommand <= TASKMENU_HELP)
		{
			this->Habits.Used(Row.sText);
		}
	}
	if(Row.uCommand == TASKMENU_COMMAND)
	{
		snprintf(this->sFile, sizeof(this->sFile), "%s", this->Box.Text());
	}
	this->iPage = (Row.uCommand == TASKMENU_PAGE) ? Row.iFound : -1;
	this->Pick(Row.uCommand, pChosen);
}

void TaskMenuForm::OnSearchChanged(Component *pSender)
{
	if(this->Box.Text()[0])
	{
		this->SetView(VIEW_SEARCH); //The best match is marked.
	}
	else if(this->eView == VIEW_SEARCH)
	{
		this->SetView(VIEW_HOME);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Mouse and keys:

void TaskMenuForm::OnMouseDown(const MOUSEEVENT *pMouse)
{
	int iColumn;
	int iIndex;
	this->iDragRow = -1;
	this->iDropRow = -1;
	if((pMouse->uChanged & MOUSEBUTTON_LEFT) && this->eView == VIEW_HOME && this->Hit(pMouse->iX, pMouse->iY, &iColumn, &iIndex)
		&& iColumn == 0 && iIndex < this->iRows && this->Rows[iIndex].iPin >= 0)
	{
		this->iDragRow = iIndex;
		this->iDragFrom = pMouse->iY;
	}
}

void TaskMenuForm::OnMouseMove(const MOUSEEVENT *pMouse)
{
	int iColumn;
	int iIndex;
	const int iMoved = pMouse->iY - this->iDragFrom;
	if(this->iDragRow >= 0 && (pMouse->uButtons & MOUSEBUTTON_LEFT)
		&& (this->iDropRow >= 0 || iMoved >= DRAG_DISTANCE || iMoved <= -DRAG_DISTANCE))
	{
		int iDrop = this->iScroll + (pMouse->iY - LIST_TOP + this->iRowHeight / 2) / this->iRowHeight;
		const int iMost = this->iRows - this->iRecent; //The pinned ones are first.
		iDrop = (iDrop < 0) ? 0 : (iDrop > iMost) ? iMost : iDrop;
		if(iDrop != this->iDropRow)
		{
			this->iDropRow = iDrop;
			this->Invalidate();
		}
		return;
	}
	if(this->Hit(pMouse->iX, pMouse->iY, &iColumn, &iIndex) && (iColumn != this->iHotColumn || iIndex != this->iHot)
		&& (iColumn != 0 || this->CanSelect(iIndex)))
	{
		this->iHotColumn = iColumn;
		this->iHot = iIndex;
		this->Invalidate();
	}
}

void TaskMenuForm::OnMouseUp(const MOUSEEVENT *pMouse)
{
	int iColumn;
	int iIndex;
	if((pMouse->uChanged & MOUSEBUTTON_LEFT) && this->iDropRow >= 0)
	{
		//The end of a drag. Beside the menu, nothing moves.
		const int iDrop = this->iDropRow;
		this->iDropRow = -1;
		if(pMouse->iX >= 0 && pMouse->iX < LEFT_WIDTH)
		{
			this->DropPin(iDrop);
		}
		this->iDragRow = -1;
		this->Invalidate();
		return;
	}
	this->iDragRow = -1;
	if(!this->Hit(pMouse->iX, pMouse->iY, &iColumn, &iIndex))
	{
		return;
	}
	if(pMouse->uChanged & MOUSEBUTTON_LEFT)
	{
		if(iColumn == 0 && iIndex < this->iRows && pMouse->iX >= LEFT_WIDTH - ARROW_AREA && this->HasFiles(&this->Rows[iIndex]))
		{
			this->ShowFiles(iIndex);
			return;
		}
		this->Choose(iColumn, iIndex);
	}
	else if((pMouse->uChanged & MOUSEBUTTON_RIGHT) && iColumn == 0)
	{
		this->ShowItemMenu(iIndex);
	}
}

bool TaskMenuForm::OnMouseWheel(const MOUSEEVENT *pMouse)
{
	const int iMost = this->iRows - this->VisibleRows();
	int iNew = this->iScroll + pMouse->iWheel * 3;
	iNew = (iNew > iMost) ? iMost : iNew;
	this->iScroll = (iNew < 0) ? 0 : iNew;
	this->Invalidate();
	return true;
}

//The search box has the keys: these are for the menu. Left and Right are for the box when there is text in it.
bool TaskMenuForm::OnPreviewKey(const KEYPRESS *pKey)
{
	const bool bText = this->Box.Text()[0] != 0;
	const TaskNode *pNode = (this->iHotColumn == 0 && this->iHot >= 0 && this->iHot < this->iRows && this->Rows[this->iHot].iNode >= 0)
		? &this->Nodes[this->Rows[this->iHot].iNode] : NULL;
	switch(pKey->uKey)
	{
		case KEY_F10: //With Shift: the menu of the right button.
			if((pKey->uModifiers & KEYMOD_SHIFT) && this->iHotColumn == 0)
			{
				this->ShowItemMenu(this->iHot);
			}
			return true;
		case KEY_ESCAPE:
			if(bText)
			{
				this->Box.SetText("");
				this->SetView(VIEW_HOME);
			}
			else if(this->eView == VIEW_ALL)
			{
				this->SetView(VIEW_HOME);
			}
			else{
				this->Close();
			}
			return true;
		case KEY_RETURN:
			this->Choose(this->iHotColumn, this->iHot);
			return true;
		case KEY_ARROWUP:
		case KEY_ARROWDOWN:
		{
			//Around the end. "All applications" is the last one at the left.
			const int iCount = (this->iHotColumn == 1) ? this->iRight : this->iRows + (this->eView == VIEW_SEARCH ? 0 : 1);
			if(iCount > 0)
			{
				const int iStep = (pKey->uKey == KEY_ARROWDOWN) ? 1 : -1;
				const int iFrom = (this->iHot < 0 || this->iHot >= iCount) ? ((iStep > 0) ? -1 : 0) : this->iHot;
				int iTo = (iFrom + iStep + iCount) % iCount;
				while(this->iHotColumn == 0 && !this->CanSelect(iTo))
				{
					iTo = (iTo + iStep + iCount) % iCount;
				}
				this->Show(this->iHotColumn, iTo);
			}
			return true;
		}
		case KEY_ARROWRIGHT:
			if(bText)
			{
				return false;
			}
			if(this->iHotColumn == 0)
			{
				if(this->iHot >= 0 && this->iHot < this->iRows && this->HasFiles(&this->Rows[this->iHot]))
				{
					this->ShowFiles(this->iHot);
					return true;
				}
				if(this->eView == VIEW_ALL && pNode && pNode->bFolder && !pNode->bExpanded)
				{
					this->Toggle(this->Rows[this->iHot].iNode);
				}
				else{
					this->Show(1, 0);
				}
			}
			else if(this->iHot >= this->iRight - 1) //Shutdown.
			{
				this->Choose(1, this->iRight);
			}
			return true;
		case KEY_ARROWLEFT:
			if(bText)
			{
				return false;
			}
			if(this->iHotColumn == 1)
			{
				this->Show(0, this->iRows ? this->iScroll : 0);
			}
			else if(this->eView == VIEW_ALL && pNode && pNode->bFolder && pNode->bExpanded)
			{
				this->Toggle(this->Rows[this->iHot].iNode);
			}
			else if(this->eView == VIEW_ALL && pNode && pNode->iParent >= 0)
			{
				this->Toggle(pNode->iParent);
			}
			return true;
		case KEY_TAB:
			return true; //The box keeps the keys.
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Drawing:

void TaskMenuForm::PaintLeft(Painter *pPainter, int iRow, int iTop, bool bHot)
{
	const TaskRow *pRow = &this->Rows[iRow];
	const TaskNode *pNode = (pRow->iNode >= 0) ? &this->Nodes[pRow->iNode] : NULL;
	if(pRow->uCommand == TASKMENU_HEADING)
	{
		const int iTextTop = iTop + this->iRowHeight - Painter::LineHeight() - 2;
		const int iAfter = MARGIN + Painter::TextWidth(pRow->sText) + MARGIN;
		pPainter->DrawText(MARGIN, iTextTop, pRow->sText, COLOR_GRAY_TEXT);
		pPainter->FillRect(iAfter, iTextTop + Painter::LineHeight() / 2, LEFT_WIDTH - iAfter - MARGIN, 1, COLOR_BORDER);
		return;
	}
	if(this->eView == VIEW_HOME && pRow->iRecent == 0 && iRow > 0)
	{
		pPainter->FillRect(MARGIN, iTop - 1, LEFT_WIDTH - 2 * MARGIN, 1, COLOR_BORDER); //The recent ones follow.
	}
	const int iX = MARGIN + ((this->eView == VIEW_ALL && pNode) ? pNode->iDepth * INDENT : 0);
	if(bHot)
	{
		pPainter->FillRect(4, iTop, LEFT_WIDTH - 8, this->iRowHeight, COLOR_MENU_HOT);
	}
	const DesktopEntry *pFile = this->EntryOf(pRow);
	if(pFile && pFile->pIcon)
	{
		pPainter->DrawImage(Rect(iX, iTop + (this->iRowHeight - this->iIcon) / 2, this->iIcon, this->iIcon), pFile->pIcon);
	}
	const int iText = iX + this->iIcon + MARGIN;
	const bool bNew = pNode && pNode->bNew && this->Settings.bMarkNew;
	const int iNewWidth = bNew ? Painter::TextWidth("New") + MARGIN : 0;
	pPainter->DrawTextFit(iText, iTop + (this->iRowHeight - Painter::LineHeight()) / 2, pRow->sText, COLOR_TEXT,
		LEFT_WIDTH - iText - 24 - iNewWidth);
	if(bNew)
	{
		pPainter->DrawText(LEFT_WIDTH - 22 - iNewWidth, iTop + (this->iRowHeight - Painter::LineHeight()) / 2, "New", COLOR_SELECT);
	}
	if(this->HasFiles(pRow))
	{
		const int iArrow = LEFT_WIDTH - 18;
		const int iMiddle = iTop + this->iRowHeight / 2;
		pPainter->FillTriangle(iArrow - 2, iMiddle - 5, iArrow - 2, iMiddle + 5, iArrow + 3, iMiddle, COLOR_GRAY_TEXT);
	}
	if(pRow->uCommand == TASKMENU_NONE)
	{
		//Right when it is closed, down when it is open.
		const int iArrow = LEFT_WIDTH - 18;
		const int iMiddle = iTop + this->iRowHeight / 2;
		if(pNode && pNode->bExpanded)
		{
			pPainter->FillTriangle(iArrow - 5, iMiddle - 2, iArrow + 5, iMiddle - 2, iArrow, iMiddle + 3, COLOR_GRAY_TEXT);
		}
		else{
			pPainter->FillTriangle(iArrow - 2, iMiddle - 5, iArrow - 2, iMiddle + 5, iArrow + 3, iMiddle, COLOR_GRAY_TEXT);
		}
	}
}

void TaskMenuForm::PaintRight(Painter *pPainter)
{
	pPainter->FillRect(LEFT_WIDTH, 0, RIGHT_WIDTH, this->Height(), COLOR_TASKBAR);
	if(this->iPlaces && this->iRight > this->iPlaces + (this->bPower ? 3 : 1))
	{
		pPainter->FillRect(LEFT_WIDTH + MARGIN, MARGIN + this->iPlaces * RIGHT_HEIGHT + RIGHT_GAP / 2, RIGHT_WIDTH - 2 * MARGIN, 1,
			COLOR_TASKBAR_LINE);
	}
	for(int iItem = 0; iItem < this->iRight; iItem++)
	{
		const int iTop = this->RightTop(iItem);
		const bool bShutdown = iItem == this->iRight - 1;
		const int iWidth = RIGHT_WIDTH - MARGIN - (bShutdown ? ARROW_WIDTH + MARGIN : MARGIN) + MARGIN / 2;
		if(bShutdown)
		{
			pPainter->FillRect(LEFT_WIDTH + MARGIN / 2, iTop, RIGHT_WIDTH - MARGIN, RIGHT_HEIGHT, COLOR_TASKBAR_HOT);
		}
		if(this->iHotColumn == 1 && this->iHot == iItem)
		{
			pPainter->FillRect(LEFT_WIDTH + MARGIN / 2, iTop, iWidth, RIGHT_HEIGHT, COLOR_TASKBAR_PRESSED);
		}
		pPainter->DrawTextFit(LEFT_WIDTH + MARGIN + 4, iTop + (RIGHT_HEIGHT - Painter::LineHeight()) / 2, this->Right[iItem].sText,
			COLOR_TASKBAR_TEXT, iWidth - MARGIN);
		if(bShutdown)
		{
			const int iLeft = this->Width() - MARGIN / 2 - ARROW_WIDTH;
			const int iMiddle = iTop + RIGHT_HEIGHT / 2;
			if(this->iHotColumn == 1 && this->iHot == this->iRight)
			{
				pPainter->FillRect(iLeft, iTop, ARROW_WIDTH, RIGHT_HEIGHT, COLOR_TASKBAR_PRESSED);
			}
			pPainter->FillRect(iLeft, iTop + 4, 1, RIGHT_HEIGHT - 8, COLOR_TASKBAR_LINE);
			//Up: that is where the others appear.
			pPainter->FillTriangle(iLeft + ARROW_WIDTH / 2 - 5, iMiddle + 2, iLeft + ARROW_WIDTH / 2 + 5, iMiddle + 2,
				iLeft + ARROW_WIDTH / 2, iMiddle - 3, COLOR_TASKBAR_TEXT);
		}
	}
}

void TaskMenuForm::OnPaint(Painter *pPainter)
{
	pPainter->FillRect(0, 0, this->Width(), this->Height(), COLOR_CONTENT);
	const int iVisible = this->VisibleRows();
	for(int iRow = this->iScroll; iRow < this->iRows && iRow < this->iScroll + iVisible; iRow++)
	{
		this->PaintLeft(pPainter, iRow, LIST_TOP + (iRow - this->iScroll) * this->iRowHeight, this->iHotColumn == 0 && this->iHot == iRow);
	}
	if(this->iDropRow >= this->iScroll && this->iDropRow <= this->iScroll + iVisible)
	{
		pPainter->FillRect(MARGIN, LIST_TOP + (this->iDropRow - this->iScroll) * this->iRowHeight - 1, LEFT_WIDTH - 2 * MARGIN, 2, COLOR_SELECT);
	}
	if(this->iRows > iVisible)
	{
		//Only to show where it is: the wheel and the keys scroll.
		const int iTrack = iVisible * this->iRowHeight;
		pPainter->FillRect(LEFT_WIDTH - 3, LIST_TOP + iTrack * this->iScroll / this->iRows, 2, iTrack * iVisible / this->iRows, COLOR_BORDER);
	}
	const int iFooter = this->Height() - BOTTOM_HEIGHT;
	if(this->eView == VIEW_SEARCH)
	{
		if(!this->iRows)
		{
			pPainter->DrawText(MARGIN, LIST_TOP + (this->iRowHeight - Painter::LineHeight()) / 2, "Nothing found.", COLOR_GRAY_TEXT);
		}
	}
	else{
		pPainter->FillRect(MARGIN, iFooter - 3, LEFT_WIDTH - 2 * MARGIN, 1, COLOR_BORDER);
		if(this->iHotColumn == 0 && this->iHot == this->iRows)
		{
			pPainter->FillRect(4, iFooter, LEFT_WIDTH - 8, this->iRowHeight, COLOR_MENU_HOT);
		}
		pPainter->DrawText(MARGIN + this->iIcon + MARGIN, iFooter + (this->iRowHeight - Painter::LineHeight()) / 2,
			(this->eView == VIEW_HOME) ? "All applications" : "Back", COLOR_TEXT);
		const int iX = MARGIN + this->iIcon / 2;
		const int iMiddle = iFooter + this->iRowHeight / 2;
		const int iPoint = (this->eView == VIEW_HOME) ? 4 : -4;
		pPainter->FillTriangle(iX - iPoint / 2, iMiddle - 5, iX - iPoint / 2, iMiddle + 5, iX + iPoint / 2 + (iPoint > 0 ? 1 : -1), iMiddle,
			COLOR_GRAY_TEXT);
	}
	this->PaintRight(pPainter);
	pPainter->DrawRect(0, 0, this->Width(), this->Height(), COLOR_BORDER);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
