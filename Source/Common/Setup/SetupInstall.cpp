////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SETUP_SETUPINSTALL_CPP_
#define _SETUP_SETUPINSTALL_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Installing a setup file, see Setup.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"
#include "../Text/Text.h"
#include "../Zip/ZipReader.h"

#include "SetupFiles.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//What one installation has at hand.
typedef struct _tag_Installation {
	char sDirectory[APPLICATION_MAX_PATH];
	char sLog[APPLICATION_MAX_PATH];
	SetupActions Old;		//Of the version that was there.
	SetupActions New;		//Of this one.
	File Log;				//Each action is added when it is done.
	char *sWhy;
} INSTALLATION;

static const char *TextOf(const DataNode *pItem, const char *sName)
{
	const DataNode *pNode = pItem ? pItem->Child(sName) : NULL;
	return pNode ? pNode->Text() : NULL;
}

SetupPackage::SetupPackage(void)
{
	this->pZip = new ZipReader();
	this->pManifest = new DataDocument();
	memset(&this->About, 0, sizeof(this->About));
	this->sRunAfter[0] = '\0';
	this->sReadme[0] = '\0';
	this->sLicense = NULL;
	this->uLicense = 0;
	this->sInstalled[0] = '\0';
	this->bOptional = false;
}

SetupPackage::~SetupPackage(void)
{
	delete this->pZip;
	delete this->pManifest;
	free(this->sLicense);
}

//The whole file, with a zero at the end. NULL if it can not be read, or is too large.
static char *ReadText(const char *sPath, uint *pLength)
{
	File Input(sPath, FILE_READ);
	if(!Input.IsOpen() || Input.Size() > SETUP_LICENSE_MAX)
	{
		return NULL;
	}
	const uint uSize = (uint)Input.Size();
	char *sText = (char *)malloc(uSize + 1);
	if(sText && Input.Read(sText, uSize) != uSize)
	{
		free(sText);
		return NULL;
	}
	if(sText)
	{
		sText[uSize] = '\0';
		*pLength = uSize;
	}
	return sText;
}

bool SetupPackage::Open(const char *sPath, char *sWhy)
{
	sWhy[0] = '\0';
	if(this->pZip->Open(sPath) != ZIP_OK)
	{
		snprintf(sWhy, SETUP_WHY_SIZE, "%s is not a setup file: %s.", sPath, this->pZip->ErrorText());
		return false;
	}

	//The manifest and the license are read from copies in a directory of their own next to the applications, as the setup file can be on
	//	a CD.
	char sTemporary[APPLICATION_MAX_PATH];
	char sBeside[APPLICATION_MAX_PATH];
	Setup::DirectoryOf("Explore\\Setup", sBeside);
	bool bRead = false;
	bool bLicense = true;
	ZIPENTRY *pEntry = (ZIPENTRY *)malloc(sizeof(ZIPENTRY));
	for(uint uIndex = 0; pEntry && uIndex < this->pZip->Count(); uIndex++)
	{
		if(!this->pZip->GetEntry(uIndex, pEntry))
		{
			continue;
		}
		const bool bManifest = strcmpi(pEntry->sName, SETUP_MANIFEST) == 0;
		if((bManifest || strcmpi(pEntry->sName, SETUP_LICENSE) == 0)
			&& FileSystem::MakeTemporary(sBeside, sTemporary) && FileSystem::CreateDirectory(sTemporary))
		{
			char sCopy[APPLICATION_MAX_PATH];
			snprintf(sCopy, sizeof(sCopy), "%s\\%s", sTemporary, pEntry->sName);
			const bool bExtracted = this->pZip->Extract(uIndex, sTemporary) == ZIP_OK;
			if(bManifest)
			{
				bRead = bExtracted && this->pManifest->Load(sCopy, DATA_FORMAT_YAML);
			}
			else{
				free(this->sLicense);
				this->sLicense = bExtracted ? ReadText(sCopy, &this->uLicense) : NULL;
				bLicense = this->sLicense != NULL;
			}
			(void)FileSystem::DeleteTree(sTemporary);
		}
	}
	free(pEntry);
	const DataNode *pRoot = bRead ? this->pManifest->Root() : NULL;
	const char *sName = TextOf(pRoot, "name");
	//A license that can not be shown is not skipped.
	if(!sName || !SetupFiles::ValidName(sName) || !bLicense)
	{
		snprintf(sWhy, SETUP_WHY_SIZE, "%s is not a setup file, or it is damaged.", sPath);
		return false;
	}
	const char *sVersion = TextOf(pRoot, "version");
	const char *sPublisher = TextOf(pRoot, "publisher");
	const char *sWebsite = TextOf(pRoot, "website");
	snprintf(this->About.sName, sizeof(this->About.sName), "%s", sName);
	snprintf(this->About.sVersion, sizeof(this->About.sVersion), "%s", sVersion ? sVersion : "");
	snprintf(this->About.sPublisher, sizeof(this->About.sPublisher), "%s", sPublisher ? sPublisher : "");
	snprintf(this->About.sWebsite, sizeof(this->About.sWebsite), "%s", sWebsite ? sWebsite : "");

	const char *sRun = TextOf(pRoot, "run_after");
	if(sRun && SetupFiles::ValidTarget(sRun))
	{
		char sDirectory[APPLICATION_MAX_PATH];
		Setup::DirectoryOf(sName, sDirectory);
		snprintf(this->sRunAfter, sizeof(this->sRunAfter), "%s\\%s", sDirectory, sRun);
	}
	const char *sReadme = TextOf(pRoot, "readme");
	if(sReadme && SetupFiles::ValidTarget(sReadme))
	{
		char sDirectory[APPLICATION_MAX_PATH];
		Setup::DirectoryOf(sName, sDirectory);
		snprintf(this->sReadme, sizeof(this->sReadme), "%s\\%s", sDirectory, sReadme);
	}
	const DataNode *pList = pRoot->Child("shortcuts");
	for(const DataNode *pItem = pList ? pList->First() : NULL; pItem; pItem = pItem->Next())
	{
		this->bOptional = this->bOptional || TextOf(pItem, "optional") != NULL;
	}

	SETUPINSTALLED *pInstalled;
	uint uCount;
	if(!Setup::ListInstalled(&pInstalled, &uCount, sWhy))
	{
		return false;
	}
	this->sInstalled[0] = '\0';
	for(uint uIndex = 0; uIndex < uCount; uIndex++)
	{
		if(strcmpi(pInstalled[uIndex].Info.sName, sName) == 0)
		{
			snprintf(this->sInstalled, sizeof(this->sInstalled), "%s", pInstalled[uIndex].Info.sVersion);
		}
	}
	free(pInstalled);
	return true;
}

//After it was done: into the list, and into the file.
static bool Record(INSTALLATION *pInstall, uint uKind, const char *sPath)
{
	if(!pInstall->New.Add(uKind, sPath))
	{
		snprintf(pInstall->sWhy, SETUP_WHY_SIZE, "There is not enough memory.");
		return false;
	}
	if(!pInstall->Log.IsOpen() || pInstall->Old.Find(sPath) >= 0)
	{
		return true;
	}
	DataText Text;
	Text.Init();
	const bool bOk = SetupFiles::AddAction(&Text, uKind, sPath) && pInstall->Log.Write(Text.sText, Text.uLength) == Text.uLength;
	Text.Free();
	if(!bOk)
	{
		snprintf(pInstall->sWhy, SETUP_WHY_SIZE, "%s can not be written.", pInstall->sLog);
	}
	return bOk;
}

//Makes the directories that sFile is in and that are not there, from the disk on.
static bool MakeDirectories(INSTALLATION *pInstall, const char *sFile)
{
	char sPath[APPLICATION_MAX_PATH];
	snprintf(sPath, sizeof(sPath), "%s", sFile);
	for(uint uChar = 3; sPath[uChar]; uChar++)
	{
		if(sPath[uChar] != '\\')
		{
			continue;
		}
		sPath[uChar] = '\0';
		if(!SetupFiles::IsDirectory(sPath))
		{
			if(!FileSystem::CreateDirectory(sPath))
			{
				snprintf(pInstall->sWhy, SETUP_WHY_SIZE, "%s could not be made: %s.", sPath, FileSystem::LastErrorText());
				return false;
			}
			//The one of the application is made before there is a log, it is deleted when it is empty.
			if(strcmpi(sPath, pInstall->sDirectory) != 0 && !Record(pInstall, SETUP_DIRECTORY, sPath))
			{
				return false;
			}
		}
		sPath[uChar] = '\\';
	}
	return true;
}

static bool IsKept(const DataDocument *pManifest, const char *sTarget)
{
	const DataNode *pList = pManifest->Find("keep");
	for(const DataNode *pItem = pList ? pList->First() : NULL; pItem; pItem = pItem->Next())
	{
		if(pItem->Text() && strcmpi(pItem->Text(), sTarget) == 0)
		{
			return true;
		}
	}
	return false;
}

static bool AddShortcut(INSTALLATION *pInstall, const DataNode *pItem)
{
	const char *sPlace = TextOf(pItem, "place");
	const char *sName = TextOf(pItem, "name");
	const char *sApplication = TextOf(pItem, "application");
	const char *sMenu = TextOf(pItem, "menu");
	if(!sPlace || !sName || !sApplication || !SetupFiles::ValidName(sName) || (sMenu && sMenu[0] && !SetupFiles::ValidTarget(sMenu)))
	{
		return true;
	}
	const char *sPlaceDirectory = (strcmp(sPlace, "desktop") == 0) ? "Contents" : (strcmp(sPlace, "taskbar") == 0) ? "Taskbar" : "Menu";
	const bool bMenu = strcmp(sPlace, "task_menu") == 0 && sMenu && sMenu[0];
	char sExplore[APPLICATION_MAX_PATH];
	char sPath[APPLICATION_MAX_PATH];
	SetupFiles::ExploreDirectory(sExplore);
	snprintf(sPath, sizeof(sPath), "%s\\%s%s%s\\%s.lnk", sExplore, sPlaceDirectory, bMenu ? "\\" : "", bMenu ? sMenu : "", sName);
	//One of the same name that this setup did not make stays.
	if(SetupFiles::Exists(sPath) && pInstall->Old.Find(sPath) < 0)
	{
		return true;
	}

	//A file of the application, or else a name that is found like any other.
	char sTarget[APPLICATION_MAX_PATH];
	snprintf(sTarget, sizeof(sTarget), "%s\\%s", pInstall->sDirectory, sApplication);
	if(!SetupFiles::Exists(sTarget))
	{
		snprintf(sTarget, sizeof(sTarget), "%s", sApplication);
	}
	//An icon of its own is a file of the application too.
	const char *sIcon = TextOf(pItem, "icon");
	char sIconPath[APPLICATION_MAX_PATH] = "";
	if(sIcon)
	{
		snprintf(sIconPath, sizeof(sIconPath), "%s\\%s", pInstall->sDirectory, sIcon);
		if(!SetupFiles::Exists(sIconPath))
		{
			snprintf(sIconPath, sizeof(sIconPath), "%s", sIcon);
		}
	}
	DataText Text;
	Text.Init();
	bool bOk = SetupFiles::AddKey(&Text, "name: ", sName) && SetupFiles::AddKey(&Text, "icon: ", sIconPath) && SetupFiles::AddKey(&Text, "application: ", sTarget)
		&& SetupFiles::AddKey(&Text, "arguments: ", TextOf(pItem, "arguments"))
		&& SetupFiles::AddKey(&Text, "directory: ", pInstall->sDirectory) && MakeDirectories(pInstall, sPath);
	if(bOk && !SetupFiles::WriteText(sPath, &Text))
	{
		snprintf(pInstall->sWhy, SETUP_WHY_SIZE, "%s could not be written.", sPath);
		bOk = false;
	}
	Text.Free();
	return bOk && Record(pInstall, SETUP_FILE, sPath);
}

//The files and shortcuts.
static bool Copy(INSTALLATION *pInstall, ZipReader *pZip, const DataDocument *pManifest, bool bOptional, SETUPPROGRESS Progress, void *pUser)
{
	ZIPENTRY *pEntry = (ZIPENTRY *)malloc(sizeof(ZIPENTRY));
	bool bOk = pEntry != NULL;
	for(uint uIndex = 0; uIndex < pZip->Count() && bOk; uIndex++)
	{
		char sPath[APPLICATION_MAX_PATH];
		if(!pZip->GetEntry(uIndex, pEntry) || pEntry->bDirectory || strcmpi(pEntry->sName, SETUP_MANIFEST) == 0
			|| strcmpi(pEntry->sName, SETUP_LICENSE) == 0)
		{
			continue;
		}
		if(!pEntry->bValidName || !SetupFiles::ValidTarget(pEntry->sName))
		{
			snprintf(pInstall->sWhy, SETUP_WHY_SIZE, "The setup file has a file with a name that is not valid.");
			bOk = false;
			break;
		}
		if(Progress && !Progress(pUser, pEntry->sName, uIndex, pZip->Count()))
		{
			snprintf(pInstall->sWhy, SETUP_WHY_SIZE, "It was canceled.");
			bOk = false;
			break;
		}
		snprintf(sPath, sizeof(sPath), "%s\\%s", pInstall->sDirectory, pEntry->sName);
		const bool bKeep = IsKept(pManifest, pEntry->sName);
		bOk = MakeDirectories(pInstall, sPath);
		if(bOk && !(bKeep && SetupFiles::Exists(sPath)) && pZip->Extract(uIndex, pInstall->sDirectory) != ZIP_OK)
		{
			snprintf(pInstall->sWhy, SETUP_WHY_SIZE, "%s could not be written: %s.", sPath, pZip->ErrorText());
			(void)FileSystem::DeleteFile(sPath);
			bOk = false;
		}
		bOk = bOk && Record(pInstall, bKeep ? SETUP_KEPT : SETUP_FILE, sPath);
	}
	free(pEntry);

	const DataNode *pList = pManifest->Find("shortcuts");
	for(const DataNode *pItem = pList ? pList->First() : NULL; pItem && bOk; pItem = pItem->Next())
	{
		if(bOptional || !TextOf(pItem, "optional"))
		{
			bOk = AddShortcut(pInstall, pItem);
		}
	}
	return bOk;
}

//The entry of the application in the list, in place of one that was there.
static bool AddToList(INSTALLATION *pInstall, const SETUPINFO *pInfo)
{
	SETUPINSTALLED *pList;
	uint uCount;
	if(!Setup::ListInstalled(&pList, &uCount, pInstall->sWhy))
	{
		return false;
	}
	SETUPINSTALLED *pNew = (SETUPINSTALLED *)realloc(pList, (uCount + 1) * sizeof(SETUPINSTALLED));
	if(!pNew)
	{
		free(pList);
		snprintf(pInstall->sWhy, SETUP_WHY_SIZE, "There is not enough memory.");
		return false;
	}
	uint uPlace = 0;
	while(uPlace < uCount && strcmpi(pNew[uPlace].Info.sName, pInfo->sName) != 0)
	{
		uPlace++;
	}
	pNew[uPlace].Info = *pInfo;
	strcpy(pNew[uPlace].sUninstall, pInstall->sLog);
	const bool bOk = SetupFiles::WriteInstalled(pNew, (uPlace == uCount) ? uCount + 1 : uCount);
	free(pNew);
	if(!bOk)
	{
		snprintf(pInstall->sWhy, SETUP_WHY_SIZE, "The list of installed applications could not be written.");
	}
	return bOk;
}

//Takes back a new installation, the last thing first. What a removal had left stays.
static void Undo(INSTALLATION *pInstall, const SETUPINFO *pInfo)
{
	pInstall->Log.Close();
	for(uint uDone = 0; uDone < pInstall->New.Count(); uDone++)
	{
		const SETUPACTION *pAction = pInstall->New.Get(pInstall->New.Count() - 1 - uDone);
		if(pInstall->Old.Find(pAction->sPath) >= 0)
		{
			continue;
		}
		if(pAction->uKind == SETUP_DIRECTORY)
		{
			(void)FileSystem::DeleteDirectory(pAction->sPath);
		}
		else{
			(void)FileSystem::DeleteFile(pAction->sPath);
		}
	}
	if(pInstall->Old.Count())
	{
		(void)SetupFiles::WriteActions(pInstall->sLog, pInfo, &pInstall->Old);
		return;
	}
	(void)FileSystem::DeleteFile(pInstall->sLog);
	(void)FileSystem::DeleteDirectory(pInstall->sDirectory);
}

bool SetupPackage::Install(bool bOptional, SETUPPROGRESS Progress, void *pUser, char *sWhy)
{
	sWhy[0] = '\0';
	INSTALLATION *pInstall = new INSTALLATION();
	pInstall->sWhy = sWhy;
	Setup::DirectoryOf(this->About.sName, pInstall->sDirectory);
	snprintf(pInstall->sLog, sizeof(pInstall->sLog), "%s\\" SETUP_UNINSTALL_FILE, pInstall->sDirectory);

	//Never over an application that no setup installed, like those that come with TediOS.
	char sBeside[APPLICATION_MAX_PATH];
	snprintf(sBeside, sizeof(sBeside), "%s.bxe", pInstall->sDirectory);
	const bool bOwn = SetupFiles::Exists(pInstall->sLog);		//A setup made the directory.
	const bool bUpgrade = bOwn && this->sInstalled[0];
	bool bOk = false;
	if(!bOwn && (SetupFiles::Exists(pInstall->sDirectory) || SetupFiles::Exists(sBeside)))
	{
		snprintf(sWhy, SETUP_WHY_SIZE, "There is an application or directory with the name %s that no setup installed.", this->About.sName);
	}
	else if(SetupFiles::IsRunning(pInstall->sDirectory))
	{
		snprintf(sWhy, SETUP_WHY_SIZE, "%s is running. Exit it first.", this->About.sName);
	}
	else if(bOwn && !SetupFiles::ReadActions(pInstall->sLog, &pInstall->Old))
	{
		snprintf(sWhy, SETUP_WHY_SIZE, "%s can not be read.", pInstall->sLog);
	}
	else if(!SetupFiles::IsDirectory(pInstall->sDirectory) && !FileSystem::CreateDirectory(pInstall->sDirectory))
	{
		snprintf(sWhy, SETUP_WHY_SIZE, "%s could not be made: %s.", pInstall->sDirectory, FileSystem::LastErrorText());
	}
	else{
		//Written anew, so that there is a log from the first file on. A new version keeps what the old one had in it.
		bOk = SetupFiles::WriteActions(pInstall->sLog, &this->About, &pInstall->Old)
			&& pInstall->Log.Open(pInstall->sLog, FILE_WRITE) && pInstall->Log.Seek(pInstall->Log.Size());
		if(!bOk)
		{
			snprintf(sWhy, SETUP_WHY_SIZE, "%s can not be written.", pInstall->sLog);
		}
		bOk = bOk && Copy(pInstall, this->pZip, this->pManifest, bOptional, Progress, pUser) && AddToList(pInstall, &this->About);
		pInstall->Log.Close();
		if(bOk && bUpgrade)
		{
			//What the old version had and this one has not is deleted. Directories stay in the log as long as they are there.
			for(uint uIndex = 0; uIndex < pInstall->Old.Count() && bOk; uIndex++)
			{
				const SETUPACTION *pAction = pInstall->Old.Get(uIndex);
				if(pInstall->New.Find(pAction->sPath) >= 0)
				{
					continue;
				}
				if(pAction->uKind == SETUP_FILE && SetupFiles::MayTouch(pAction->sPath, pInstall->sDirectory))
				{
					(void)FileSystem::DeleteFile(pAction->sPath);
				}
				else if(pAction->uKind != SETUP_DIRECTORY)
				{
					bOk = pInstall->New.Add(pAction->uKind, pAction->sPath);
				}
			}
			SetupFiles::DeleteEmpty(&pInstall->Old, pInstall->sDirectory);
			for(uint uIndex = 0; uIndex < pInstall->Old.Count() && bOk; uIndex++)
			{
				const SETUPACTION *pAction = pInstall->Old.Get(uIndex);
				if(pAction->uKind == SETUP_DIRECTORY && SetupFiles::IsDirectory(pAction->sPath))
				{
					bOk = pInstall->New.Add(SETUP_DIRECTORY, pAction->sPath);
				}
			}
			bOk = bOk && SetupFiles::WriteActions(pInstall->sLog, &this->About, &pInstall->New);
		}
		if(!bOk && !bUpgrade)
		{
			Undo(pInstall, &this->About);
		}
	}
	delete pInstall;
	return bOk;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
