////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _ASSOCIATIONS_OPENWITH_CPP_
#define _ASSOCIATIONS_OPENWITH_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The form and the menu to choose an application for a file, see OpenWith.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"
#include "OpenWith.h"
#include "../Imaging/ApplicationIcon.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

OpenWithMenu::OpenWithMenu(void)
{
	this->pOwner = NULL;
	this->pApplications = NULL;
	this->pApplicationsItem = NULL;
	this->pAskItem = NULL;
	this->sFile[0] = '\0';
	this->sApplication[0] = '\0';
	this->uCount = 0;
}

OpenWithMenu::~OpenWithMenu(void)
{
	//The menu itself may be gone already, only the paths are left to free.
	this->FreeProcesses();
}

void OpenWithMenu::FreeProcesses(void)
{
	for(uint uApplication = 0; uApplication < this->uCount; uApplication++)
	{
		free(this->sPaths[uApplication]);
	}
	this->uCount = 0;
}

void OpenWithMenu::AddTo(ContextMenu *pMenu)
{
	this->pApplications = pMenu->AddSubMenu("Open &with");
	for(this->pApplicationsItem = pMenu->First(); this->pApplicationsItem->SubMenu() != this->pApplications;
		this->pApplicationsItem = pMenu->Next(this->pApplicationsItem))
	{
	}
	this->pAskItem = pMenu->Add("Open wit&h...", this, &OpenWithMenu::OnAsk);
	this->SetFile(NULL, NULL);
}

void OpenWithMenu::SetFile(Form *pOwner, const char *sFile)
{
	this->pOwner = pOwner;
	snprintf(this->sFile, sizeof(this->sFile), "%s", sFile ? sFile : "");
	this->pApplications->Clear();
	this->FreeProcesses();
	if(this->sFile[0])
	{
		DataDocument Document;
		char sWhy[ASSOCIATIONS_WHY_SIZE];
		FileAssociations::Load(&Document, sWhy);	//With a mistake in it there are none. "Open with..." says what it is.
		const DataNode *pNames = FileAssociations::ApplicationsFor(&Document, this->sFile);
		for(const DataNode *pName = FileAssociations::FirstValue(pNames); pName; pName = FileAssociations::NextValue(pNames, pName))
		{
			if(pName->Text())
			{
				this->AddApplication(pName->Text());
			}
		}
	}
	this->pApplicationsItem->SetEnabled(this->pApplications->First() != NULL);
	this->pAskItem->SetEnabled(this->sFile[0] != '\0');
}

void OpenWithMenu::AddApplication(const char *sName)
{
	char sShown[FILE_MAX_NAME];
	char sPath[APPLICATION_MAX_PATH];
	if(this->uCount == OPENWITH_MAX_APPLICATIONS)
	{
		return;
	}
	char *sKept = FindInstalledApplication(sName, sPath) ? OpenWithNames::CopyOf(sPath) : NULL;
	OpenWithNames::ShownName(sName, sShown);
	MenuItem *pItem = this->pApplications->Add(sShown, this, &OpenWithMenu::OnApplication);
	pItem->SetEnabled(sKept != NULL);	//One that is not there is gray.
	if(sKept)
	{
		pItem->SetTag(sKept);
		this->sPaths[this->uCount++] = sKept;
	}
}

void OpenWithMenu::OnApplication(Component *pSender)
{
	strcpy(this->sApplication, (const char *)((MenuItem *)pSender)->Tag());
	this->Chosen.Raise(this);
}

void OpenWithMenu::OnAsk(Component *pSender)
{
	if(OpenWithDialog::Ask(this->pOwner, this->sFile, this->sApplication))
	{
		this->Chosen.Raise(this);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Spare virtual functions, so that applications that derive from these classes keep running when one is added.
void OpenWithMenu::ReservedOpenWithMenu1(void) {}
void OpenWithMenu::ReservedOpenWithMenu2(void) {}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
