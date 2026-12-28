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

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define LEFT_WIDTH		260
#define RIGHT_WIDTH		170
#define MENU_HEIGHT		446		//Less when the screen is not that high.
#define ROW_HEIGHT		32		//Of the left column.
#define RIGHT_HEIGHT	30
#define RIGHT_GAP		9		//The line under the places.
#define PLACES			3		//The items above it.
#define LIST_TOP		6
#define BOTTOM_HEIGHT	74		//"All applications" and the search box, below the list.
#define BOX_HEIGHT		26
#define MARGIN			8
#define ICON_PIXELS		24
#define INDENT			18
#define ARROW_WIDTH		32		//Beside Shutdown.
#define REOPEN_TIME		250		//Milliseconds: the press that closed it does not open it again.
#define NO_MATCH		100
#define DRAG_DISTANCE	5		//Pixels before a press becomes a drag.
#define WATCH_TIME		100
#define ENTRY_GONE		0xFF	//A pinned file that is not there.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static char Lower(char cChar)
{
	return (cChar >= 'A' && cChar <= 'Z') ? (char)(cChar - 'A' + 'a') : cChar;
}

static bool StartsWith(const char *sText, const char *sWords)
{
	for(; *sWords; sText++, sWords++)
	{
		if(Lower(*sText) != Lower(*sWords))
		{
			return false;
		}
	}
	return true;
}

//How well it fits what was typed, less is better: 0 the name starts with it, 1 a word of it does, 2 it is somewhere in it, NO_MATCH not at all. A word
//	starts after a space, "-" or "_", and at a capital after a small letter, like "Man" of "TaskMan".
static int Score(const char *sName, const char *sWords)
{
	int iBest = NO_MATCH;
	for(int iAt = 0; sName[iAt]; iAt++)
	{
		if(!StartsWith(sName + iAt, sWords))
		{
			continue;
		}
		if(iAt == 0)
		{
			return 0;
		}
		const char cBefore = sName[iAt - 1];
		const bool bWord = cBefore == ' ' || cBefore == '-' || cBefore == '_'
			|| (cBefore >= 'a' && cBefore <= 'z' && sName[iAt] >= 'A' && sName[iAt] <= 'Z');
		const int iScore = bWord ? 1 : 2;
		iBest = (iScore < iBest) ? iScore : iBest;
	}
	return iBest;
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

	this->ItemMenu.Add("&Open", this, &TaskMenuForm::OnItemOpen);
	this->ItemMenu.AddSeparator();
	this->pPinItem = this->ItemMenu.Add("Pi&n to Task menu", this, &TaskMenuForm::OnItemPin);
	this->pRenameItem = this->ItemMenu.Add("&Rename...", this, &TaskMenuForm::OnItemRename);
	this->pUpItem = this->ItemMenu.Add("Move &up", this, &TaskMenuForm::OnItemUp);
	this->pDownItem = this->ItemMenu.Add("Move &down", this, &TaskMenuForm::OnItemDown);
	this->ItemMenu.AddSeparator();
	this->ItemMenu.Add("Pin to &taskbar", this, &TaskMenuForm::OnItemTaskbar);
	this->ItemMenu.Add("Propert&ies...", this, &TaskMenuForm::OnItemProperties);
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
	DesktopEntry *pEntries = DesktopFiles::ReadEntries(sDirectory, ICONS_LARGE, &uCount);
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
		if(!DesktopFiles::ReadEntry(pPin->sPath, ICONS_LARGE, pEntry))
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
	TaskPins *pNow = new TaskPins;
	pNow->Load();
	const bool bSamePins = pNow->Signature() == this->uPinSignature;
	delete pNow;
	const bool bSameMenu = this->uSignature && DesktopFiles::Signature(DESKTOP_MENU, true) == this->uSignature;
	if(!bSamePins || !bSameMenu) //A pinned shortcut of Menu may have changed with it.
	{
		this->ReadPins();
	}
	if(bSameMenu)
	{
		return;
	}
	this->Free();
	this->uSignature = DesktopFiles::Signature(DESKTOP_MENU, true);
	char sDirectory[APPLICATION_MAX_PATH];
	DesktopFiles::Directory(DESKTOP_MENU, sDirectory);
	this->ReadDirectory(sDirectory, -1, 0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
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
	const int iFits = Score(sText, this->Box.Text());
	if(iFits == NO_MATCH)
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
	const int iScore = iFits * 1000 + (int)strlen(sText);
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
	piScores[iAt] = iScore;
}

const DesktopEntry *TaskMenuForm::EntryOf(const TaskRow *pRow)
{
	if(pRow->iPin >= 0)
	{
		return &this->pPinEntries[pRow->iPin];
	}
	return (pRow->iNode >= 0) ? this->Nodes[pRow->iNode].pEntry : NULL;
}

//What is pinned, the files of Menu, then the items of the right column.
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
	for(int iNode = 0; iNode < this->iNodes; iNode++)
	{
		if(!this->Nodes[iNode].bFolder && this->Nodes[iNode].pEntry->uKind != ENTRY_DIRECTORY)
		{
			this->AddHit(this->Nodes[iNode].pEntry->sLabel, TASKMENU_ENTRY, iNode, -1, iScores);
		}
	}
	for(int iItem = 0; iItem < this->iRight; iItem++)
	{
		this->AddHit(this->Right[iItem].sText, this->Right[iItem].uCommand, -1, -1, iScores);
	}
	if(!this->bPower)
	{
		this->AddHit("Restart", TASKMENU_RESTART, -1, -1, iScores);
		this->AddHit("Exit to shell", TASKMENU_EXIT, -1, -1, iScores);
	}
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
			}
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
	}
}

void TaskMenuForm::BuildRight(void)
{
	static const TaskRow gItems[] = {
		{ "Computer", TASKMENU_COMPUTER, -1, -1 }, { "Desktop", TASKMENU_DESKTOP, -1, -1 }, { "Trash Bin", TASKMENU_TRASH, -1, -1 },
		{ "Preferences", TASKMENU_PREFERENCES, -1, -1 }, { "Task Manager", TASKMENU_TASKMANAGER, -1, -1 }, { "Run...", TASKMENU_RUN, -1, -1 },
		{ "Help", TASKMENU_HELP, -1, -1 }, { "Restart", TASKMENU_RESTART, -1, -1 }, { "Exit to shell", TASKMENU_EXIT, -1, -1 },
		{ "Shutdown", TASKMENU_SHUTDOWN, -1, -1 }
	};
	this->iRight = 0;
	for(uint uItem = 0; uItem < sizeof(gItems) / sizeof(gItems[0]); uItem++)
	{
		const uint uCommand = gItems[uItem].uCommand;
		if(this->bPower || (uCommand != TASKMENU_RESTART && uCommand != TASKMENU_EXIT))
		{
			this->Right[this->iRight++] = gItems[uItem];
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Opening and closing:

void TaskMenuForm::Open(bool bSelectFirst)
{
	this->Check();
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
	if(!this->ItemMenu.IsOpen()) //That has the keys then, see OnWatch().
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
	this->pPinItem->SetText((iPin >= 0) ? "Unpi&n from Task menu" : "Pi&n to Task menu");
	this->pRenameItem->SetEnabled(iPin >= 0);
	this->pUpItem->SetEnabled(iPin > 0);
	this->pDownItem->SetEnabled(iPin >= 0 && iPin + 1 < (int)this->pPins->Count());
	this->ItemMenu.Show(this, ICON_PIXELS + 2 * MARGIN, LIST_TOP + (iRow - this->iScroll + 1) * ROW_HEIGHT);
	this->Watch.Start();
}

//The menu of an item has closed: without the keys, something else was clicked.
void TaskMenuForm::OnWatch(Component *pSender)
{
	if(!this->ItemMenu.IsOpen())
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
	int iTo = (iRow < this->iRows) ? this->Rows[iRow].iPin : (int)this->pPins->Count();
	iTo -= (iTo > iFrom) ? 1 : 0;
	this->pPins->Move((uint)iFrom, (uint)iTo);
	this->PinsChanged();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Where things are:

int TaskMenuForm::VisibleRows(void)
{
	return (this->Height() - LIST_TOP - BOTTOM_HEIGHT) / ROW_HEIGHT;
}

//Shutdown is at the bottom, with Restart and Exit above it.
int TaskMenuForm::RightTop(int iIndex)
{
	const int iBottom = (this->bPower ? 3 : 1);
	if(iIndex >= this->iRight - iBottom)
	{
		return this->Height() - MARGIN - (this->iRight - iIndex) * RIGHT_HEIGHT;
	}
	return MARGIN + iIndex * RIGHT_HEIGHT + (iIndex >= PLACES ? RIGHT_GAP : 0);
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
		if(iY >= iFooter && iY < iFooter + ROW_HEIGHT && this->eView != VIEW_SEARCH)
		{
			*piIndex = this->iRows;
			return true;
		}
		if(iY < LIST_TOP || iY >= LIST_TOP + this->VisibleRows() * ROW_HEIGHT)
		{
			return false;
		}
		*piIndex = this->iScroll + (iY - LIST_TOP) / ROW_HEIGHT;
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
	this->Show(0, this->iRows ? 0 : -1);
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
	this->Pick(Row.uCommand, this->EntryOf(&Row));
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
		&& iColumn == 0 && iIndex < this->iRows)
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
		int iDrop = this->iScroll + (pMouse->iY - LIST_TOP + ROW_HEIGHT / 2) / ROW_HEIGHT;
		iDrop = (iDrop < 0) ? 0 : (iDrop > this->iRows) ? this->iRows : iDrop;
		if(iDrop != this->iDropRow)
		{
			this->iDropRow = iDrop;
			this->Invalidate();
		}
		return;
	}
	if(this->Hit(pMouse->iX, pMouse->iY, &iColumn, &iIndex) && (iColumn != this->iHotColumn || iIndex != this->iHot))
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
				this->Show(this->iHotColumn, (iFrom + iStep + iCount) % iCount);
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
	const int iX = MARGIN + ((this->eView == VIEW_ALL && pNode) ? pNode->iDepth * INDENT : 0);
	if(bHot)
	{
		pPainter->FillRect(4, iTop, LEFT_WIDTH - 8, ROW_HEIGHT, COLOR_MENU_HOT);
	}
	const DesktopEntry *pFile = this->EntryOf(pRow);
	if(pFile && pFile->pIcon)
	{
		pPainter->DrawImage(Rect(iX, iTop + (ROW_HEIGHT - ICON_PIXELS) / 2, ICON_PIXELS, ICON_PIXELS), pFile->pIcon);
	}
	const int iText = iX + ICON_PIXELS + MARGIN;
	pPainter->DrawTextFit(iText, iTop + (ROW_HEIGHT - Painter::LineHeight()) / 2, pRow->sText, COLOR_TEXT, LEFT_WIDTH - iText - 24);
	if(pRow->uCommand == TASKMENU_NONE)
	{
		//Right when it is closed, down when it is open.
		const int iArrow = LEFT_WIDTH - 18;
		const int iMiddle = iTop + ROW_HEIGHT / 2;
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
	pPainter->FillRect(LEFT_WIDTH + MARGIN, MARGIN + PLACES * RIGHT_HEIGHT + RIGHT_GAP / 2, RIGHT_WIDTH - 2 * MARGIN, 1, COLOR_TASKBAR_LINE);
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
		this->PaintLeft(pPainter, iRow, LIST_TOP + (iRow - this->iScroll) * ROW_HEIGHT, this->iHotColumn == 0 && this->iHot == iRow);
	}
	if(this->iDropRow >= this->iScroll && this->iDropRow <= this->iScroll + iVisible)
	{
		pPainter->FillRect(MARGIN, LIST_TOP + (this->iDropRow - this->iScroll) * ROW_HEIGHT - 1, LEFT_WIDTH - 2 * MARGIN, 2, COLOR_SELECT);
	}
	if(this->iRows > iVisible)
	{
		//Only to show where it is: the wheel and the keys scroll.
		const int iTrack = iVisible * ROW_HEIGHT;
		pPainter->FillRect(LEFT_WIDTH - 3, LIST_TOP + iTrack * this->iScroll / this->iRows, 2, iTrack * iVisible / this->iRows, COLOR_BORDER);
	}
	const int iFooter = this->Height() - BOTTOM_HEIGHT;
	if(this->eView == VIEW_SEARCH)
	{
		if(!this->iRows)
		{
			pPainter->DrawText(MARGIN, LIST_TOP + (ROW_HEIGHT - Painter::LineHeight()) / 2, "Nothing found.", COLOR_GRAY_TEXT);
		}
	}
	else{
		pPainter->FillRect(MARGIN, iFooter - 3, LEFT_WIDTH - 2 * MARGIN, 1, COLOR_BORDER);
		if(this->iHotColumn == 0 && this->iHot == this->iRows)
		{
			pPainter->FillRect(4, iFooter, LEFT_WIDTH - 8, ROW_HEIGHT, COLOR_MENU_HOT);
		}
		pPainter->DrawText(MARGIN + ICON_PIXELS + MARGIN, iFooter + (ROW_HEIGHT - Painter::LineHeight()) / 2,
			(this->eView == VIEW_HOME) ? "All applications" : "Back", COLOR_TEXT);
		const int iX = MARGIN + ICON_PIXELS / 2;
		const int iMiddle = iFooter + ROW_HEIGHT / 2;
		const int iPoint = (this->eView == VIEW_HOME) ? 4 : -4;
		pPainter->FillTriangle(iX - iPoint / 2, iMiddle - 5, iX - iPoint / 2, iMiddle + 5, iX + iPoint / 2 + (iPoint > 0 ? 1 : -1), iMiddle,
			COLOR_GRAY_TEXT);
	}
	this->PaintRight(pPainter);
	pPainter->DrawRect(0, 0, this->Width(), this->Height(), COLOR_BORDER);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
