////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETOOLS_FILEPROPERTIESFORM_CPP_
#define _FILETOOLS_FILEPROPERTIESFORM_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The form with the properties of files, see FilePropertiesForm.h.

    The thread and the form share a FILEFACTS. The one that is done with it last deletes it, so that the form can close at once.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"
#include "../Trash/Trash.h"

#include "FilePropertiesForm.h"
#include "Shortcut.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


struct FILEFACTS {
	volatile uint uUsers;		//The form and the thread.
	PathList Paths;
	FILECOUNT Count;

	FILEFACTS(void)
	{
		this->uUsers = 2;
		this->Count.uStop = 0;
		this->Count.uFiles = this->Count.uDirectories = this->Count.uBytes = 0;
		this->Count.bDone = false;
		this->Count.sLargest[0] = '\0';
		this->Count.uLargest = 0;
	}
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The thread:

static void ReleaseFacts(FILEFACTS *pFacts)
{
	if(AtomicAdd(&pFacts->uUsers, (uint)-1) == 1)
	{
		delete pFacts;
	}
}

static int CountThread(void *pArgument)
{
	FILEFACTS *pFacts = (FILEFACTS *)pArgument;
	FILECOUNT *pCount = &pFacts->Count;
	for(uint uPath = 0; uPath < pFacts->Paths.Count() && !pCount->uStop; uPath++)
	{
		const char *sPath = pFacts->Paths.Get(uPath);
		SYSFILEINFO Info;
		if(!FileSystem::GetFileInfo(sPath, &Info))
		{
			continue;	//It was deleted meanwhile.
		}
		if(Info.uAttributes & FILEATTRIB_DIRECTORY)
		{
			pCount->uDirectories += (pFacts->Paths.Count() > 1) ? 1 : 0;	//One alone does not contain itself.
			CountFiles(sPath, pCount);
			continue;
		}
		pCount->uFiles++;
		pCount->uBytes += Info.uSize;
	}
	pCount->bDone = !pCount->uStop;
	ReleaseFacts(pFacts);
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The form:

FilePropertiesForm::FilePropertiesForm(const PathList *pPaths)
{
	char sText[APPLICATION_MAX_PATH + 32];
	char sWhat[FILE_MAX_NAME];
	pPaths->Describe(sWhat, sizeof(sWhat));
	snprintf(sText, sizeof(sText), "Properties of %s", sWhat);
	this->SetText(sText);

	//The box is checked when all of them are hidden. A disk that can not be written, and the Trash Bin with what is in it, stay as they are.
	this->bChanged = false;
	(void)this->Paths.AddAll(pPaths->All(), pPaths->Count());
	bool bHidden = true;
	bool bFixed = false;
	for(uint uPath = 0; uPath < pPaths->Count(); uPath++)
	{
		const char *sPath = pPaths->Get(uPath);
		SYSFILEINFO Item;
		bHidden = bHidden && FileSystem::GetFileInfo(sPath, &Item) && (Item.uAttributes & FILEATTRIB_HIDDEN);
		bFixed = bFixed || FilePaths::IsReadOnly(sPath) || TrashBin::IsTrash(sPath) || TrashBin::IsInside(sPath);
	}
	this->Hidden.SetChecked(bHidden);
	this->Hidden.SetEnabled(!bFixed);

	(void)this->Tabs.Add("General");

	const char *sFirst = pPaths->Get(0);
	SYSFILEINFO Info;
	bool bCount = true;
	this->Facts.Set((pPaths->Count() == 1) ? "Name" : "Selected", sWhat);
	if(pPaths->Count() == 1 && FileSystem::GetFileInfo(sFirst, &Info))
	{
		bCount = (Info.uAttributes & FILEATTRIB_DIRECTORY) != 0;
		this->AddFile(sFirst, &Info);
	}
	else{
		FilePaths::ParentOf(sFirst, sText);
		this->Facts.Set("Location", sText);
	}
	//After "Version", which AddFile() adds.
	(void)this->Tabs.Add("Attributes");

	this->pFacts = bCount ? new FILEFACTS() : NULL;
	if(this->pFacts)
	{
		uint uId;
		(void)this->pFacts->Paths.AddAll(pPaths->All(), pPaths->Count());
		this->Update();
		if(CreateThread(CountThread, this->pFacts, &uId))
		{
			this->Clock.Start();
		}
		else{
			this->pFacts->uUsers = 1;
		}
	}
}

FilePropertiesForm::~FilePropertiesForm(void)
{
	this->Clock.Stop();
	if(this->pFacts)
	{
		(void)AtomicSwap(&this->pFacts->Count.uStop, 1);
		ReleaseFacts(this->pFacts);
	}
}

bool FilePropertiesForm::Show(Form *pOwner, const PathList *pPaths)
{
	if(!pPaths->Count())
	{
		return false;
	}
	FilePropertiesForm *pForm = new FilePropertiesForm(pPaths);
	(void)pForm->ShowDialog(pOwner);
	const bool bChanged = pForm->bChanged;
	delete pForm;
	return bChanged;
}

//"Version" is the second of three tabs, or there are two.
void FilePropertiesForm::OnTab(Component *pSender)
{
	const int iTab = this->Tabs.SelectedIndex();
	const bool bVersion = this->Tabs.Count() == 3 && iTab == 1;
	this->Facts.SetVisible(iTab == 0);
	this->VersionFacts.SetVisible(bVersion);
	this->Website.SetVisible(bVersion && this->Website.Text()[0]);
	this->Hidden.SetVisible(iTab == this->Tabs.Count() - 1);
}

void FilePropertiesForm::OnHidden(Component *pSender)
{
	for(uint uPath = 0; uPath < this->Paths.Count(); uPath++)
	{
		const char *sPath = this->Paths.Get(uPath);
		SYSFILEINFO Info;
		const bool bFound = FileSystem::GetFileInfo(sPath, &Info);
		const uint uAttributes = (Info.uAttributes & ~FILEATTRIB_HIDDEN) | (this->Hidden.Checked() ? FILEATTRIB_HIDDEN : 0);
		if(!bFound || !FileSystem::SetAttributes(sPath, uAttributes))
		{
			char sText[APPLICATION_MAX_PATH + 96];
			snprintf(sText, sizeof(sText), "Could not change %s:\n%s.", sPath, FileSystem::LastErrorText());
			MessageBox::Show(this, sText, "Properties", MB_OK, ICON_ERROR);
			return;
		}
		this->bChanged = true;
	}
}

void FilePropertiesForm::AddFile(const char *sPath, const SYSFILEINFO *pInfo)
{
	char sText[APPLICATION_MAX_PATH];
	FilePaths::TypeText(pInfo, sText, sizeof(sText));
	this->Facts.Set("Type", sText);
	FilePaths::ParentOf(sPath, sText);
	this->Facts.Set("Location", sText);
	if(!(pInfo->uAttributes & FILEATTRIB_DIRECTORY))
	{
		this->Facts.SetBytes("Size", pInfo->uSize);
		//Only applications, libraries and drivers have one.
		FILEVERSION Version;
		if(FileVersion::Read(sPath, &Version))
		{
			(void)this->Tabs.Add("Version");
			this->VersionFacts.Set("Version", Version.sNumber);
			this->VersionFacts.Set("Name", Version.sName);
			this->VersionFacts.Set("Description", Version.sDescription);
			this->VersionFacts.Set("Publisher", Version.sPublisher);
			this->Website.SetText(Version.sUrl);
		}
	}
	Application::Prefs()->FormatFileTime(&pInfo->Created, sText, sizeof(sText));
	this->Facts.Set("Created", sText);
	Application::Prefs()->FormatFileTime(&pInfo->Modified, sText, sizeof(sText));
	this->Facts.Set("Modified", sText);
	const bool bReadOnly = (pInfo->uAttributes & FILEATTRIB_READONLY) != 0;
	this->Facts.Set("Can be changed", bReadOnly ? "No, read-only" : FilePaths::IsReadOnly(sPath) ? "No, its disk is read-only" : "Yes");
	if(TrashBin::IsInside(sPath))
	{
		TrashList Items;
		(void)TrashBin::List(&Items);
		const TRASHITEM *pItem = Items.Find(sPath);
		if(pItem)
		{
			FilePaths::ParentOf(pItem->sOriginal, sText);
			this->Facts.Set("Original location", sText);
			Application::Prefs()->FormatFileTime(&pItem->Deleted, sText, sizeof(sText));
			this->Facts.Set("Deleted", sText);
		}
	}
	if(FilePaths::IsShortcut(sPath) && !(pInfo->uAttributes & FILEATTRIB_DIRECTORY))
	{
		this->AddShortcut(sPath);
	}
}

void FilePropertiesForm::AddShortcut(const char *sPath)
{
	char sError[APPLICATION_MAX_PATH + 32];
	Shortcut *pShortcut = new Shortcut();
	if(!pShortcut->Load(sPath, sError, sizeof(sError)))
	{
		this->Facts.Set("Opens", sError);
		delete pShortcut;
		return;
	}
	if(pShortcut->sFile[0])
	{
		this->Facts.Set("Opens", pShortcut->sFile);
	}
	if(pShortcut->sApplication[0])
	{
		this->Facts.Set(pShortcut->sFile[0] ? "With" : "Opens", pShortcut->sApplication);
	}
	if(pShortcut->sArguments && pShortcut->sArguments[0])
	{
		this->Facts.Set("Arguments", pShortcut->sArguments);
	}
	if(pShortcut->sDirectory[0])
	{
		this->Facts.Set("Starts in", pShortcut->sDirectory);
	}
	delete pShortcut;
}

void FilePropertiesForm::Update(void)
{
	const FILECOUNT *pCount = &this->pFacts->Count;
	const bool bDone = pCount->bDone;	//Before the rest: then that is complete.
	char sFiles[32];
	char sDirectories[32];
	char sText[96];
	CountText(sFiles, sizeof(sFiles), pCount->uFiles);
	CountText(sDirectories, sizeof(sDirectories), pCount->uDirectories);
	snprintf(sText, sizeof(sText), "%s %s, %s %s%s", sFiles, (pCount->uFiles == 1) ? "file" : "files", sDirectories,
		(pCount->uDirectories == 1) ? "directory" : "directories", bDone ? "" : " (counting...)");
	this->Facts.Set("Contains", sText);
	this->Facts.SetBytes("Size", pCount->uBytes);
	if(bDone)
	{
		this->Clock.Stop();
	}
}

void FilePropertiesForm::OnTimer(Component *pSender)
{
	this->Update();
}

void FilePropertiesForm::OnClose(Component *pSender)
{
	this->Close();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Spare virtual functions, so that applications that derive from these classes keep running when one is added.
void FilePropertiesForm::ReservedFilePropertiesForm1(void) {}
void FilePropertiesForm::ReservedFilePropertiesForm2(void) {}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
