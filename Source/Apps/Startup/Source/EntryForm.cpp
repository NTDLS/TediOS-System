////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _STARTUP_ENTRYFORM_CPP_
#define _STARTUP_ENTRYFORM_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of EntryForm.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/sprintf.H"
#include "Common/Forms/FileDialog.h"

#include "EntryForm.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MARGIN			12
#define FORM_WIDTH		460

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

EntryForm::EntryForm(const char *sTitle, StartupEntry *pEntry)
{
	this->pEntry = pEntry;
	this->SetText(sTitle);
	this->ApplicationBox.SetMaxLength(APPLICATION_MAX_PATH - 1);
	this->ApplicationBox.SetText(pEntry->sApplication);
	this->ArgumentsBox.SetText(pEntry->Arguments());
	this->NameBox.SetMaxLength(STARTUPFILE_NAME_SIZE - 1);
	this->NameBox.SetText(pEntry->sName);
	this->DirectoryBox.SetMaxLength(APPLICATION_MAX_PATH - 1);
	this->DirectoryBox.SetText(pEntry->sDirectory);
	this->EnabledBox.SetChecked(pEntry->bEnabled);
	this->WaitBox.SetChecked(pEntry->bWait);
	this->ApplicationBox.Focus();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void EntryForm::OnBrowse(Component *pSender)
{
	OpenFileDialog *pDialog = new OpenFileDialog();
	char sPath[APPLICATION_MAX_PATH];
	if(FindInstalledApplication(this->ApplicationBox.Text(), sPath) || FindSystemFile("Apps\\Startup.bxe", sPath))
	{
		sPath[LastIndexOf(sPath, '\\')] = '\0';
		pDialog->SetDirectory(sPath);
	}
	if(pDialog->ShowDialog(this) == DIALOG_OK)
	{
		this->ApplicationBox.SetText(pDialog->FileName());
	}
	delete pDialog;
}

bool EntryForm::Warn(const char *sText, TextBox *pBox)
{
	MessageBox::Show(this, sText, this->Text(), MB_OK, ICON_WARNING);
	pBox->Focus();
	return false;
}

//What the shell could not start. A path on a disk that is not there now can still be right.
bool EntryForm::Check(const char *sApplication, const char *sDirectory)
{
	char sPath[APPLICATION_MAX_PATH];
	char sText[APPLICATION_MAX_PATH + 64];
	if(!sApplication[0])
	{
		return this->Warn("Type the name of an application, or choose one with Browse.", &this->ApplicationBox);
	}
	SYSFILEINFO Info;
	if(sDirectory[0] && (!FileSystem::GetFileInfo(sDirectory, &Info) || !(Info.uAttributes & FILEATTRIB_DIRECTORY)))
	{
		snprintf(sText, sizeof(sText), "There is no directory %s.", sDirectory);
		return this->Warn(sText, &this->DirectoryBox);
	}
	if(!FindInstalledApplication(sApplication, sPath) && !FindBatchFile(sApplication, sPath))
	{
		snprintf(sText, sizeof(sText), "There is no application %s. Keep it anyway?", sApplication);
		if(MessageBox::Show(this, sText, this->Text(), MB_YESNO, ICON_QUESTION) != DIALOG_YES)
		{
			this->ApplicationBox.Focus();
			return false;
		}
	}
	return true;
}

void EntryForm::OnOk(Component *pSender)
{
	const char *sApplication = this->ApplicationBox.Text();
	const char *sDirectory = this->DirectoryBox.Text();
	if(!this->Check(sApplication, sDirectory))
	{
		return;
	}
	if(!this->pEntry->SetArguments(this->ArgumentsBox.Text()))
	{
		this->Warn("There is not enough memory.", &this->ArgumentsBox);
		return;
	}
	CopyText(this->pEntry->sApplication, sizeof(this->pEntry->sApplication), sApplication);
	CopyText(this->pEntry->sDirectory, sizeof(this->pEntry->sDirectory), sDirectory);
	CopyText(this->pEntry->sName, sizeof(this->pEntry->sName), this->NameBox.Text());
	this->pEntry->FillName();
	this->pEntry->bEnabled = this->EnabledBox.Checked();
	this->pEntry->bWait = this->WaitBox.Checked();
	this->SetDialogResult(DIALOG_OK);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
