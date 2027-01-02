////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETYPES_MAINFORM_CPP_
#define _FILETYPES_MAINFORM_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of MainForm.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/sprintf.H"
#include "Common/Imaging/ApplicationIcon.h"

#include "FileTypeForm.h"
#include "MainForm.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////

enum COLUMN { COLUMN_EXTENSION, COLUMN_NAME, COLUMN_OPENS };

////////////////////////////////////////////////////////////////////////////////////////////////////////

MainForm::MainForm(void)
{
	this->bLoaded = false;
	this->List.SetSort(COLUMN_EXTENSION, false);
	this->UpdateButtons();
	this->List.Focus();
}

void MainForm::Warn(const char *sText)
{
	MessageBox::Show(this, sText, this->Text(), MB_OK, ICON_WARNING);
}

const char *MainForm::Selected(void)
{
	const int iRow = this->List.SelectedRow();
	return (iRow >= 0) ? this->Shown.Get((uint)iRow) : "";
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
//The file:

void MainForm::Load(void)
{
	char sWhy[ASSOCIATIONS_WHY_SIZE];
	this->bLoaded = this->Types.Load(sWhy);
	this->Display(NULL);
	this->Status.SetText(this->bLoaded ? this->Types.Path() : sWhy);
	if(!this->bLoaded)
	{
		this->Warn(sWhy);
	}
}

//"ImageView, Paint" of the applications, without their directories.
static void ShownNames(const AssociationValues *pApplications, char *sOut, uint uSize)
{
	sOut[0] = '\0';
	for(uint uIndex = 0; uIndex < pApplications->Count(); uIndex++)
	{
		char sName[FILE_MAX_NAME];
		FileTypeForm::ShownName(pApplications->Get(uIndex), sName);
		const uint uLength = strlen(sOut);
		snprintf(sOut + uLength, uSize - uLength, "%s%s", uLength ? ", " : "", sName);
	}
}

//Orders Shown by the column of the arrow. Extensions with the same text there stay in the order of their extensions.
void MainForm::Sort(void)
{
	const int iColumn = this->List.SortColumn();
	const bool bDown = this->List.SortDown();
	const uint uCount = this->Shown.Count();
	char (*psKeys)[ASSOCIATIONS_NAME_SIZE] = (char (*)[ASSOCIATIONS_NAME_SIZE])malloc((uCount + 1) * ASSOCIATIONS_NAME_SIZE);
	if(!psKeys)
	{
		return;
	}
	for(uint uIndex = 0; uIndex < uCount; uIndex++)
	{
		FileType Type;
		this->Types.Get(this->Shown.Get(uIndex), &Type);
		if(iColumn == COLUMN_NAME)
		{
			CopyText(psKeys[uIndex], ASSOCIATIONS_NAME_SIZE, Type.sName);
		}
		else if(iColumn == COLUMN_OPENS)
		{
			ShownNames(&Type.Applications, psKeys[uIndex], ASSOCIATIONS_NAME_SIZE);
		}
		else{
			CopyText(psKeys[uIndex], ASSOCIATIONS_NAME_SIZE, this->Shown.Get(uIndex));
		}
	}
	//A few hundred at most, so one after the other is fast enough.
	for(uint uIndex = 1; uIndex < uCount; uIndex++)
	{
		for(uint uAt = uIndex; uAt > 0; uAt--)
		{
			int iCompare = strcmpi(psKeys[uAt - 1], psKeys[uAt]);
			iCompare = iCompare ? iCompare : strcmpi(this->Shown.Get(uAt - 1), this->Shown.Get(uAt));
			if((bDown ? -iCompare : iCompare) <= 0)
			{
				break;
			}
			this->Shown.Swap(uAt - 1, uAt);
			char sKey[ASSOCIATIONS_NAME_SIZE];
			memcpy(sKey, psKeys[uAt - 1], ASSOCIATIONS_NAME_SIZE);
			memcpy(psKeys[uAt - 1], psKeys[uAt], ASSOCIATIONS_NAME_SIZE);
			memcpy(psKeys[uAt], sKey, ASSOCIATIONS_NAME_SIZE);
		}
	}
	free(psKeys);
}

void MainForm::Display(const char *sSelect)
{
	char sKept[ASSOCIATIONS_EXTENSION_SIZE];
	CopyText(sKept, sizeof(sKept), sSelect ? sSelect : this->Selected());
	const int iOld = this->List.SelectedRow();

	this->Types.Extensions(&this->Shown);
	this->Sort();
	const int iCount = (int)this->Shown.Count();
	this->List.SetRowCount(iCount);
	for(int iRow = 0; iRow < iCount; iRow++)
	{
		const char *sExtension = this->Shown.Get(iRow);
		FileType Type;
		this->Types.Get(sExtension, &Type);
		char sText[ASSOCIATIONS_EXTENSION_SIZE + 8];
		snprintf(sText, sizeof(sText), ".%s", sExtension);
		this->List.SetCell(iRow, COLUMN_EXTENSION, sText);
		this->List.SetCell(iRow, COLUMN_NAME, Type.sName);
		char sOpens[512];
		ShownNames(&Type.Applications, sOpens, sizeof(sOpens));
		this->List.SetCell(iRow, COLUMN_OPENS, sOpens);
		this->List.SetRowIcon(iRow, ICON_FILE);
		this->List.SetRowImage(iRow, ApplicationIcon::GetNamed(Type.sSmall, Type.sLarge, this->Types.Path(), ICONS_SMALL));
	}

	int iSelect = this->Shown.Find(sKept);
	iSelect = (iSelect >= 0) ? iSelect : (iOld < iCount) ? iOld : iCount - 1;
	this->List.SetSelectedRow(iSelect);
	if(iSelect >= 0)
	{
		this->List.EnsureVisible(iSelect);
	}
	this->UpdateButtons();
}

void MainForm::Save(const char *sSelect)
{
	char sWhy[ASSOCIATIONS_WHY_SIZE];
	if(this->Types.Save(sWhy))
	{
		this->Display(sSelect);
		return;
	}
	this->Warn(sWhy);
	this->Load();
}

void MainForm::UpdateButtons(void)
{
	const int iRow = this->List.SelectedRow();
	this->AddButton.SetEnabled(this->bLoaded);
	this->EditButton.SetEnabled(iRow >= 0);
	this->DeleteButton.SetEnabled(iRow >= 0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
//Events:

//The first time: only now there is a form, for a message about the file.
void MainForm::OnActivated(Component *pSender)
{
	if(!this->Watch.Enabled())
	{
		this->Watch.Start();
		this->Load();
		this->List.SetSelectedRow(0);
		this->List.EnsureVisible(0);
	}
}

void MainForm::OnTick(Component *pSender)
{
	if(!this->IsBusy() && this->Types.Changed())
	{
		this->Load();
	}
}

void MainForm::OnSelected(Component *pSender)
{
	this->UpdateButtons();
}

void MainForm::OnSort(Component *pSender)
{
	this->Display(NULL);
}

void MainForm::Change(const char *sExtension)
{
	FileTypeForm *pForm = new FileTypeForm(&this->Types, sExtension);
	if(pForm->ShowDialog(this) == DIALOG_OK)
	{
		if(pForm->Apply())
		{
			this->Save(pForm->FirstExtension());
		}
		else{
			this->Warn("There is not enough memory.");
			this->Load();
		}
	}
	delete pForm;
	this->List.Focus();
}

void MainForm::OnAdd(Component *pSender)
{
	this->Change(NULL);
}

void MainForm::OnEdit(Component *pSender)
{
	if(this->Selected()[0])
	{
		char sExtension[ASSOCIATIONS_EXTENSION_SIZE];
		CopyText(sExtension, sizeof(sExtension), this->Selected());
		this->Change(sExtension);
	}
}

void MainForm::OnDelete(Component *pSender)
{
	if(!this->Selected()[0])
	{
		return;
	}
	char sExtension[ASSOCIATIONS_EXTENSION_SIZE];
	CopyText(sExtension, sizeof(sExtension), this->Selected());
	char sText[ASSOCIATIONS_EXTENSION_SIZE + 160];
	snprintf(sText, sizeof(sText), "Delete .%s, with what opens it, its icon and its type name? The files with this extension stay.", sExtension);
	if(MessageBox::Show(this, sText, this->Text(), MB_YESNO, ICON_QUESTION) == DIALOG_YES)
	{
		this->Types.Remove(sExtension);
		this->Save(NULL);
	}
	this->List.Focus();
}

bool MainForm::OnKeyDown(const KEYPRESS *pKey)
{
	if(pKey->uKey == KEY_DELETE && !pKey->uModifiers)
	{
		this->OnDelete(this);
		return true;
	}
	if(pKey->uKey == KEY_INSERT && !pKey->uModifiers && this->bLoaded)
	{
		this->OnAdd(this);
		return true;
	}
	return Form::OnKeyDown(pKey);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
