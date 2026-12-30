////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETOOLS_TRASHVIEW_CPP_
#define _FILETOOLS_TRASHVIEW_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The list of the Trash Bin, see TrashView.h. The tag of a row is the number of its item, so that the selection stays when the rows change.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"
#include "../Text/Text.h"
#include "../Forms/FileIcons.h"

#include "TrashView.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

enum{
	COLUMN_NAME,
	COLUMN_SIZE,
	COLUMN_DELETED,
	COLUMN_LOCATION
};

#define SIZE_WIDTH		90
#define LOCATION_WIDTH	210

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

TrashView::TrashView(void)
{
	this->uSignature = 0;
	this->uWatch = 0;
	this->AddColumn("Name", 0);
	this->AddColumn("Size", SIZE_WIDTH, true);
	this->AddColumn("Deleted", Painter::TextWidth("0") * (Application::Prefs()->FileTimeWidth() + 2) + 8);
	this->AddColumn("Original location", LOCATION_WIDTH);
	this->SetColumnUnits(COLUMN_SIZE);
	this->SetMultiSelect(true);
	this->SetSort(COLUMN_DELETED, true);	//The newest first.
	this->SortClicked.Add(this, &TrashView::OnSort);
}

const TRASHITEM *TrashView::Item(int iRow)
{
	const uint uId = (iRow >= 0) ? this->RowTag(iRow) : 0;
	for(uint uItem = 0; uItem < this->Items.Count() && uId; uItem++)
	{
		if(this->Items.Get(uItem)->uId == uId)
		{
			return this->Items.Get(uItem);
		}
	}
	return NULL;
}

void TrashView::SelectedFiles(PathList *pOut)
{
	for(int iRow = 0; iRow < this->RowCount(); iRow++)
	{
		const TRASHITEM *pItem = this->IsSelected(iRow) ? this->Item(iRow) : NULL;
		if(pItem)
		{
			(void)pOut->Add(pItem->sPath);
		}
	}
}

//Those that are the same in the column: the newest first.
bool TrashView::Before(const TRASHITEM *pA, const TRASHITEM *pB)
{
	int iCompare = 0;
	switch(this->SortColumn())
	{
		case COLUMN_NAME:
			iCompare = strcmpi(FilePaths::NameOf(pA->sOriginal), FilePaths::NameOf(pB->sOriginal));
			break;
		case COLUMN_SIZE:
			iCompare = (pA->uSize < pB->uSize) ? -1 : (pA->uSize > pB->uSize) ? 1 : 0;
			break;
		case COLUMN_LOCATION:
			iCompare = strcmpi(pA->sOriginal, pB->sOriginal);
			break;
		default:	//They have their numbers in the order that they were deleted.
			iCompare = (pA->uId < pB->uId) ? -1 : 1;
			break;
	}
	if(iCompare == 0)
	{
		return pA->uId > pB->uId;
	}
	return this->SortDown() ? iCompare > 0 : iCompare < 0;
}

void TrashView::Fill(void)
{
	const uint uCount = this->Items.Count();
	const TRASHITEM **pOrder = (const TRASHITEM **)malloc((uCount + 1) * sizeof(TRASHITEM *));
	const TRASHITEM **pOther = (const TRASHITEM **)malloc((uCount + 1) * sizeof(TRASHITEM *));
	if(!pOrder || !pOther)
	{
		free(pOrder);
		free(pOther);
		return;
	}
	for(uint uItem = 0; uItem < uCount; uItem++)
	{
		pOrder[uItem] = this->Items.Get(uItem);
	}
	//Pieces of one, two, four and so on that are in order become one that is.
	for(uint uPiece = 1; uPiece < uCount; uPiece *= 2)
	{
		for(uint uStart = 0; uStart < uCount; uStart += 2 * uPiece)
		{
			const uint uMiddle = (uStart + uPiece < uCount) ? uStart + uPiece : uCount;
			const uint uEnd = (uStart + 2 * uPiece < uCount) ? uStart + 2 * uPiece : uCount;
			uint uLeft = uStart;
			uint uRight = uMiddle;
			for(uint uTo = uStart; uTo < uEnd; uTo++)
			{
				const bool bRight = uLeft >= uMiddle || (uRight < uEnd && this->Before(pOrder[uRight], pOrder[uLeft]));
				pOther[uTo] = bRight ? pOrder[uRight++] : pOrder[uLeft++];
			}
		}
		memcpy(pOrder, pOther, uCount * sizeof(TRASHITEM *));
	}

	//What is selected, by its number.
	const int iOld = this->RowCount();
	const uint uCurrent = (this->SelectedRow() >= 0) ? this->RowTag(this->SelectedRow()) : 0;
	uint *pSelected = (uint *)calloc(iOld + 1, sizeof(uint));
	for(int iRow = 0; iRow < iOld && pSelected; iRow++)
	{
		pSelected[iRow] = this->IsSelected(iRow) ? this->RowTag(iRow) : 0;
	}
	this->SetRowCount(uCount);
	this->SetCurrentRow(-1);
	for(uint uRow = 0; uRow < uCount; uRow++)
	{
		const TRASHITEM *pItem = pOrder[uRow];
		char sText[APPLICATION_MAX_PATH];
		bool bSelected = false;
		for(int iRow = 0; iRow < iOld && pSelected && !bSelected; iRow++)
		{
			bSelected = pSelected[iRow] == pItem->uId;
		}
		this->SetRowTag(uRow, pItem->uId);
		this->SetRowSelected(uRow, bSelected);
		if(pItem->uId == uCurrent)
		{
			this->SetCurrentRow(uRow);
		}
		const char *sName = FilePaths::NameOf(pItem->sOriginal);
		const bool bApplication = !pItem->bDirectory && FilePaths::IsApplication(sName);
		this->SetRowIcon(uRow, pItem->bDirectory ? ICON_DIRECTORY : bApplication ? ICON_APPLICATION : ICON_FILE);
		this->SetRowImage(uRow, pItem->bDirectory ? NULL : FileIcons::Get(pItem->sPath, ICON_SIZE));
		this->SetCell(uRow, COLUMN_NAME, sName);
		FileSizeText(sText, sizeof(sText), pItem->uSize);
		this->SetCell(uRow, COLUMN_SIZE, sText);
		Application::Prefs()->FormatFileTime(&pItem->Deleted, sText, sizeof(sText));
		this->SetCell(uRow, COLUMN_DELETED, sText);
		FilePaths::ParentOf(pItem->sOriginal, sText);
		this->SetCell(uRow, COLUMN_LOCATION, sText);
	}
	free(pSelected);
	free(pOrder);
	free(pOther);
}

bool TrashView::Load(void)
{
	this->uSignature = TrashBin::Signature();	//Before reading: a change meanwhile is seen the next time.
	const bool bRead = TrashBin::List(&this->Items);
	this->Fill();
	return bRead;
}

TrashView::~TrashView(void)
{
	FileSystem::StopWatching(this->uWatch);
}

bool TrashView::Check(void)
{
	if(this->uWatch && !FileSystem::HasChanged(this->uWatch))
	{
		return false;	//Nothing happened in the trash.
	}
	//Again after every change: the directory can have been deleted and made again. Before reading it, so nothing is missed.
	FileSystem::StopWatching(this->uWatch);
	char sDirectory[APPLICATION_MAX_PATH];
	TrashBin::Directory(sDirectory);
	this->uWatch = FileSystem::Watch(sDirectory, FILEWATCH_SUBTREE);
	if(TrashBin::Signature() == this->uSignature)
	{
		return false;
	}
	(void)this->Load();
	return true;
}

void TrashView::OnSort(Component *pSender)
{
	this->Fill();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Spare virtual functions, so that applications that derive from these classes keep running when one is added.
void TrashView::ReservedTrashView1(void) {}
void TrashView::ReservedTrashView2(void) {}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
