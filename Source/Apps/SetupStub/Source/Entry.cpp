////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SETUPSTUB_ENTRY_CPP_
#define _SETUPSTUB_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The application that a setup file starts with, see Documentation/Libraries/Setup.md. It installs the zip file after it.

        <setup file>            A wizard: the license, the options, and what to do at the end.
        <setup file> /silent    Installs right away, with all shortcuts and without asking about the license, and prints what goes wrong.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Forms/Forms.h"
#include "../../../Common/FileTools/FileJob.h"
#include "../../../Common/Setup/Setup.h"
#include "SetupFormDesign.h"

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

#define PAGE_INTRO		0
#define PAGE_OPTIONS	1
#define PAGE_FINISH		2

//A wizard of three pages: what it is, with the license, then the options, then what to do at the end.
class SetupForm : public SetupFormDesign {
public:
	SetupForm(SetupPackage *pPackage)
	{
		this->pPackage = pPackage;
		char sText[SETUP_TEXT_SIZE + 16];
		snprintf(sText, sizeof(sText), "%s - Setup", pPackage->Info()->sName);
		this->SetText(sText);
		this->License.SetReadOnly(true);
		if(pPackage->License())
		{
			(void)this->License.LoadText(pPackage->License(), (int)pPackage->LicenseLength());
		}
		this->Desktop.SetChecked(true);
		this->Show(PAGE_INTRO);
	}

protected:
	virtual void OnNext(Component *pSender)
	{
		if(this->uPage == PAGE_INTRO)
		{
			this->Show(PAGE_OPTIONS);
		}
		else if(this->uPage == PAGE_OPTIONS)
		{
			this->Install();
		}
		else{
			this->Finish();
		}
	}

	virtual void OnCancel(Component *pSender)
	{
		this->Close();
	}

private:
	void Show(uint uPage)
	{
		this->uPage = uPage;
		const SETUPINFO *pInfo = this->pPackage->Info();
		char sTitle[SETUP_TEXT_SIZE * 2 + 32];
		char sTarget[APPLICATION_MAX_PATH + 64];
		const char *sFirst = "";
		const char *sSecond = "";
		const char *sThird = "";
		const char *sButton = "Finish";
		if(uPage == PAGE_INTRO)
		{
			snprintf(sTitle, sizeof(sTitle), "%s %s", pInfo->sName, pInfo->sVersion);
			sFirst = pInfo->sPublisher;
			sThird = this->pPackage->License() ? "Read the license. Agree to go on." : "Click Next to go on.";
			sButton = this->pPackage->License() ? "Agree" : "Next";
		}
		else if(uPage == PAGE_OPTIONS)
		{
			char sDirectory[APPLICATION_MAX_PATH];
			Setup::DirectoryOf(pInfo->sName, sDirectory);
			snprintf(sTitle, sizeof(sTitle), "Options");
			if(this->pPackage->Installed()[0])
			{
				snprintf(sTarget, sizeof(sTarget), "Replaces version %s in %s", this->pPackage->Installed(), sDirectory);
			}
			else{
				snprintf(sTarget, sizeof(sTarget), "Installs to %s", sDirectory);
			}
			sFirst = sTarget;
			sSecond = "Click Install to start.";
			sButton = "Install";
		}
		else{
			snprintf(sTitle, sizeof(sTitle), "%s is installed.", pInfo->sName);
			sFirst = "Click Finish to close the setup.";
		}
		this->Title.SetText(sTitle);
		this->First.SetText(sFirst);
		this->Second.SetText(sSecond);
		this->Third.SetText(sThird);
		this->Next.SetText(sButton);
		this->Website.SetText(pInfo->sWebsite);
		this->Website.SetVisible(uPage == PAGE_INTRO && pInfo->sWebsite[0]);

		SYSFILEINFO Info;
		const bool bFinish = uPage == PAGE_FINISH;
		const bool bRun = bFinish && this->pPackage->RunAfter()[0] && FileSystem::GetFileInfo(this->pPackage->RunAfter(), &Info);
		const bool bReadme = bFinish && this->pPackage->Readme()[0] && FileSystem::GetFileInfo(this->pPackage->Readme(), &Info);
		snprintf(sTitle, sizeof(sTitle), "Run %s", pInfo->sName);
		this->RunNow.SetText(sTitle);
		this->RunNow.SetVisible(bRun);
		this->RunNow.SetChecked(bRun);
		this->ShowReadme.SetVisible(bReadme);
		this->ShowReadme.SetChecked(bReadme);
		this->License.SetVisible(uPage == PAGE_INTRO && this->pPackage->License());
		this->Desktop.SetVisible(uPage == PAGE_OPTIONS && this->pPackage->HasOptionalShortcuts());
		this->Cancel.SetVisible(!bFinish);
	}

	//pUser is the form.
	static bool OnAsk(void *pUser, const char *sPath, const char *sVersion)
	{
		char sText[APPLICATION_MAX_PATH + FILEVERSION_NUMBER_SIZE + 64];
		snprintf(sText, sizeof(sText), "%s is there already%s%s.\n\nReplace it?", sPath, sVersion[0] ? ", version " : "", sVersion);
		return MessageBox::Show(static_cast<SetupForm *>(pUser), sText, "Setup", MB_YESNO, ICON_QUESTION) == DIALOG_YES;
	}

	void Install(void)
	{
		this->pPackage->AskAbout(OnAsk, this);
		INSTALLWORK Work = { this->pPackage, this->Desktop.Checked() };
		bool bCanceled = false;
		if(FileJob::Run(this, "Installing", InstallWork, &Work, &bCanceled))
		{
			this->Show(PAGE_FINISH);
		}
	}

	//What is checked on the last page.
	void Finish(void)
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

	SetupPackage *pPackage;
	uint uPage;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	const bool bSilent = strcmpi(GetArguments(), "/silent") == 0;
	if(!bSilent && !Application::Initialize())
	{
		return 1; //Not on a desktop.
	}
	char sWhy[SETUP_WHY_SIZE];
	if(bSilent)
	{
		printf("\n");
	}
	SetupPackage *pPackage = new SetupPackage();
	int iResult = 1;
	if(!pPackage->Open(GetApplicationPath(), sWhy))
	{
		if(bSilent)
		{
			printf("%s\n", sWhy);
		}
		else{
			MessageBox::Show(NULL, sWhy, "Setup", MB_OK, ICON_ERROR);
		}
	}
	else if(bSilent)
	{
		if(pPackage->Install(true, NULL, NULL, sWhy))
		{
			printf("%s %s is installed.\n", pPackage->Info()->sName, pPackage->Info()->sVersion);
			iResult = 0;
		}
		else{
			printf("%s\n", sWhy);
		}
	}
	else{
		SetupForm *pForm = new SetupForm(pPackage);
		iResult = Application::Run(pForm);
		delete pForm;
	}
	delete pPackage;
	return iResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
