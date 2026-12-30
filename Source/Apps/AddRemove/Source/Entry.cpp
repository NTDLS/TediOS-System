////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _ADDREMOVE_ENTRY_CPP_
#define _ADDREMOVE_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Add / Remove Programs: lists the applications that setups installed, and removes them, see Documentation/Libraries/Setup.md.

        ADDREMOVE                   The list.
        ADDREMOVE /remove <name>    Removes that application right away and keeps its data, and prints what goes wrong.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Forms/Forms.h"
#include "../../../Common/FileTools/FileJob.h"
#include "../../../Common/Setup/Setup.h"
#include "AddRemoveFormDesign.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Remove_Work {
	const char *sName;
	bool bData;
} REMOVEWORK;

static bool OnProgress(void *pUser, const char *sName, uint uDone, uint uTotal)
{
	return static_cast<FileJob *>(pUser)->Progress(sName, uDone, uTotal);
}

static void RemoveWork(FileJob *pJob, void *pArgument)
{
	const REMOVEWORK *pWork = (const REMOVEWORK *)pArgument;
	char sWhy[SETUP_WHY_SIZE];
	pJob->SetWhat("Removing");
	if(!Setup::Remove(pWork->sName, pWork->bData, OnProgress, pJob, sWhy))
	{
		pJob->Fail(sWhy);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class AddRemoveForm : public AddRemoveFormDesign {
public:
	AddRemoveForm(void)
	{
		this->pInstalled = NULL;
		this->uCount = 0;
		this->List.AddColumn("Name", 160);
		this->List.AddColumn("Version", 90);
		this->List.AddColumn("Website", 0);
		this->Fill();
	}

	virtual ~AddRemoveForm(void)
	{
		free(this->pInstalled);
	}

protected:
	virtual void OnSelected(Component *pSender)
	{
		this->ShowSelected();
	}

	virtual void OnRemove(Component *pSender)
	{
		const SETUPINSTALLED *pEntry = this->Selected();
		if(!pEntry)
		{
			return;
		}
		char sText[SETUP_TEXT_SIZE + 128];
		snprintf(sText, sizeof(sText), this->DeleteData.Checked() ? "Remove %s and delete its data?" : "Remove %s?", pEntry->Info.sName);
		if(MessageBox::Show(this, sText, "Add / Remove Programs", MB_YESNO, ICON_QUESTION) != DIALOG_YES)
		{
			return;
		}
		REMOVEWORK Work = { pEntry->Info.sName, this->DeleteData.Checked() };
		bool bCanceled = false;
		(void)FileJob::Run(this, "Removing", RemoveWork, &Work, &bCanceled);
		this->Fill();
	}

	virtual void OnClose(Component *pSender)
	{
		this->Close();
	}

private:
	const SETUPINSTALLED *Selected(void)
	{
		const int iRow = this->List.SelectedRow();
		return (iRow >= 0 && (uint)iRow < this->uCount) ? &this->pInstalled[iRow] : NULL;
	}

	//The button, and the website of the selected one as a link.
	void ShowSelected(void)
	{
		const SETUPINSTALLED *pEntry = this->Selected();
		this->Uninstall.SetEnabled(pEntry != NULL);
		this->Website.SetText(pEntry ? pEntry->Info.sWebsite : "");
		this->Website.SetVisible(pEntry && pEntry->Info.sWebsite[0]);
	}

	void Fill(void)
	{
		char sWhy[SETUP_WHY_SIZE];
		free(this->pInstalled);
		if(!Setup::ListInstalled(&this->pInstalled, &this->uCount, sWhy))
		{
			MessageBox::Show(this, sWhy, "Add / Remove Programs", MB_OK, ICON_ERROR);
		}
		this->List.SetRowCount(0);
		this->List.SetRowCount((int)this->uCount);
		for(uint uRow = 0; uRow < this->uCount; uRow++)
		{
			this->List.SetCell((int)uRow, 0, this->pInstalled[uRow].Info.sName);
			this->List.SetCell((int)uRow, 1, this->pInstalled[uRow].Info.sVersion);
			this->List.SetCell((int)uRow, 2, this->pInstalled[uRow].Info.sWebsite);
		}
		this->List.SetSelectedRow(this->uCount ? 0 : -1);
		this->ShowSelected();
	}

	SETUPINSTALLED *pInstalled;
	uint uCount;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	const char *sArguments = GetArguments();
	char sWord[SETUP_TEXT_SIZE];
	if(NextArgument(&sArguments, sWord, sizeof(sWord)) && strcmpi(sWord, "/remove") == 0)
	{
		char sWhy[SETUP_WHY_SIZE];
		printf("\n");
		if(!NextArgument(&sArguments, sWord, sizeof(sWord)))
		{
			printf("ADDREMOVE /remove <name>\n");
			return 1;
		}
		if(!Setup::Remove(sWord, false, NULL, NULL, sWhy))
		{
			printf("%s\n", sWhy);
			return 1;
		}
		printf("%s is removed.\n", sWord);
		return 0;
	}
	if(!Application::Initialize())
	{
		return 1; //Not on a desktop.
	}
	AddRemoveForm *pForm = new AddRemoveForm();
	const int iResult = Application::Run(pForm);
	delete pForm;
	return iResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
