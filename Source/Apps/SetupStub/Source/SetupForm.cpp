////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SETUPSTUB_SETUPFORM_CPP_
#define _SETUPSTUB_SETUPFORM_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    SetupForm, see SetupForm.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SetupForm.h"
#include "Resources.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Install_Work {
	SetupPackage *pPackage;
	bool bDesktop;
} INSTALLWORK;

static bool OnProgress(void *pUser, const char *sName, uint uDone, uint uTotal)
{
	return static_cast<FileJob *>(pUser)->Progress(sName, uDone, uTotal);
}

static void InstallWork(FileJob *pJob, void *pArgument)
{
	INSTALLWORK *pWork = (INSTALLWORK *)pArgument;
	char sWhy[SETUP_WHY_SIZE];
	pJob->SetWhat("Installing");
	if(!pWork->pPackage->Install(pWork->bDesktop, OnProgress, pJob, sWhy) && !pJob->Canceled())
	{
		pJob->Fail(sWhy);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

SetupForm::SetupForm(SetupPackage *pPackage)
{
	this->pPackage = pPackage;
	const SETUPINFO *pInfo = pPackage->Info();
	char sText[SETUP_TEXT_SIZE * 2 + 16];
	snprintf(sText, sizeof(sText), "Setup - %s %s", pInfo->sName, pInfo->sVersion);
	this->SetText(sText);

	this->Steps.SetBounds(0, 0, this->ClientWidth(), this->ClientHeight());
	this->Steps.SetImage(Resources::Setup.GetImage());
	this->AddIntroPage();
	this->AddOptionsPage();
	this->AddFinishPage();
	this->Steps.NextClicked.Add(this, &SetupForm::OnNext);
	this->Steps.CancelClicked.Add(this, &SetupForm::OnCancel);
	this->Add(&this->Steps);
	this->SetAcceptButton(this->Steps.NextButton());
	this->SetCancelButton(this->Steps.CancelButton());
	(void)this->Steps.NextButton()->Focus();	//Not the link of the first page.
}

//Who made it, and the license to agree to if there is one.
void SetupForm::AddIntroPage(void)
{
	const SETUPINFO *pInfo = this->pPackage->Info();
	const bool bLicense = this->pPackage->License() != NULL;
	this->Publisher.SetText(pInfo->sPublisher);
	this->Website.SetText(pInfo->sWebsite);
	this->Website.SetVisible(pInfo->sWebsite[0] != 0);
	this->License.SetReadOnly(true);
	this->License.SetVisible(bLicense);
	if(bLicense)
	{
		(void)this->License.LoadText(this->pPackage->License(), (int)this->pPackage->LicenseLength());
	}
	char sDescription[SETUP_TEXT_SIZE * 2 + 64];
	if(bLicense)
	{
		snprintf(sDescription, sizeof(sDescription), "Read the license. Agree to go on.");
	}
	else{
		snprintf(sDescription, sizeof(sDescription), "This installs %s %s on your system.", pInfo->sName, pInfo->sVersion);
	}
	(void)this->Steps.AddPage(&this->IntroPage, bLicense ? "License Agreement" : "Welcome", sDescription, bLicense ? "&Agree" : "&Next");
}

//What can be chosen before it is installed.
void SetupForm::AddOptionsPage(void)
{
	const SETUPINFO *pInfo = this->pPackage->Info();
	char sText[SETUP_TEXT_SIZE * 2 + 64];
	if(this->pPackage->Installed()[0])
	{
		snprintf(sText, sizeof(sText), "Replaces version %s.", this->pPackage->Installed());
		this->Replaces.SetText(sText);
	}
	this->Desktop.SetChecked(true);
	this->Desktop.SetVisible(this->pPackage->HasOptionalShortcuts());
	snprintf(sText, sizeof(sText), "%s %s is ready to be installed.", pInfo->sName, pInfo->sVersion);
	(void)this->Steps.AddPage(&this->OptionsPage, "Ready to Install", sText, "&Install");
}

//Its check boxes are set up by ShowFinishPage(), as their files are only there then.
void SetupForm::AddFinishPage(void)
{
	char sText[SETUP_TEXT_SIZE + 32];
	snprintf(sText, sizeof(sText), "%s is installed.", this->pPackage->Info()->sName);
	(void)this->Steps.AddPage(&this->FinishPage, "Completed", sText, "&Finish");
}

#define PAGE_INTRO		0
#define PAGE_OPTIONS	1
#define PAGE_FINISH		2

void SetupForm::OnNext(Component *pSender)
{
	switch(this->Steps.CurrentPage())
	{
		case PAGE_INTRO:
			this->Steps.ShowNext();
			break;
		case PAGE_OPTIONS:
			this->Install();
			break;
		case PAGE_FINISH:
			this->Finish();
			break;
	}
}

void SetupForm::OnCancel(Component *pSender)
{
	this->Close();
}

//There is no way back from here, and nothing left to cancel.
void SetupForm::ShowFinishPage(void)
{
	SYSFILEINFO Info;
	const bool bRun = this->pPackage->RunAfter()[0] && FileSystem::GetFileInfo(this->pPackage->RunAfter(), &Info);
	const bool bReadme = this->pPackage->Readme()[0] && FileSystem::GetFileInfo(this->pPackage->Readme(), &Info);
	char sText[SETUP_TEXT_SIZE + 8];
	snprintf(sText, sizeof(sText), "Run %s", this->pPackage->Info()->sName);
	this->RunNow.SetText(sText);
	this->RunNow.SetVisible(bRun);
	this->RunNow.SetChecked(bRun);
	this->ShowReadme.SetVisible(bReadme);
	this->ShowReadme.SetChecked(bReadme);
	this->Steps.SetCanGoBack(false);
	this->Steps.SetCanCancel(false);
	this->Steps.ShowNext();
}

//pUser is the form.
bool SetupForm::OnAsk(void *pUser, const char *sPath, const char *sVersion)
{
	char sText[APPLICATION_MAX_PATH + FILEVERSION_NUMBER_SIZE + 64];
	snprintf(sText, sizeof(sText), "%s is there already%s%s.\n\nReplace it?", sPath, sVersion[0] ? ", version " : "", sVersion);
	return MessageBox::Show(static_cast<SetupForm *>(pUser), sText, "Setup", MB_YESNO, ICON_QUESTION) == DIALOG_YES;
}

void SetupForm::Install(void)
{
	this->pPackage->AskAbout(OnAsk, this);
	INSTALLWORK Work = { this->pPackage, this->Desktop.Checked() };
	bool bCanceled = false;
	if(FileJob::Run(this, "Installing", InstallWork, &Work, &bCanceled))
	{
		this->ShowFinishPage();
	}
}

//What is checked on the last page.
void SetupForm::Finish(void)
{
	uint uId;
	if(this->RunNow.Checked())
	{
		(void)StartApplication(this->pPackage->RunAfter(), "", &uId);
	}
	char sNotepad[APPLICATION_MAX_PATH];
	if(this->ShowReadme.Checked() && FindSystemApplication("Notepad", sNotepad))
	{
		char sArguments[APPLICATION_MAX_PATH + 4];
		snprintf(sArguments, sizeof(sArguments), "\"%s\"", this->pPackage->Readme());
		(void)StartApplication(sNotepad, sArguments, &uId);
	}
	this->Close();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
