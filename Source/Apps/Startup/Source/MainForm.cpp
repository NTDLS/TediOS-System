////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _STARTUP_MAINFORM_CPP_
#define _STARTUP_MAINFORM_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of MainForm.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/sprintf.H"

#include "EntryForm.h"
#include "MainForm.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

enum COLUMN { COLUMN_NAME, COLUMN_APPLICATION, COLUMN_ARGUMENTS, COLUMN_WAIT };

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

MainForm::MainForm(void)
{
	this->bLoaded = false;
	this->UpdateButtons();
	this->List.Focus();
}

void MainForm::Warn(const char *sText)
{
	MessageBox::Show(this, sText, this->Text(), MB_OK, ICON_WARNING);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The file:

void MainForm::Load(void)
{
	char sWhy[STARTUPFILE_WHY_SIZE];
	this->bLoaded = this->Startup.Load(sWhy);
	this->Display(this->Selected());
	this->Status.SetText(this->bLoaded ? this->Startup.Path() : sWhy);
	if(!this->bLoaded)
	{
		this->Warn(sWhy);
	}
}

void MainForm::Display(int iSelect)
{
	const int iCount = (int)this->Startup.Count();
	this->List.SetRowCount(iCount);
	for(int iRow = 0; iRow < iCount; iRow++)
	{
		const StartupEntry *pEntry = this->Startup.Entry(iRow);
		this->List.SetRowChecked(iRow, pEntry->bEnabled);
		this->List.SetCell(iRow, COLUMN_NAME, pEntry->sName);
		this->List.SetCell(iRow, COLUMN_APPLICATION, pEntry->sApplication);
		this->List.SetCell(iRow, COLUMN_ARGUMENTS, pEntry->Arguments());
		this->List.SetCell(iRow, COLUMN_WAIT, pEntry->bWait ? "Yes" : "");
	}
	this->List.SetSelectedRow((iSelect < iCount) ? iSelect : iCount - 1);
	this->UpdateButtons();
}

void MainForm::Save(int iSelect)
{
	char sWhy[STARTUPFILE_WHY_SIZE];
	if(this->Startup.Save(sWhy))
	{
		this->Display(iSelect);
		return;
	}
	this->Warn(sWhy);
	this->Load();
}

void MainForm::UpdateButtons(void)
{
	const int iRow = this->Selected();
	this->AddButton.SetEnabled(this->bLoaded);
	this->EditButton.SetEnabled(iRow >= 0);
	this->DeleteButton.SetEnabled(iRow >= 0);
	this->UpButton.SetEnabled(iRow > 0);
	this->DownButton.SetEnabled(iRow >= 0 && iRow < this->List.RowCount() - 1);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Events:

//The first time: only now there is a form, for a message about the file.
void MainForm::OnActivated(Component *pSender)
{
	if(!this->Watch.Enabled())
	{
		this->Watch.Start();
		this->Load();
		this->List.SetSelectedRow(0);
	}
}

void MainForm::OnTick(Component *pSender)
{
	if(!this->IsBusy() && this->Startup.Changed())
	{
		this->Load();
	}
}

void MainForm::OnSelected(Component *pSender)
{
	this->UpdateButtons();
}

void MainForm::OnChecked(Component *pSender)
{
	const int iRow = this->Selected();
	this->Startup.SetEnabled(iRow, this->List.RowChecked(iRow));
	this->Save(iRow);
}

void MainForm::OnAdd(Component *pSender)
{
	StartupEntry New;
	EntryForm *pForm = new EntryForm("Add an application", &New);
	if(pForm->ShowDialog(this) == DIALOG_OK)
	{
		if(this->Startup.Add(&New))
		{
			this->Save((int)this->Startup.Count() - 1);
			this->List.EnsureVisible(this->Selected());
		}
		else{
			this->Warn("There are too many applications in the list, or there is not enough memory.");
		}
	}
	delete pForm;
	this->List.Focus();
}

void MainForm::OnEdit(Component *pSender)
{
	const int iRow = this->Selected();
	StartupEntry Changed;
	if(iRow < 0 || !Changed.Copy(this->Startup.Entry(iRow)))
	{
		return;
	}
	EntryForm *pForm = new EntryForm("Edit an application", &Changed);
	if(pForm->ShowDialog(this) == DIALOG_OK)
	{
		if(this->Startup.Set(iRow, &Changed))
		{
			this->Save(iRow);
		}
		else{
			this->Warn("There is not enough memory.");
			this->Load();
		}
	}
	delete pForm;
	this->List.Focus();
}

void MainForm::OnDelete(Component *pSender)
{
	const int iRow = this->Selected();
	if(iRow < 0)
	{
		return;
	}
	char sText[STARTUPFILE_NAME_SIZE + 128];
	snprintf(sText, sizeof(sText), "Delete \"%s\" from the list? The application itself stays on the disk.", this->Startup.Entry(iRow)->sName);
	if(MessageBox::Show(this, sText, this->Text(), MB_YESNO, ICON_QUESTION) == DIALOG_YES)
	{
		this->Startup.Remove(iRow);
		this->Save(iRow);
	}
	this->List.Focus();
}

void MainForm::Move(int iBy)
{
	const int iRow = this->Selected();
	const int iTo = iRow + iBy;
	if(iRow >= 0 && iTo >= 0 && iTo < this->List.RowCount())
	{
		this->Startup.Swap(iRow, iTo);
		this->Save(iTo);
	}
}

void MainForm::OnUp(Component *pSender)
{
	this->Move(-1);
}

void MainForm::OnDown(Component *pSender)
{
	this->Move(1);
}

bool MainForm::OnKeyDown(const KEYPRESS *pKey)
{
	const bool bAlt = (pKey->uModifiers & KEYMOD_ALT) != 0;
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
	if(bAlt && (pKey->uKey == KEY_ARROWUP || pKey->uKey == KEY_ARROWDOWN))
	{
		this->Move((pKey->uKey == KEY_ARROWUP) ? -1 : 1);
		return true;
	}
	return Form::OnKeyDown(pKey);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
