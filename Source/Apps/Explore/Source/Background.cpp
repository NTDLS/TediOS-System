////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DESKTOP_BACKGROUND_CPP_
#define _DESKTOP_BACKGROUND_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The background of Desktop and its icons, see Desktop.h. The icons are on a grid of cells, in columns from the top
        left. Where each one is, is kept in Layout.yaml by the name of its file:

            icons:
              - file: "Computer.lnk"
                column: 0
                row: 0

    The Trash Bin is ":Trash Bin" there. It is always displayed, and is not a file of Contents.
    A file of Contents that is not in it gets the first free cell, from the top of the first column, or the one where it was dropped or
        pasted. A dragged icon goes to the cell under its middle; an icon that was there gets the cell that the dragged one came from. Several
        that are dragged together keep their places to each other.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/sprintf.H"
#include "Common/Text/Text.h"
#include "Common/FileTools/ViewSettings.h"
#include "Common/Trash/Trash.h"
#include "Desktop.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CELL_WIDTH			88
#define CELL_HEIGHT			84
#define GRID_MARGIN			8
#define ICON_TOP			6		//In the cell.
#define LABEL_TOP			44
#define LABEL_WIDTH			(CELL_WIDTH - 6)
#define DRAG_OPACITY		160
#define HIDDEN_OPACITY		112
#define CHECK_INTERVAL		500		//Milliseconds between looks at Contents.

#define COLOR_ICON_SELECTED	RGB(88, 136, 176)
#define COLOR_LABEL			RGB(255, 255, 255)
#define COLOR_LABEL_SHADOW	RGB(16, 32, 48)
#define COLOR_DROP_CELL		RGB(200, 220, 240)
#define NAME_CONTRAST		64		//How much lighter the name in the corner is than the desktop, or darker on a light one.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

IconView::IconView(Taskbar *pTaskbar)
{
	this->uOpened = 0;
	this->pTaskbar = pTaskbar;
	this->pEntries = NULL;
	this->uCount = 0;
	this->iCurrent = -1;
	this->uSignature = 0;
	this->uChanges = 0;
	this->uTrashChanges = 0;
	this->bTrashEmpty = true;
	this->bPressed = false;
	this->bDropping = false;
	this->iDropX = this->iDropY = 0;
	this->iGrabX = this->iGrabY = 0;
	this->iGrabbed = -1;
	this->bMovesGroup = false;
	this->bClickPending = false;
	this->bClickDeselects = false;
	this->iNewColumn = this->iNewRow = -1;
	this->iPressedEntry = -1;
	this->uSettingsSize = 0;
	memset(&this->SettingsTime, 0, sizeof(this->SettingsTime));
	memset(&this->Chosen, 0, sizeof(this->Chosen));
	this->uPictureSize = 0;
	memset(&this->PictureTime, 0, sizeof(this->PictureTime));
	this->sRendered[0] = '\0';
	this->iRenderedWidth = this->iRenderedHeight = 0;
	this->bRender = true;
	this->SetBackColor(COLOR_DESKTOP);
	this->CheckSettings();
	this->SetTabStop(true);

	this->Files.SetView(this);
	this->Files.AddTo(&this->Menu, FILECOMMANDS_ITEM, true);
	this->Files.AddTo(&this->EmptyMenu, FILECOMMANDS_EMPTY, true);
	this->EmptyMenu.AddSeparator();
	this->EmptyMenu.Add("&Refresh", this, &IconView::OnRefresh)->SetShortcut(KEY_F5, 0);
	this->EmptyMenu.Add("Pre&ferences...", this, &IconView::OnPreferences);
	this->Files.AddTo(&this->TrashMenu, FILECOMMANDS_TRASH, false);
	this->SetAllowDropFiles(true);
	this->ItemDrag.Add(this, &IconView::OnIconDrag);
	this->DragOver.Add(this, &IconView::OnIconOver);
	this->DragDrop.Add(this, &IconView::OnIconDrop);

	this->Checker.SetInterval(CHECK_INTERVAL);
	this->Checker.Tick.Add(this, &IconView::OnCheck);
	this->Checker.Start();
}

IconView::~IconView(void)
{
	DesktopFiles::FreeEntries(this->pEntries);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int IconView::Columns(void)
{
	const int iColumns = (this->Width() - 2 * GRID_MARGIN) / CELL_WIDTH;
	return (iColumns > 0) ? iColumns : 1;
}

int IconView::Rows(void)
{
	const int iRows = (this->Height() - 2 * GRID_MARGIN) / CELL_HEIGHT;
	return (iRows > 0) ? iRows : 1;
}

Rect IconView::CellRect(int iColumn, int iRow)
{
	return Rect(GRID_MARGIN + iColumn * CELL_WIDTH, GRID_MARGIN + iRow * CELL_HEIGHT, CELL_WIDTH, CELL_HEIGHT);
}

int IconView::EntryInCell(int iColumn, int iRow)
{
	for(uint i = 0; i < this->uCount; i++)
	{
		if(this->pEntries[i].iColumn == iColumn && this->pEntries[i].iRow == iRow)
		{
			return (int)i;
		}
	}
	return -1;
}

int IconView::EntryOf(const char *sFile)
{
	for(uint i = 0; i < this->uCount; i++)
	{
		if(strcmpi(this->pEntries[i].sFile, sFile) == 0)
		{
			return (int)i;
		}
	}
	return -1;
}

int IconView::EntryOfPath(const char *sPath)
{
	for(uint i = 0; i < this->uCount; i++)
	{
		if(strcmpi(this->pEntries[i].sPath, sPath) == 0)
		{
			return (int)i;
		}
	}
	return -1;
}

int IconView::EntryAt(int iX, int iY)
{
	if(iX < GRID_MARGIN || iY < GRID_MARGIN)
	{
		return -1;
	}
	const int iColumn = (iX - GRID_MARGIN) / CELL_WIDTH;
	const int iRow = (iY - GRID_MARGIN) / CELL_HEIGHT;
	const int iEntry = this->EntryInCell(iColumn, iRow);
	if(iEntry < 0)
	{
		return -1;
	}
	//The icon and its label, not the empty sides of the cell.
	const Rect rCell = this->CellRect(iColumn, iRow);
	const int iInX = iX - rCell.iX;
	return (iInX >= 4 && iInX < CELL_WIDTH - 4) ? iEntry : -1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Rect IconView::EntryRect(const DesktopEntry *pEntry)
{
	const Rect rCell = this->CellRect(pEntry->iColumn, pEntry->iRow);
	return Rect(rCell.iX + 6, rCell.iY + ICON_TOP, CELL_WIDTH - 12, CELL_HEIGHT - ICON_TOP - 6);
}

bool IconView::IsInGrid(int iColumn, int iRow)
{
	return iColumn >= 0 && iRow >= 0 && iColumn < this->Columns() && iRow < this->Rows();
}

void IconView::SelectOnly(int iEntry)
{
	for(uint i = 0; i < this->uCount; i++)
	{
		this->pEntries[i].bSelected = (int)i == iEntry;
	}
	this->iCurrent = iEntry;
	this->Invalidate();
}

void IconView::SelectBetween(int iFrom, int iTo)
{
	const DesktopEntry *pFrom = &this->pEntries[iFrom];
	const DesktopEntry *pTo = &this->pEntries[iTo];
	const Rect rArea = this->CellRect(pFrom->iColumn, pFrom->iRow).Union(this->CellRect(pTo->iColumn, pTo->iRow));
	for(uint i = 0; i < this->uCount; i++)
	{
		this->pEntries[i].bSelected = !this->EntryRect(&this->pEntries[i]).Intersect(rArea).IsEmpty();
	}
	this->Invalidate();
}

void IconView::SelectAll(void)
{
	for(uint i = 0; i < this->uCount; i++)
	{
		this->pEntries[i].bSelected = true;
	}
	this->Invalidate();
}

uint IconView::SelectedCount(void)
{
	uint uSelected = 0;
	for(uint i = 0; i < this->uCount; i++)
	{
		uSelected += this->pEntries[i].bSelected ? 1 : 0;
	}
	return uSelected;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void IconView::Place(void)
{
	const int iColumns = this->Columns();
	const int iRows = this->Rows();
	for(uint i = 0; i < this->uCount; i++)
	{
		DesktopEntry *pEntry = &this->pEntries[i];
		if(pEntry->iColumn >= 0)
		{
			continue;
		}
		//From the cell where it was dropped, or the first one. The last cell when the screen is full: icons on top of each other are better
		//	than none.
		pEntry->iColumn = iColumns - 1;
		pEntry->iRow = iRows - 1;
		const int iCells = iColumns * iRows;
		const int iFirst = (this->iNewColumn >= 0 && this->iNewColumn < iColumns && this->iNewRow < iRows) ? this->iNewColumn * iRows + this->iNewRow : 0;
		for(int iStep = 0; iStep < iCells; iStep++)
		{
			const int iCell = (iFirst + iStep) % iCells;
			if(this->EntryInCell(iCell / iRows, iCell % iRows) < 0)
			{
				pEntry->iColumn = iCell / iRows;
				pEntry->iRow = iCell % iRows;
				break;
			}
		}
	}
}

void IconView::LoadLayout(void)
{
	char sPath[APPLICATION_MAX_PATH];
	DesktopFiles::Directory(DESKTOP_LAYOUT, sPath);
	DataDocument Layout;
	if(!Layout.Load(sPath))
	{
		return; //Not there yet: every icon gets the first free cell.
	}
	const uint uIcons = Layout.Count("icons");
	for(uint uIcon = 0; uIcon < uIcons; uIcon++)
	{
		char sKey[32];
		snprintf(sKey, sizeof(sKey), "icons[%u].file", uIcon);
		const char *sFile = Layout.GetText(sKey, NULL);
		snprintf(sKey, sizeof(sKey), "icons[%u].column", uIcon);
		const int iColumn = Layout.GetInt(sKey, -1);
		snprintf(sKey, sizeof(sKey), "icons[%u].row", uIcon);
		const int iRow = Layout.GetInt(sKey, -1);
		//A place that is off the screen now, or taken, is given again.
		if(!sFile || iColumn < 0 || iRow < 0 || iColumn >= this->Columns() || iRow >= this->Rows()
			|| this->EntryInCell(iColumn, iRow) >= 0)
		{
			continue;
		}
		for(uint i = 0; i < this->uCount; i++)
		{
			if(this->pEntries[i].iColumn < 0 && strcmpi(this->pEntries[i].sFile, sFile) == 0)
			{
				this->pEntries[i].iColumn = iColumn;
				this->pEntries[i].iRow = iRow;
				break;
			}
		}
	}
}

//A name in double quotes, for YAML.
static void AddQuoted(char *sOut, uint uSize, const char *sText)
{
	uint uAt = strlen(sOut);
	if(uAt + 1 < uSize) sOut[uAt++] = '"';
	for(; *sText && uAt + 3 < uSize; sText++)
	{
		if(*sText == '"' || *sText == '\\')
		{
			sOut[uAt++] = '\\';
		}
		sOut[uAt++] = *sText;
	}
	if(uAt + 1 < uSize) sOut[uAt++] = '"';
	sOut[uAt] = '\0';
}

bool IconView::SaveLayout(void)
{
	char sPath[APPLICATION_MAX_PATH];
	DesktopFiles::Directory(DESKTOP_LAYOUT, sPath);

	const uint uSize = 256 + this->uCount * (FILE_MAX_NAME * 2 + 64);
	char *sText = (char *)malloc(uSize);
	if(!sText)
	{
		return false;
	}
	strcpy(sText, "# Where Desktop displays the icons of Contents: the column and the row of each, from 0.\r\n"
		"# Desktop writes this file when an icon is moved.\r\nicons:\r\n");
	for(uint i = 0; i < this->uCount; i++)
	{
		const DesktopEntry *pEntry = &this->pEntries[i];
		strcat(sText, "  - file: ");
		AddQuoted(sText, uSize, pEntry->sFile);
		const uint uAt = strlen(sText);
		snprintf(sText + uAt, uSize - uAt, "\r\n    column: %d\r\n    row: %d\r\n", pEntry->iColumn, pEntry->iRow);
	}

	FileSystem::DeleteFile(sPath);
	File Output;
	const uint uLength = strlen(sText);
	const bool bSaved = Output.Open(sPath, FILE_WRITE | FILE_CREATE) && Output.Write(sText, uLength) == uLength;
	if(!bSaved)
	{
		printf("Desktop: %s could not be written: %s\n", sPath, FileSystem::LastErrorText());
	}
	free(sText);
	return bSaved;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void IconView::Reload(bool bSave)
{
	//The selection stays on the same files.
	PathList Selected;
	char sCurrent[FILE_MAX_NAME];
	sCurrent[0] = '\0';
	if(this->iCurrent >= 0)
	{
		strcpy(sCurrent, this->pEntries[this->iCurrent].sFile);
	}
	for(uint i = 0; i < this->uCount; i++)
	{
		if(this->pEntries[i].bSelected)
		{
			(void)Selected.Add(this->pEntries[i].sFile);
		}
	}

	DesktopFiles::FreeEntries(this->pEntries);
	char sDirectory[APPLICATION_MAX_PATH];
	DesktopFiles::Directory(DESKTOP_DIRECTORY, sDirectory);
	this->uChanges = FileSystem::GetChanges(sDirectory);	//Before reading: a change meanwhile is seen the next time.
	this->pEntries = DesktopFiles::ReadEntries(sDirectory, ICONS_LARGE, &this->uCount, ViewSettings::ShowExtensions());
	DesktopEntry *pWithTrash = DesktopFiles::AddTrash(this->pEntries, &this->uCount);
	this->pEntries = pWithTrash ? pWithTrash : this->pEntries;
	this->uSignature = DesktopFiles::Signature(DESKTOP_DIRECTORY);
	this->LoadLayout();

	bool bNew = false;
	this->iCurrent = sCurrent[0] ? this->EntryOf(sCurrent) : -1;
	for(uint i = 0; i < this->uCount; i++)
	{
		bNew = bNew || this->pEntries[i].iColumn < 0;
		this->pEntries[i].bSelected = false;
	}
	for(uint uFile = 0; uFile < Selected.Count(); uFile++)
	{
		const int iEntry = this->EntryOf(Selected.Get(uFile));
		if(iEntry >= 0)
		{
			this->pEntries[iEntry].bSelected = true;
		}
	}
	this->Place();
	if(bNew)
	{
		this->iNewColumn = -1;
	}
	if(bNew && bSave)
	{
		this->SaveLayout(); //So they stay where they are when others come or go.
	}
	this->bPressed = false;
	this->Box.End();
	this->bClickPending = false;
	this->iGrabbed = -1;
	this->iPressedEntry = -1;
	this->Invalidate();
}

void IconView::OnPreferences(Component *pSender)
{
	this->pTaskbar->OpenPreferences();
}

//F5: also what is only read again when its file has changed, and the taskbar with its menu.
void IconView::OnRefresh(Component *pSender)
{
	(void)ViewSettings::Check();
	this->uSettingsSize = 0;
	this->CheckSettings();
	this->uTrashChanges = 0;
	this->CheckTrash();
	this->Reload();
	this->pTaskbar->ReadAgain();
}

void IconView::CheckTrash(void)
{
	char sTrash[APPLICATION_MAX_PATH];
	TrashBin::Directory(sTrash);
	const uint uNow = FileSystem::GetChanges(sTrash);
	if(uNow && uNow == this->uTrashChanges)
	{
		return;
	}
	this->uTrashChanges = uNow;
	const bool bEmpty = TrashBin::IsEmpty();
	for(uint i = 0; i < this->uCount; i++)
	{
		DesktopEntry *pEntry = &this->pEntries[i];
		if(pEntry->uKind == ENTRY_TRASH && (bEmpty != this->bTrashEmpty || strcmpi(pEntry->sPath, sTrash) != 0))
		{
			strcpy(pEntry->sPath, sTrash);
			pEntry->pIcon = DesktopFiles::TrashIcon(bEmpty);
			this->Invalidate(this->CellRect(pEntry->iColumn, pEntry->iRow));
		}
	}
	this->bTrashEmpty = bEmpty;
}

//Not while a menu, a dialog or dragging works with the icons.
void IconView::OnCheck(Component *pSender)
{
	this->CheckSettings();
	if(this->bPressed || this->FindForm()->IsBusy())
	{
		return;
	}
	this->CheckTrash();
	char sDirectory[APPLICATION_MAX_PATH];
	this->CurrentDirectory(sDirectory);
	const bool bSettings = ViewSettings::Check();
	const uint uNow = FileSystem::GetChanges(sDirectory);
	if(!bSettings && uNow && uNow == this->uChanges)
	{
		return; //Nothing was written to the disk.
	}
	this->uChanges = uNow;
	if(bSettings || DesktopFiles::Signature(DESKTOP_DIRECTORY) != this->uSignature)
	{
		this->Reload();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The label in up to two lines that fit: broken at a space when it can be.
static uint FirstLineLength(const char *sLabel)
{
	if(Painter::TextWidth(sLabel) <= LABEL_WIDTH)
	{
		return strlen(sLabel);
	}
	char sLine[FILE_MAX_NAME];
	uint uFit = 0;
	uint uSpace = 0;
	for(uint uLength = 1; sLabel[uLength - 1]; uLength++)
	{
		memcpy(sLine, sLabel, uLength);
		sLine[uLength] = '\0';
		if(Painter::TextWidth(sLine) > LABEL_WIDTH)
		{
			break;
		}
		uFit = uLength;
		if(sLabel[uLength] == ' ')
		{
			uSpace = uLength;
		}
	}
	return uSpace ? uSpace : (uFit ? uFit : 1);
}

void IconView::DrawEntry(Painter *pPainter, const DesktopEntry *pEntry, int iX, int iY, bool bSelected, uint uOpacity)
{
	const int iIconX = iX + (CELL_WIDTH - ICONS_LARGE) / 2;
	if(bSelected)
	{
		pPainter->FillRect(iIconX - 4, iY + ICON_TOP - 4, ICONS_LARGE + 8, ICONS_LARGE + 8, COLOR_ICON_SELECTED);
	}
	if(pEntry->pIcon)
	{
		pPainter->DrawImage(Rect(iIconX, iY + ICON_TOP, ICONS_LARGE, ICONS_LARGE), pEntry->pIcon, uOpacity);
	}

	char sFirst[FILE_MAX_NAME];
	const uint uFirst = FirstLineLength(pEntry->sLabel);
	memcpy(sFirst, pEntry->sLabel, uFirst);
	sFirst[uFirst] = '\0';
	const char *sRest = pEntry->sLabel + uFirst;
	while(*sRest == ' ')
	{
		sRest++;
	}
	const char *sLines[2] = { sFirst, sRest };
	for(int iLine = 0; iLine < 2 && sLines[iLine][0]; iLine++)
	{
		int iWidth = Painter::TextWidth(sLines[iLine]);
		iWidth = (iWidth > LABEL_WIDTH) ? LABEL_WIDTH : iWidth;
		const int iTextX = iX + (CELL_WIDTH - iWidth) / 2;
		const int iTextY = iY + LABEL_TOP + iLine * Painter::LineHeight();
		if(bSelected)
		{
			pPainter->FillRect(iTextX - 2, iTextY, iWidth + 4, Painter::LineHeight(), COLOR_SELECT);
		}
		else
		{
			pPainter->DrawTextFit(iTextX + 1, iTextY + 1, sLines[iLine], COLOR_LABEL_SHADOW, LABEL_WIDTH);
		}
		pPainter->DrawTextFit(iTextX, iTextY, sLines[iLine], COLOR_LABEL, LABEL_WIDTH);
	}
}

//The color of the name in the corner.
static uint NameColor(uint uBack)
{
	const bool bLight = ((uBack >> 16) & 0xFF) + ((uBack >> 8) & 0xFF) + (uBack & 0xFF) > 3 * 160;
	uint uColor = 0;
	for(int iShift = 0; iShift <= 16; iShift += 8)
	{
		int iPart = (int)((uBack >> iShift) & 0xFF) + (bLight ? -NAME_CONTRAST : NAME_CONTRAST);
		iPart = (iPart < 0) ? 0 : (iPart > 255) ? 255 : iPart;
		uColor |= (uint)iPart << iShift;
	}
	return uColor;
}

void IconView::CheckSettings(void)
{
	char sPath[APPLICATION_MAX_PATH];
	SYSFILEINFO Info;
	DesktopFiles::Directory(DESKTOP_SETTINGS, sPath);
	if(!FileSystem::GetFileInfo(sPath, &Info))
	{
		memset(&Info, 0, sizeof(Info));
	}
	if(Info.uSize != this->uSettingsSize || memcmp(&Info.Modified, &this->SettingsTime, sizeof(this->SettingsTime)) != 0)
	{
		this->uSettingsSize = Info.uSize;
		this->SettingsTime = Info.Modified;
		this->SetBackColor(DesktopSettings::Color());
		Wallpaper::Load(&this->Chosen);
		this->bRender = true;
		this->Invalidate();
	}
	//The file of the picture itself can be saved again.
	if(!this->Chosen.sPath[0] || !FileSystem::GetFileInfo(this->Chosen.sPath, &Info))
	{
		memset(&Info, 0, sizeof(Info));
	}
	if(Info.uSize != this->uPictureSize || memcmp(&Info.Modified, &this->PictureTime, sizeof(this->PictureTime)) != 0)
	{
		this->uPictureSize = Info.uSize;
		this->PictureTime = Info.Modified;
		this->bRender = true;
		this->Invalidate();
	}
}

//The color, and the wallpaper over it. The wallpaper is made once for the size of the desktop, and the picture is not kept. The other
//	settings are in the same file, so it is only made again when what it is made from has changed.
void IconView::DrawBackground(Painter *pPainter)
{
	if(this->bRender || (this->Chosen.sPath[0] && (this->iRenderedWidth != this->iWidth || this->iRenderedHeight != this->iHeight)))
	{
		char sFrom[APPLICATION_MAX_PATH + 96];
		snprintf(sFrom, sizeof(sFrom), "%s|%u|%u|%u|%dx%d|%u|%u:%u:%u", this->Chosen.sPath, this->Chosen.uMode, this->Chosen.uOpacity,
			this->BackColor(), this->iWidth, this->iHeight, (uint)this->uPictureSize, (uint)this->PictureTime.uDay,
			(uint)(this->PictureTime.uHour * 60 + this->PictureTime.uMinute), (uint)this->PictureTime.uSecond);
		if(strcmp(sFrom, this->sRendered) != 0)
		{
			strcpy(this->sRendered, sFrom);
			if(!Wallpaper::Render(&this->Screen, this->iWidth, this->iHeight, &this->Chosen, this->BackColor(), this->iWidth)
				&& this->Chosen.sPath[0])
			{
				printf("Desktop: the wallpaper %s could not be read.\n", this->Chosen.sPath);
			}
		}
		this->iRenderedWidth = this->iWidth;
		this->iRenderedHeight = this->iHeight;
		this->bRender = false;
	}
	if(this->Screen.IsEmpty())
	{
		pPainter->FillRect(0, 0, this->iWidth, this->iHeight, this->BackColor());
	}
	else{
		pPainter->DrawPixels(Rect(0, 0, this->Screen.Width(), this->Screen.Height()), this->Screen.Pixels(), this->Screen.Width(),
			this->Screen.Height());
	}
}

void IconView::OnPaint(Painter *pPainter)
{
	this->DrawBackground(pPainter);
	//const char *sName = "TightOS Desktop";
	//pPainter->DrawText(this->iWidth - Painter::TextWidth(sName) - 12, this->iHeight - Painter::LineHeight() - 8, sName,
	//	NameColor(this->BackColor()));

	const bool bOwn = this->IsOwnDrag() && this->iGrabbed >= 0;
	const bool bDrop = this->bDropping && this->DropShown();
	int iColumn, iRow;
	this->DropCell(this->iDropX, this->iDropY, &iColumn, &iRow);
	char sDirectory[APPLICATION_MAX_PATH];
	const int iInto = (bDrop && this->DropDirectory(sDirectory)) ? this->EntryAt(this->iDropX, this->iDropY) : -1;
	for(uint i = 0; i < this->uCount; i++)
	{
		const DesktopEntry *pEntry = &this->pEntries[i];
		const Rect rCell = this->CellRect(pEntry->iColumn, pEntry->iRow);
		const bool bDragged = bOwn && pEntry->bSelected;
		this->DrawEntry(pPainter, pEntry, rCell.iX, rCell.iY, (int)i == iInto || (pEntry->bSelected && !bDragged), bDragged ? 96 : pEntry->bHidden ? HIDDEN_OPACITY : 255);
	}
	if(bDrop && iInto < 0 && !bOwn)
	{
		const Rect rTarget = this->CellRect(iColumn, iRow);
		pPainter->DrawRect(rTarget.iX + 2, rTarget.iY + 2, CELL_WIDTH - 4, CELL_HEIGHT - 4, COLOR_DROP_CELL);
	}
	if(this->bDropping && bOwn)
	{
		//The icons themselves, under the mouse, and where they go.
		const DesktopEntry *pGrabbed = &this->pEntries[this->iGrabbed];
		const Rect rFrom = this->CellRect(pGrabbed->iColumn, pGrabbed->iRow);
		for(uint i = 0; i < this->uCount; i++)
		{
			const DesktopEntry *pEntry = &this->pEntries[i];
			const int iToColumn = pEntry->iColumn + iColumn - pGrabbed->iColumn;
			const int iToRow = pEntry->iRow + iRow - pGrabbed->iRow;
			if(pEntry->bSelected && bDrop && iInto < 0 && this->IsInGrid(iToColumn, iToRow))
			{
				const Rect rTarget = this->CellRect(iToColumn, iToRow);
				pPainter->DrawRect(rTarget.iX + 2, rTarget.iY + 2, CELL_WIDTH - 4, CELL_HEIGHT - 4, COLOR_DROP_CELL);
			}
		}
		for(uint i = 0; i < this->uCount; i++)
		{
			const DesktopEntry *pEntry = &this->pEntries[i];
			const Rect rCell = this->CellRect(pEntry->iColumn, pEntry->iRow);
			if(pEntry->bSelected)
			{
				this->DrawEntry(pPainter, pEntry, rCell.iX - rFrom.iX + this->iDropX - this->iGrabX, rCell.iY - rFrom.iY + this->iDropY - this->iGrabY, false,
					DRAG_OPACITY);
			}
		}
	}
	this->Box.Paint(pPainter);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void IconView::OnMouseDown(const MOUSEEVENT *pMouse)
{
	this->Focus();
	if(this->bPressed || !(pMouse->uChanged & (MOUSEBUTTON_LEFT | MOUSEBUTTON_RIGHT)))
	{
		return;
	}
	const bool bLeft = (pMouse->uChanged & MOUSEBUTTON_LEFT) != 0;
	const bool bCtrl = (pMouse->uModifiers & KEYMOD_CTRL) != 0;
	const bool bShift = (pMouse->uModifiers & KEYMOD_SHIFT) != 0;
	const int iEntry = this->EntryAt(pMouse->iX, pMouse->iY);
	this->bClickPending = false;
	if(iEntry < 0)
	{
		if(!bCtrl && !bShift)
		{
			this->SelectOnly(-1);
		}
		if(bLeft)
		{
			for(uint i = 0; i < this->uCount; i++)
			{
				this->pEntries[i].bBefore = this->pEntries[i].bSelected;
			}
			this->Box.Press(pMouse->iX, pMouse->iY, bCtrl || bShift);
		}
	}
	else if(bLeft && bShift && this->iCurrent >= 0)
	{
		this->SelectBetween(this->iCurrent, iEntry);	//The first one stays the current one, for another Shift+click.
	}
	else if(this->pEntries[iEntry].bSelected)
	{
		//All of them stay selected, so that they can be dragged.
		this->iCurrent = iEntry;
		this->bClickPending = bLeft;
		this->bClickDeselects = bCtrl;
	}
	else if(bLeft && bCtrl)
	{
		this->pEntries[iEntry].bSelected = true;
		this->iCurrent = iEntry;
		this->Invalidate();
	}
	else{
		this->SelectOnly(iEntry);
	}
	this->bPressed = true;
	this->bItemPressed = (iEntry >= 0);
	this->iGrabbed = iEntry;
	this->iPressedEntry = (bLeft && !bCtrl && !bShift) ? iEntry : -1;
	this->iNewColumn = -1;
	if(iEntry >= 0)
	{
		const Rect rCell = this->CellRect(this->pEntries[iEntry].iColumn, this->pEntries[iEntry].iRow);
		this->iGrabX = pMouse->iX - rCell.iX;
		this->iGrabY = pMouse->iY - rCell.iY;
	}
	else if(pMouse->uChanged & MOUSEBUTTON_RIGHT)
	{
		this->DropCell(pMouse->iX, pMouse->iY, &this->iNewColumn, &this->iNewRow); //What its menu makes goes there.
	}
}

void IconView::OnMouseMove(const MOUSEEVENT *pMouse)
{
	const Rect rBefore = this->Box.Area();
	if(!this->Box.IsPressed() || !this->Box.Move(pMouse->iX, pMouse->iY))
	{
		return;
	}
	for(uint i = 0; i < this->uCount; i++)
	{
		DesktopEntry *pEntry = &this->pEntries[i];
		pEntry->bSelected = this->Box.Selects(this->EntryRect(pEntry), pEntry->bBefore);
		this->iCurrent = (pEntry->bSelected && (this->iCurrent < 0 || !this->pEntries[this->iCurrent].bSelected)) ? (int)i : this->iCurrent;
	}
	//An icon that the box touches is drawn again as a whole.
	const Rect rChanged = this->Box.Area().Union(rBefore);
	this->Invalidate(Rect(rChanged.iX - CELL_WIDTH, rChanged.iY - CELL_HEIGHT, rChanged.iWidth + 2 * CELL_WIDTH, rChanged.iHeight + 2 * CELL_HEIGHT));
}

void IconView::OnMouseUp(const MOUSEEVENT *pMouse)
{
	this->bPressed = false;
	if(this->Box.IsBox())
	{
		this->Invalidate();
	}
	this->Box.End();
	//bItemPressed is cleared when the icon is dragged.
	if(this->bClickPending && this->bItemPressed && this->iCurrent >= 0)
	{
		if(this->bClickDeselects)
		{
			this->pEntries[this->iCurrent].bSelected = false;
			this->Invalidate();
		}
		else{
			this->SelectOnly(this->iCurrent);
		}
	}
	this->bClickPending = false;
	//One click opens, if the user wants that. The second click of a double click does not open it again.
	if(ViewSettings::Get(VIEW_SINGLE_CLICK) && (pMouse->uChanged & MOUSEBUTTON_LEFT) && this->bItemPressed && this->iPressedEntry >= 0
		&& this->iPressedEntry == this->iCurrent && GetTickCount() - this->uOpened >= Application::Prefs()->DoubleClickTime())
	{
		this->bItemPressed = false;
		this->uOpened = GetTickCount();
		this->OpenSelected();
	}
}

ContextMenu *IconView::ClickMenu(void)
{
	for(uint i = 0; i < this->uCount; i++)
	{
		if(this->pEntries[i].bSelected && this->pEntries[i].uKind == ENTRY_TRASH)
		{
			return &this->TrashMenu;
		}
	}
	return this->SelectedCount() ? &this->Menu : &this->EmptyMenu;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Drag and drop:

bool IconView::IsOwnDrag(void)
{
	Form *pForm = this->FindForm();
	return pForm && pForm->DragSource() == this;
}

void IconView::DropCell(int iX, int iY, int *pColumn, int *pRow)
{
	//The cell under the middle of the icon, or under the mouse for something that comes from another form.
	if(this->IsOwnDrag())
	{
		iX += CELL_WIDTH / 2 - this->iGrabX;
		iY += CELL_HEIGHT / 2 - this->iGrabY;
	}
	const int iColumn = (iX < GRID_MARGIN) ? 0 : (iX - GRID_MARGIN) / CELL_WIDTH;
	const int iRow = (iY < GRID_MARGIN) ? 0 : (iY - GRID_MARGIN) / CELL_HEIGHT;
	*pColumn = (iColumn >= this->Columns()) ? this->Columns() - 1 : iColumn;
	*pRow = (iRow >= this->Rows()) ? this->Rows() - 1 : iRow;
}

bool IconView::DropDirectory(char *sOut)
{
	const int iEntry = this->EntryAt(this->iDropX, this->iDropY);
	const uint uKind = (iEntry >= 0) ? this->pEntries[iEntry].uKind : ENTRY_FILE;
	if((uKind == ENTRY_DIRECTORY || uKind == ENTRY_TRASH) && !(this->IsOwnDrag() && this->pEntries[iEntry].bSelected))
	{
		strcpy(sOut, this->pEntries[iEntry].sPath);
		return true;
	}
	this->CurrentDirectory(sOut);
	return false;
}

void IconView::OnIconDrag(Component *pSender)
{
	this->iPressedEntry = -1; //A drag is not the first click of a double click.
	this->Files.Drag(this);
	this->Invalidate();
}

void IconView::OnDragOver(int iX, int iY)
{
	this->bDropping = true;
	this->iDropX = iX;
	this->iDropY = iY;
}

void IconView::OnDragLeave(void)
{
	this->bDropping = false;
}

void IconView::OnIconOver(Component *pSender)
{
	char sDirectory[APPLICATION_MAX_PATH];
	const bool bInto = this->DropDirectory(sDirectory);
	this->Files.DragOver(this, sDirectory, !bInto ? "the desktop" : TrashBin::IsTrash(sDirectory) ? "the Trash Bin" : FilePaths::NameOf(sDirectory));
}

void IconView::OnIconDrop(Component *pSender)
{
	char sDirectory[APPLICATION_MAX_PATH];
	Form *pForm = this->FindForm();
	this->iDropX = pForm->DragX();
	this->iDropY = pForm->DragY();
	this->iNewColumn = -1;
	this->bMovesGroup = this->IsOwnDrag();
	if(!this->DropDirectory(sDirectory))
	{
		this->DropCell(this->iDropX, this->iDropY, &this->iNewColumn, &this->iNewRow);
	}
	this->Files.Drop(this, sDirectory);
}

//To the cell where they were dropped. Icons of the desktop move together: each as far as the one under the mouse, and icons that were there get the
//	places that they came from. Others go to that cell and the next free ones.
void IconView::Arrange(const char *const *sPaths, uint uPaths)
{
	const bool bGroup = this->bMovesGroup && this->iGrabbed >= 0 && this->iGrabbed < (int)this->uCount;
	const int iMoveColumns = bGroup ? this->iNewColumn - this->pEntries[this->iGrabbed].iColumn : 0;
	const int iMoveRows = bGroup ? this->iNewRow - this->pEntries[this->iGrabbed].iRow : 0;
	int *pCells = (this->iNewColumn >= 0 && this->uCount) ? (int *)malloc(this->uCount * 2 * sizeof(int)) : NULL;
	if(!pCells)
	{
		return;
	}
	//Where each of them was. The ones that stay have -1.
	for(uint i = 0; i < this->uCount; i++)
	{
		pCells[2 * i] = -1;
	}
	for(uint uPath = 0; uPath < uPaths; uPath++)
	{
		const int iEntry = this->EntryOfPath(sPaths[uPath]);
		if(iEntry >= 0 && this->pEntries[iEntry].iColumn >= 0)
		{
			pCells[2 * iEntry] = this->pEntries[iEntry].iColumn;
			pCells[2 * iEntry + 1] = this->pEntries[iEntry].iRow;
			this->pEntries[iEntry].iColumn = -1;
		}
	}
	for(uint i = 0; i < this->uCount && bGroup; i++)
	{
		const int iColumn = pCells[2 * i] + iMoveColumns;
		const int iRow = pCells[2 * i + 1] + iMoveRows;
		if(pCells[2 * i] < 0 || !this->IsInGrid(iColumn, iRow))
		{
			continue;	//Off the screen: Place() finds another cell.
		}
		const int iOther = this->EntryInCell(iColumn, iRow);
		this->pEntries[i].iColumn = iColumn;
		this->pEntries[i].iRow = iRow;
		if(iOther >= 0)
		{
			this->pEntries[iOther].iColumn = -1;
		}
	}
	//The ones that were in the way: to a place that is free now.
	for(uint i = 0; i < this->uCount && bGroup; i++)
	{
		for(uint uFrom = 0; uFrom < this->uCount && pCells[2 * i] < 0 && this->pEntries[i].iColumn < 0; uFrom++)
		{
			if(pCells[2 * uFrom] >= 0 && this->EntryInCell(pCells[2 * uFrom], pCells[2 * uFrom + 1]) < 0)
			{
				this->pEntries[i].iColumn = pCells[2 * uFrom];
				this->pEntries[i].iRow = pCells[2 * uFrom + 1];
			}
		}
	}
	free(pCells);
	this->Place();
	this->iNewColumn = -1;
	this->SaveLayout();
	this->Invalidate();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//For FileCommands:

void IconView::SelectedFiles(PathList *pOut)
{
	for(uint i = 0; i < this->uCount; i++)
	{
		if(this->pEntries[i].bSelected)
		{
			(void)pOut->Add(this->pEntries[i].sPath);
		}
	}
}

void IconView::CurrentDirectory(char *sOut)
{
	DesktopFiles::Directory(DESKTOP_DIRECTORY, sOut);
}

void IconView::OpenSelected(void)
{
	for(uint i = 0; i < this->uCount; i++)
	{
		if(this->pEntries[i].bSelected)
		{
			DesktopFiles::Open(&this->pEntries[i], this->FindForm(), this->pTaskbar);
		}
	}
}

void IconView::ProcessStarted(uint uId)
{
	this->pTaskbar->Started(uId);
}

//An icon with another name stays where it is.
void IconView::FileMoved(const char *sFrom, const char *sTo)
{
	char sDirectory[APPLICATION_MAX_PATH];
	char sParent[APPLICATION_MAX_PATH];
	this->CurrentDirectory(sDirectory);
	FilePaths::ParentOf(sFrom, sParent);
	const int iEntry = (sTo && strcmpi(sParent, sDirectory) == 0) ? this->EntryOf(FilePaths::NameOf(sFrom)) : -1;
	if(iEntry < 0)
	{
		return;
	}
	FilePaths::ParentOf(sTo, sParent);
	if(strcmpi(sParent, sDirectory) == 0)
	{
		strcpy(this->pEntries[iEntry].sFile, FilePaths::NameOf(sTo));
		this->SaveLayout();
	}
}

void IconView::FilesChanged(const char *sSelect)
{
	this->Reload();
	const int iEntry = sSelect ? this->EntryOf(sSelect) : -1;
	if(iEntry >= 0)
	{
		this->SelectOnly(iEntry);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void IconView::OnDoubleClick(void)
{
	const int iEntry = this->iPressedEntry;
	this->iPressedEntry = -1;
	if(iEntry >= 0 && iEntry == this->iCurrent && !ViewSettings::Get(VIEW_SINGLE_CLICK))
	{
		this->OpenSelected();
	}
	Control::OnDoubleClick();
}

bool IconView::OnKeyDown(const KEYPRESS *pKey)
{
	const uint uModifiers = pKey->uModifiers & (KEYMOD_CTRL | KEYMOD_ALT | KEYMOD_SHIFT);
	if(pKey->uKey == KEY_RETURN && !uModifiers)
	{
		this->OpenSelected();
		return true;
	}
	if(pKey->uKey == KEY_A && uModifiers == KEYMOD_CTRL)
	{
		this->SelectAll();
		return true;
	}
	return this->Menu.HandleShortcut(pKey) || this->EmptyMenu.HandleShortcut(pKey);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Background::Background(Taskbar *pTaskbar)
	: View(pTaskbar)
{
	this->SetText("Desktop");
	this->SetBorderStyle(FORMBORDER_NONE);
	this->SetLayer(FORM_BOTTOM);
	this->SetShowInTaskbar(false);
	this->SetCanClose(false);
	this->SetMinimumSize(1, 1);
	this->Add(&this->View);
}

void Background::OnPaint(Painter *pPainter)
{
	pPainter->FillRect(0, 0, this->iWidth, this->iHeight, this->View.BackColor());
}

void Background::OnResize(void)
{
	Form::OnResize();
	const Rect rClient = this->ClientRect();
	this->View.SetBounds(0, 0, rClient.iWidth, rClient.iHeight);
}

//The icons that are off the screen now get another place. Layout.yaml keeps the old one, for when the larger size comes back.
void Background::OnScreenSize(void)
{
	const Rect rWork = Application::WorkArea();
	this->SetBounds(rWork.iX, rWork.iY, rWork.iWidth, rWork.iHeight);
	this->View.Reload(false);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
