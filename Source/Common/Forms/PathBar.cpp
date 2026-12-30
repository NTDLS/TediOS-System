////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_PATHBAR_CPP_
#define _FORMS_PATHBAR_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of PathBar.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"
#include "../Application/API.h"
#include "Application.h"
#include "Form.h"
#include "FormDescription.h"
#include "PathBar.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PART_PADDING		6		//Left and right of a directory.
#define ARROW_SPACE			11		//Between two directories.
#define TYPE_SPACE			30		//At the right, to click for typing.
#define MORE_TEXT			"<<"
#define LIST_ROWS			8		//That the list displays at once,
#define LIST_MAX			100		//and that it has.
#define READ_BATCH			8

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

PathBarEdit::PathBarEdit(PathBar *pBar)
{
	this->pBar = pBar;
}

bool PathBarEdit::OnKeyDown(const KEYPRESS *pKey)
{
	return this->pBar->HandleKey(pKey) || TextBox::OnKeyDown(pKey);
}

void PathBarEdit::OnLostFocus(void)
{
	TextBox::OnLostFocus();
	this->pBar->LostFocus();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

PathBar::PathBar(void) : Editor(this)
{
	this->sPath[0] = '\0';
	this->sTarget[0] = '\0';
	this->iParts = 0;
	this->iFirst = 0;
	this->iHot = -1;
	this->bEditing = false;
	this->bSetting = false;
	this->bShowHidden = false;
	this->iRecent = 0;
	this->iWidth = 300;
	this->iHeight = 24;

	this->Editor.SetMaxLength(PATHBAR_MAX_PATH - 1);
	this->Editor.SetVisible(false);
	this->Editor.SetBounds(0, 0, this->iWidth, this->iHeight);
	this->Editor.TextChanged.Add(this, &PathBar::OnTyped);
	this->Add(&this->Editor);
	this->List.SetTabStop(false);	//The keys stay in the text box.
	this->List.Click.Add(this, &PathBar::OnListClick);
}

PathBar::~PathBar(void)
{
	this->HideList();
	for(int i = 0; i < this->iRecent; i++)
	{
		free(this->pRecent[i]);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The path:

void PathBar::SetPath(const char *sPath)
{
	snprintf(this->sPath, sizeof(this->sPath), "%s", sPath);
	this->iParts = 0;
	this->iHot = -1;
	//"C:" is the first one, of "C:\" too.
	for(int iAt = 0; this->sPath[iAt] && this->iParts < PATHBAR_MAX_PARTS;)
	{
		while(this->sPath[iAt] && this->sPath[iAt] != '\\')
		{
			iAt++;
		}
		this->PartEnd[this->iParts++] = iAt;
		while(this->sPath[iAt] == '\\')
		{
			iAt++;
		}
	}
	this->Invalidate();
}

void PathBar::PartLabel(int iPart, char *sOut)
{
	int iStart = iPart ? this->PartEnd[iPart - 1] : 0;
	while(this->sPath[iStart] == '\\')
	{
		iStart++;
	}
	const int iLength = this->PartEnd[iPart] - iStart;
	memcpy(sOut, this->sPath + iStart, iLength);
	sOut[iLength] = '\0';
}

//The disk keeps its '\': "C:" would be the current directory of it.
void PathBar::PartPath(int iPart, char *sOut)
{
	const int iLength = this->PartEnd[iPart];
	memcpy(sOut, this->sPath, iLength);
	sOut[iLength] = '\0';
	if(iPart == 0)
	{
		strcat(sOut, "\\");
	}
}

//The last directories that fit, and "<<" for those before them.
void PathBar::Arrange(void)
{
	char sLabel[PATHBAR_MAX_PATH];
	int iTotal = 0;
	for(int i = 0; i < this->iParts; i++)
	{
		this->PartLabel(i, sLabel);
		this->PartWidth[i] = Painter::TextWidth(sLabel) + 2 * PART_PADDING;
		iTotal += this->PartWidth[i] + ARROW_SPACE;
	}
	const int iRoom = this->iWidth - TYPE_SPACE - 2;
	const int iMore = Painter::TextWidth(MORE_TEXT) + 2 * PART_PADDING;
	this->iFirst = 0;
	while(this->iFirst < this->iParts - 1 && iTotal + (this->iFirst ? iMore : 0) > iRoom)
	{
		iTotal -= this->PartWidth[this->iFirst] + ARROW_SPACE;
		this->iFirst++;
	}
	int iLeft = 2 + (this->iFirst ? iMore : 0);
	for(int i = this->iFirst; i < this->iParts; i++)
	{
		//The last one is cut off when even it alone does not fit.
		const int iMost = iRoom - iLeft - ARROW_SPACE;
		this->PartWidth[i] = (this->PartWidth[i] > iMost && iMost > 0) ? iMost : this->PartWidth[i];
		this->PartLeft[i] = iLeft;
		iLeft += this->PartWidth[i] + ARROW_SPACE;
	}
}

int PathBar::PartAt(int iX)
{
	this->Arrange();
	if(this->iFirst && iX >= 2 && iX < this->PartLeft[this->iFirst])
	{
		return -2;
	}
	for(int i = this->iFirst; i < this->iParts; i++)
	{
		if(iX >= this->PartLeft[i] && iX < this->PartLeft[i] + this->PartWidth[i])
		{
			return i;
		}
	}
	return -1;
}

void PathBar::OnPaint(Painter *pPainter)
{
	pPainter->FillRect(0, 0, this->iWidth, this->iHeight, COLOR_CONTENT);
	pPainter->DrawRect(0, 0, this->iWidth, this->iHeight, COLOR_BORDER);
	if(this->bEditing)
	{
		return;	//The text box covers it.
	}
	this->Arrange();
	const int iY = (this->iHeight - Painter::LineHeight()) / 2;
	if(this->iFirst)
	{
		const int iWidth = this->PartLeft[this->iFirst] - 2;
		if(this->iHot == -2)
		{
			pPainter->DrawRect(2, 2, iWidth, this->iHeight - 4, COLOR_SELECT);
		}
		pPainter->DrawText(2 + PART_PADDING, iY, MORE_TEXT, COLOR_TEXT);
	}
	for(int i = this->iFirst; i < this->iParts; i++)
	{
		const int iLeft = this->PartLeft[i];
		if(this->iHot == i)
		{
			pPainter->DrawRect(iLeft, 2, this->PartWidth[i], this->iHeight - 4, COLOR_SELECT);
		}
		char sLabel[PATHBAR_MAX_PATH];
		this->PartLabel(i, sLabel);
		pPainter->DrawTextFit(iLeft + PART_PADDING, iY, sLabel, COLOR_TEXT, this->PartWidth[i] - PART_PADDING);
		//A small arrow to the right, to the directory in it.
		if(i < this->iParts - 1)
		{
			const int iArrow = iLeft + this->PartWidth[i] + ARROW_SPACE / 2 - 2;
			for(int iColumn = 0; iColumn < 4; iColumn++)
			{
				pPainter->FillRect(iArrow + iColumn, this->iHeight / 2 - 3 + iColumn, 1, 7 - 2 * iColumn, COLOR_GRAY_TEXT);
			}
		}
	}
}

void PathBar::SetHot(int iPart)
{
	if(iPart != this->iHot)
	{
		this->iHot = iPart;
		this->Invalidate();
	}
}

void PathBar::OnMouseMove(const MOUSEEVENT *pMouse)
{
	this->SetHot(this->bEditing ? -1 : this->PartAt(pMouse->iX));
	Control::OnMouseMove(pMouse);
}

void PathBar::OnMouseLeave(void)
{
	this->SetHot(-1);
	Control::OnMouseLeave();
}

void PathBar::Choose(const char *sPath)
{
	snprintf(this->sTarget, sizeof(this->sTarget), "%s", sPath);
	this->Chosen.Raise(this);
}

void PathBar::OnMouseDown(const MOUSEEVENT *pMouse)
{
	Control::OnMouseDown(pMouse);
	if(this->bEditing || !(pMouse->uChanged & pMouse->uButtons & MOUSEBUTTON_LEFT))
	{
		return;
	}
	const int iPart = this->PartAt(pMouse->iX);
	if(iPart >= 0)
	{
		char sPath[PATHBAR_MAX_PATH];
		this->PartPath(iPart, sPath);
		this->Choose(sPath);
	}
	else if(iPart == -2)
	{
		if(this->Hidden.WasJustClosed())
		{
			return;
		}
		//The nearest one first. A '&' is doubled, so that it is not taken for the letter of the item.
		this->Hidden.Clear();
		for(int i = this->iFirst - 1; i >= 0; i--)
		{
			char sLabel[PATHBAR_MAX_PATH];
			char sItem[2 * PATHBAR_MAX_PATH];
			this->PartLabel(i, sLabel);
			int iTo = 0;
			for(int iFrom = 0; sLabel[iFrom]; iFrom++)
			{
				sItem[iTo++] = sLabel[iFrom];
				if(sLabel[iFrom] == '&')
				{
					sItem[iTo++] = '&';
				}
			}
			sItem[iTo] = '\0';
			MenuItem *pItem = this->Hidden.Add(sItem, this, &PathBar::OnMenu);
			pItem->SetTag((void *)(size_t)i);
		}
		this->Hidden.Show(this, 2, this->iHeight);
	}
	else{
		this->Edit();
	}
}

void PathBar::OnMenu(Component *pSender)
{
	char sPath[PATHBAR_MAX_PATH];
	this->PartPath((int)(size_t)((MenuItem *)pSender)->Tag(), sPath);
	this->Choose(sPath);
}

void PathBar::OnResize(void)
{
	this->Editor.SetBounds(0, 0, this->iWidth, this->iHeight);
	this->HideList();
	Control::OnResize();
}

void PathBar::OnFontChanged(void)
{
	this->Invalidate();
	Control::OnFontChanged();
}

void PathBar::OnDescribe(FormDescription *pOut)
{
	Control::OnDescribe(pOut);
	if(this->bEditing)
	{
		return;
	}
	this->Arrange();
	for(int i = this->iFirst; i < this->iParts; i++)
	{
		char sLabel[PATHBAR_MAX_PATH];
		this->PartLabel(i, sLabel);
		pOut->AddPart(Rect(this->PartLeft[i], 0, this->PartWidth[i], this->iHeight), sLabel);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Typing:

void PathBar::Edit(void)
{
	if(!this->bEditing)
	{
		this->bEditing = true;
		this->iHot = -1;
		this->bSetting = true;
		this->Editor.SetText(this->sPath);
		this->bSetting = false;
		this->Editor.SetVisible(true);
		this->Invalidate();
	}
	(void)this->Editor.Focus();
	this->Editor.SelectAll();
}

void PathBar::EndEdit(void)
{
	if(!this->bEditing)
	{
		return;
	}
	this->bEditing = false;
	this->HideList();
	this->Editor.SetVisible(false);
	this->Invalidate();
}

void PathBar::LostFocus(void)
{
	//A click in the list leaves the focus in the text box.
	this->EndEdit();
}

void PathBar::OnTyped(Component *pSender)
{
	if(this->bEditing && !this->bSetting)
	{
		this->ShowList();
	}
}

bool PathBar::ListShown(void)
{
	return this->List.Parent() != NULL;
}

void PathBar::HideList(void)
{
	Control *pParent = this->List.Parent();
	if(pParent)
	{
		pParent->Remove(&this->List);
		pParent->Invalidate();
	}
}

//Once, also when it is a recent one and a directory that is there.
void PathBar::Suggest(const char *sPath)
{
	if(this->List.Count() < LIST_MAX && this->List.IndexOf(sPath) < 0)
	{
		(void)this->List.Add(sPath);
	}
}

//The directories that start like the last part of sTyped. A drive of a Remote Desktop client can take long to answer: those are not read.
void PathBar::ListDirectories(const char *sTyped)
{
	char sFull[PATHBAR_MAX_PATH];
	const bool bDisk = sTyped[0] && sTyped[1] == ':';
	const int iPathLength = strlen(this->sPath);
	const char *sBetween = (iPathLength && this->sPath[iPathLength - 1] != '\\') ? "\\" : "";
	if(bDisk)
	{
		snprintf(sFull, sizeof(sFull), "%s", sTyped);
	}
	else if(sTyped[0] == '\\' && this->sPath[0])
	{
		snprintf(sFull, sizeof(sFull), "%c:%s", this->sPath[0], sTyped);
	}
	else{
		snprintf(sFull, sizeof(sFull), "%s%s%s", this->sPath, sBetween, sTyped);
	}
	const int iSlash = LastIndexOf(sFull, '\\');
	if(iSlash < 0)
	{
		return;
	}
	const char *sStart = sFull + iSlash + 1;
	const uint uStartLength = strlen(sStart);

	SYSDISKINFO Disks[16];
	uint uDisks = FileSystem::ListDisks(Disks, 16);
	uDisks = (uDisks > 16) ? 16 : uDisks;
	uint uDisk = 0;
	while(uDisk < uDisks && Disks[uDisk].cLetter != ToUpper(sFull[0]))
	{
		uDisk++;
	}
	if(uDisk >= uDisks || Disks[uDisk].uType == DISKTYPE_SERVED)
	{
		return;
	}

	char sDirectory[PATHBAR_MAX_PATH];
	const int iLength = (iSlash <= 2) ? iSlash + 1 : iSlash;	//"C:\", but "C:\Files".
	memcpy(sDirectory, sFull, iLength);
	sDirectory[iLength] = '\0';

	//In the order of their names.
	char *pNames[LIST_MAX];
	int iNames = 0;
	SYSFILEINFO Batch[READ_BATCH];
	uint uPosition = 0;
	uint uCount;
	while((uCount = FileSystem::ReadDirectory(sDirectory, &uPosition, Batch, READ_BATCH)) != 0 && uCount != FILE_ERROR)
	{
		for(uint i = 0; i < uCount; i++)
		{
			if(!(Batch[i].uAttributes & FILEATTRIB_DIRECTORY) || ((Batch[i].uAttributes & FILEATTRIB_HIDDEN) && !this->bShowHidden)
				|| strnicmp(Batch[i].sName, sStart, uStartLength) != 0 || iNames >= LIST_MAX)
			{
				continue;
			}
			char *sName = (char *)malloc(strlen(Batch[i].sName) + 1);
			if(!sName)
			{
				continue;
			}
			strcpy(sName, Batch[i].sName);
			int iAt = iNames++;
			while(iAt > 0 && strcmpi(pNames[iAt - 1], sName) > 0)
			{
				pNames[iAt] = pNames[iAt - 1];
				iAt--;
			}
			pNames[iAt] = sName;
		}
	}
	for(int i = 0; i < iNames; i++)
	{
		char sFound[PATHBAR_MAX_PATH];
		snprintf(sFound, sizeof(sFound), "%s%s%s", sDirectory, (sDirectory[iLength - 1] == '\\') ? "" : "\\", pNames[i]);
		this->Suggest(sFound);
		free(pNames[i]);
	}
}

void PathBar::ShowList(void)
{
	Form *pForm = this->FindForm();
	if(!pForm)
	{
		return;
	}
	char sTyped[PATHBAR_MAX_PATH];
	snprintf(sTyped, sizeof(sTyped), "%s", this->Editor.Text());
	for(char *pChar = sTyped; *pChar; pChar++)
	{
		*pChar = (*pChar == '/') ? '\\' : *pChar;
	}
	this->List.Clear();
	const uint uLength = strlen(sTyped);
	for(int i = 0; i < this->iRecent; i++)
	{
		if(strnicmp(this->pRecent[i], sTyped, uLength) == 0)
		{
			this->Suggest(this->pRecent[i]);
		}
	}
	if(uLength)
	{
		this->ListDirectories(sTyped);
	}
	//Nothing to choose: also when the only one is what is typed already.
	if(!this->List.Count() || (this->List.Count() == 1 && strcmpi(this->List.ItemText(0), sTyped) == 0))
	{
		this->HideList();
		return;
	}
	const int iRows = (this->List.Count() < LIST_ROWS) ? this->List.Count() : LIST_ROWS;
	const Rect rClient = pForm->ClientRect();
	this->HideList();
	this->List.SetBounds(this->FormX() - rClient.iX, this->FormY() - rClient.iY + this->iHeight, this->iWidth, iRows * this->List.RowHeight() + 2);
	pForm->Add(&this->List);	//Last: on top of the others.
	this->List.SetSelectedIndex(-1);
	this->List.EnsureVisible(0);
	this->List.Invalidate();
}

void PathBar::TakeRow(int iRow)
{
	this->bSetting = true;
	this->Editor.SetText(this->List.ItemText(iRow));
	this->bSetting = false;
}

void PathBar::OnListClick(Component *pSender)
{
	const int iRow = this->List.SelectedIndex();
	if(iRow < 0)
	{
		return;
	}
	this->TakeRow(iRow);
	this->HideList();
	this->Choose(this->Editor.Text());
}

bool PathBar::HandleKey(const KEYPRESS *pKey)
{
	if(pKey->uModifiers & (KEYMOD_CTRL | KEYMOD_ALT))
	{
		return false;
	}
	switch(pKey->uKey)
	{
		case KEY_ARROWDOWN:
		case KEY_ARROWUP:
		{
			if(!this->ListShown())
			{
				this->ShowList();
				return true;
			}
			int iRow = this->List.SelectedIndex() + ((pKey->uKey == KEY_ARROWDOWN) ? 1 : -1);
			iRow = (iRow < 0) ? 0 : (iRow >= this->List.Count()) ? this->List.Count() - 1 : iRow;
			this->List.SetSelectedIndex(iRow);
			this->List.EnsureVisible(iRow);
			this->TakeRow(iRow);
			return true;
		}
		case KEY_TAB:
		{
			if(!this->ListShown())
			{
				return false;	//To the next control.
			}
			const int iRow = (this->List.SelectedIndex() >= 0) ? this->List.SelectedIndex() : 0;
			char sDirectory[PATHBAR_MAX_PATH];
			const int iLength = snprintf(sDirectory, sizeof(sDirectory), "%s", this->List.ItemText(iRow));
			if(iLength > 0 && iLength < (int)sizeof(sDirectory) - 1 && sDirectory[iLength - 1] != '\\')
			{
				strcat(sDirectory, "\\");
			}
			this->bSetting = true;
			this->Editor.SetText(sDirectory);
			this->bSetting = false;
			this->ShowList();	//What is in it.
			return true;
		}
		case KEY_RETURN:
			this->HideList();
			this->Choose(this->Editor.Text());
			return true;
		case KEY_ESCAPE:
			if(this->ListShown())
			{
				this->HideList();
				return true;
			}
			this->EndEdit();
			this->Cancelled.Raise(this);
			return true;
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The recent paths:

const char *PathBar::Recent(int iIndex)
{
	return (iIndex >= 0 && iIndex < this->iRecent) ? this->pRecent[iIndex] : "";
}

void PathBar::ClearRecent(void)
{
	while(this->iRecent)
	{
		free(this->pRecent[--this->iRecent]);
	}
}

void PathBar::AddRecent(const char *sPath)
{
	if(!sPath[0])
	{
		return;
	}
	char *sCopy = (char *)malloc(strlen(sPath) + 1);
	if(!sCopy)
	{
		return;
	}
	strcpy(sCopy, sPath);
	int iAt = 0;
	while(iAt < this->iRecent && strcmpi(this->pRecent[iAt], sPath) != 0)
	{
		iAt++;
	}
	if(iAt == this->iRecent)
	{
		if(this->iRecent < PATHBAR_RECENT)
		{
			this->iRecent++;
		}
		else{
			iAt--;
			free(this->pRecent[iAt]);
		}
	}
	else{
		free(this->pRecent[iAt]);
	}
	memmove(this->pRecent + 1, this->pRecent, iAt * sizeof(char *));
	this->pRecent[0] = sCopy;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void PathBar::ReservedPathBar1(void)
{
}

void PathBar::ReservedPathBar2(void)
{
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
