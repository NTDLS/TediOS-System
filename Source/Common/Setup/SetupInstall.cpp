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
#include "../Associations/FileAssociations.h"
#include "../FileTools/AppMenus.h"
#include "../FileTools/TaskPins.h"
#include "../StartupFile/StartupFile.h"

#include "SetupFiles.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Below the directory of the application, where a file is unpacked before it replaces the one that is there.
#define STAGING_DIRECTORY	"$new"

//What one installation has at hand.
typedef struct _tag_Installation {
	char sDirectory[APPLICATION_MAX_PATH];
	char sLog[APPLICATION_MAX_PATH];
	SetupActions Old;		//Of the version that was there.
	SetupActions New;		//Of this one.
	File Log;				//Each action is added when it is done.
	char *sWhy;
	const DataDocument *pManifest;
	const SetupActions *pReplace;	//The files that may be replaced, of those of "replace: ask".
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
	this->pReplace = new SetupActions();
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
	delete this->pReplace;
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
	if(!pInstall->Log.IsOpen() || pInstall->Old.Find(sPath, uKind) >= 0)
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

//Is the file of the setup in the list sList of the manifest?
static bool IsListed(const DataDocument *pManifest, const char *sList, const char *sTarget)
{
	const DataNode *pList = pManifest->Find(sList);
	for(const DataNode *pItem = pList ? pList->First() : NULL; pItem; pItem = pItem->Next())
	{
		if(pItem->Text() && strcmpi(pItem->Text(), sTarget) == 0)
		{
			return true;
		}
	}
	return false;
}

//Where the file sEntry of the setup goes. sOut must have room for APPLICATION_MAX_PATH.
static void TargetOf(const char *sEntry, const char *sDirectory, char *sOut)
{
	if(strnicmp(sEntry, SETUP_SYSTEM_PREFIX, strlen(SETUP_SYSTEM_PREFIX)) == 0)
	{
		snprintf(sOut, APPLICATION_MAX_PATH, "%c:\\%s", SetupFiles::BootDisk(), sEntry + strlen(SETUP_SYSTEM_PREFIX));
	}
	else{
		snprintf(sOut, APPLICATION_MAX_PATH, "%s\\%s", sDirectory, sEntry);
	}
}

//Is sNew a newer file than sOld? By their versions, and without them by when they were changed, which a setup file has to 2 seconds.
static bool IsNewer(const char *sNew, const char *sOld)
{
	FILEVERSION New;
	FILEVERSION Old;
	if(FileVersion::Read(sNew, &New) && FileVersion::Read(sOld, &Old))
	{
		return FileVersion::Compare(New.sNumber, Old.sNumber) > 0;
	}
	SYSFILEINFO NewInfo;
	SYSFILEINFO OldInfo;
	if(!FileSystem::GetFileInfo(sNew, &NewInfo) || !FileSystem::GetFileInfo(sOld, &OldInfo))
	{
		return false;
	}
	const SYSFILETIME &A = NewInfo.Modified;
	const SYSFILETIME &B = OldInfo.Modified;
	const ui64 uNew = ((((ui64)A.uYear * 13 + A.uMonth) * 32 + A.uDay) * 24 + A.uHour) * 3600 + A.uMinute * 60 + A.uSecond;
	const ui64 uOld = ((((ui64)B.uYear * 13 + B.uMonth) * 32 + B.uDay) * 24 + B.uHour) * 3600 + B.uMinute * 60 + B.uSecond;
	return uNew > uOld + 2;
}

//Puts the file of the setup where it goes, unless one is there that "replace:" says to leave. It is unpacked below sStaging first.
static bool Place(INSTALLATION *pInstall, ZipReader *pZip, uint uIndex, const char *sEntry, const char *sPath)
{
	const bool bThere = SetupFiles::Exists(sPath);
	if(bThere && (IsListed(pInstall->pManifest, "never", sEntry)
		|| (IsListed(pInstall->pManifest, "ask", sEntry) && pInstall->pReplace->Find(sPath) < 0)))
	{
		return true;
	}
	const bool bShared = strnicmp(sEntry, SETUP_SYSTEM_PREFIX, strlen(SETUP_SYSTEM_PREFIX)) == 0;
	char sUnpack[APPLICATION_MAX_PATH];
	char sStaged[APPLICATION_MAX_PATH];
	snprintf(sUnpack, sizeof(sUnpack), "%s%s", pInstall->sDirectory, (bShared || !bThere) ? "" : "\\" STAGING_DIRECTORY);
	snprintf(sStaged, sizeof(sStaged), "%s\\%s", sUnpack, sEntry);
	if(pZip->Extract(uIndex, sUnpack) != ZIP_OK)
	{
		snprintf(pInstall->sWhy, SETUP_WHY_SIZE, "%s could not be written: %s.", sPath, pZip->ErrorText());
		return false;
	}
	if(strcmpi(sStaged, sPath) == 0)
	{
		return true;
	}
	if(bThere && IsListed(pInstall->pManifest, "newer", sEntry) && !IsNewer(sStaged, sPath))
	{
		(void)FileSystem::DeleteFile(sStaged);
		return true;
	}
	if(!FileSystem::Replace(sStaged, sPath))
	{
		snprintf(pInstall->sWhy, SETUP_WHY_SIZE, "%s could not be written: %s.", sPath, FileSystem::LastErrorText());
		return false;
	}
	return true;
}

//Pins the shortcut sPath to the Task menu. With a full Task menu it is left unpinned.
static bool AddPin(INSTALLATION *pInstall, const char *sPath)
{
	//One that the user unpinned since the version before stays so.
	if(pInstall->Old.Find(sPath, SETUP_PIN) < 0 && !TaskPins::Pin(sPath))
	{
		return true;
	}
	return Record(pInstall, SETUP_PIN, sPath);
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
	const char *sPlaceDirectory = (strcmp(sPlace, "desktop") == 0) ? "Desktop" : (strcmp(sPlace, "taskbar") == 0) ? "Taskbar" : "TaskMenu";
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
	return bOk && Record(pInstall, SETUP_FILE, sPath) && (!TextOf(pItem, "pinned") || AddPin(pInstall, sPath));
}

//A file that goes outside the directory of the application, to sRelative on the disk that TightOS started from. It is unpacked in the directory of
//	the application first. One that was there and that no setup brought is replaced, and stays when the application is removed.
static bool CopyShared(INSTALLATION *pInstall, ZipReader *pZip, uint uIndex, const char *sEntry, bool bKeep, const char *sName)
{
	char sPath[APPLICATION_MAX_PATH];
	TargetOf(sEntry, pInstall->sDirectory, sPath);
	const bool bThere = SetupFiles::Exists(sPath);
	if(bThere && bKeep)
	{
		return true;
	}
	//A kept file is never taken away. One that is left as it is stays ours if a setup brought it.
	const bool bOurs = !bKeep && (!bThere || pInstall->Old.Find(sPath, SETUP_SHARED) >= 0 || SetupFiles::UsedByOthers(sPath, sName));
	if(!MakeDirectories(pInstall, sPath) || !Place(pInstall, pZip, uIndex, sEntry, sPath))
	{
		return false;
	}
	return !bOurs || Record(pInstall, SETUP_SHARED, sPath);
}

//The files and shortcuts.
static bool Copy(INSTALLATION *pInstall, ZipReader *pZip, const DataDocument *pManifest, bool bOptional, const char *sName,
	SETUPPROGRESS Progress, void *pUser)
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
		const bool bShared = strnicmp(pEntry->sName, SETUP_SYSTEM_PREFIX, strlen(SETUP_SYSTEM_PREFIX)) == 0;
		//Without the "$system" of what goes outside, its path from the disk.
		if(Progress && !Progress(pUser, pEntry->sName + (bShared ? strlen(SETUP_SYSTEM_PREFIX) - 1 : 0), uIndex, pZip->Count()))
		{
			snprintf(pInstall->sWhy, SETUP_WHY_SIZE, "It was canceled.");
			bOk = false;
			break;
		}
		if(bShared)
		{
			bOk = CopyShared(pInstall, pZip, uIndex, pEntry->sName, IsListed(pManifest, "keep", pEntry->sName), sName);
			continue;
		}
		snprintf(sPath, sizeof(sPath), "%s\\%s", pInstall->sDirectory, pEntry->sName);
		const bool bKeep = IsListed(pManifest, "keep", pEntry->sName);
		const bool bNew = !SetupFiles::Exists(sPath);
		bOk = MakeDirectories(pInstall, sPath);
		if(bOk && !(bKeep && !bNew) && !Place(pInstall, pZip, uIndex, pEntry->sName, sPath))
		{
			if(bNew)
			{
				(void)FileSystem::DeleteFile(sPath);
			}
			bOk = false;
		}
		bOk = bOk && Record(pInstall, bKeep ? SETUP_KEPT : SETUP_FILE, sPath);
	}
	free(pEntry);
	//Where the files for outside were unpacked, empty by now unless something failed.
	char sStaging[APPLICATION_MAX_PATH];
	snprintf(sStaging, sizeof(sStaging), "%s\\%.*s", pInstall->sDirectory, (int)strlen(SETUP_SYSTEM_PREFIX) - 1, SETUP_SYSTEM_PREFIX);
	if(SetupFiles::IsDirectory(sStaging))
	{
		(void)FileSystem::DeleteTree(sStaging);
	}
	snprintf(sStaging, sizeof(sStaging), "%s\\" STAGING_DIRECTORY, pInstall->sDirectory);
	if(SetupFiles::IsDirectory(sStaging))
	{
		(void)FileSystem::DeleteTree(sStaging);
	}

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

//A file of the application when there is one with this path in it, or else the text as it is.
static void Resolve(INSTALLATION *pInstall, const char *sText, char *sOut)
{
	snprintf(sOut, APPLICATION_MAX_PATH, "%s\\%s", pInstall->sDirectory, sText);
	if(!SetupFiles::ValidTarget(sText) || !SetupFiles::Exists(sOut))
	{
		snprintf(sOut, APPLICATION_MAX_PATH, "%s", sText);
	}
}

//"application:" of an item, or else the application with the name of the setup.
static void ApplicationOf(INSTALLATION *pInstall, const DataNode *pItem, const char *sName, char *sOut)
{
	const char *sApplication = TextOf(pItem, "application");
	char sOwn[SETUP_TEXT_SIZE + 8];
	snprintf(sOwn, sizeof(sOwn), "%s.bxe", sName);
	Resolve(pInstall, sApplication ? sApplication : sOwn, sOut);
}

static bool AddAssociation(INSTALLATION *pInstall, const DataNode *pItem, const char *sName)
{
	char sApplication[APPLICATION_MAX_PATH];
	char sSmall[APPLICATION_MAX_PATH] = "";
	char sLarge[APPLICATION_MAX_PATH] = "";
	char sWhy[ASSOCIATIONS_WHY_SIZE];
	ApplicationOf(pInstall, pItem, sName, sApplication);
	const DataNode *pIcon = pItem->Child("icon");
	const DataNode *pFirst = FileAssociations::FirstValue(pIcon);
	if(pFirst && pFirst->Text())
	{
		Resolve(pInstall, pFirst->Text(), sSmall);
		const DataNode *pSecond = FileAssociations::NextValue(pIcon, pFirst);
		if(pSecond && pSecond->Text())
		{
			Resolve(pInstall, pSecond->Text(), sLarge);
		}
	}
	const DataNode *pExtensions = pItem->Child("extensions");
	bool bOk = true;
	for(const DataNode *pValue = FileAssociations::FirstValue(pExtensions); pValue && bOk; pValue = FileAssociations::NextValue(pExtensions, pValue))
	{
		if(!pValue->Text())
		{
			continue;
		}
		char sFile[FILE_MAX_NAME];
		char sValue[FILE_MAX_NAME + APPLICATION_MAX_PATH];
		snprintf(sFile, sizeof(sFile), "x.%s", pValue->Text());
		snprintf(sValue, sizeof(sValue), "%s|%s", pValue->Text(), sApplication);
		bOk = FileAssociations::SetDefault(sFile, sApplication, sWhy) && Record(pInstall, SETUP_ASSOCIATION, sValue);
		if(bOk && sSmall[0])
		{
			snprintf(sValue, sizeof(sValue), "%s|%s", pValue->Text(), sSmall);
			bOk = FileAssociations::AddIcon(pValue->Text(), sSmall, sLarge[0] ? sLarge : NULL, sWhy) && Record(pInstall, SETUP_ICON, sValue);
		}
		if(!bOk && !pInstall->sWhy[0])
		{
			snprintf(pInstall->sWhy, SETUP_WHY_SIZE, "%s", sWhy);
		}
	}
	return bOk;
}

//The words of a value or a list, with sBetween.
static void Join(const DataNode *pNode, char *sOut, uint uSize)
{
	uint uLength = 0;
	sOut[0] = '\0';
	for(const DataNode *pValue = FileAssociations::FirstValue(pNode); pValue && uLength < uSize; pValue = FileAssociations::NextValue(pNode, pValue))
	{
		uLength += snprintf(sOut + uLength, uSize - uLength, "%s%s", uLength ? ", " : "", pValue->Text() ? pValue->Text() : "");
	}
}

static bool IsTrue(const char *sValue)
{
	return sValue && (strcmpi(sValue, "true") == 0 || strcmpi(sValue, "yes") == 0);
}

typedef struct _tag_Menu_Item {
	char sApplication[APPLICATION_MAX_PATH];
	char sExtensions[256];
} MENUITEM;

//The items of each application are registered together.
static bool AddMenus(INSTALLATION *pInstall, const DataNode *pList, const char *sName)
{
	MENUITEM *pKept = (MENUITEM *)calloc(APPMENU_MAX_ITEMS, sizeof(MENUITEM));
	AppMenuItem *pItems = (AppMenuItem *)calloc(APPMENU_MAX_ITEMS, sizeof(AppMenuItem));
	const DataNode *pNodes[APPMENU_MAX_ITEMS];
	uint uCount = 0;
	bool bOk = pKept && pItems;
	for(const DataNode *pNode = pList->First(); pNode && bOk && uCount < APPMENU_MAX_ITEMS; pNode = pNode->Next())
	{
		ApplicationOf(pInstall, pNode, sName, pKept[uCount].sApplication);
		Join(pNode->Child("extensions"), pKept[uCount].sExtensions, sizeof(pKept[uCount].sExtensions));
		pNodes[uCount++] = pNode;
	}
	for(uint uFirst = 0; uFirst < uCount && bOk; uFirst++)
	{
		const char *sApplication = pKept[uFirst].sApplication;
		uint uSame = 0;
		while(strcmpi(pKept[uSame].sApplication, sApplication) != 0)
		{
			uSame++;
		}
		if(uSame != uFirst)
		{
			continue;	//Registered with the first one.
		}
		uint uItems = 0;
		for(uint uIndex = uFirst; uIndex < uCount; uIndex++)
		{
			if(strcmpi(pKept[uIndex].sApplication, sApplication) != 0)
			{
				continue;
			}
			const DataNode *pNode = pNodes[uIndex];
			const DataNode *pFor = pNode->Child("for");
			AppMenuItem *pItem = &pItems[uItems++];
			pItem->sText = TextOf(pNode, "text");
			pItem->uFor = 0;
			for(const DataNode *pValue = FileAssociations::FirstValue(pFor); pValue; pValue = FileAssociations::NextValue(pFor, pValue))
			{
				const char *sFor = pValue->Text() ? pValue->Text() : "";
				pItem->uFor |= (strcmpi(sFor, "directory") == 0) ? APPMENU_DIRECTORY : (strcmpi(sFor, "empty") == 0) ? APPMENU_EMPTY : APPMENU_FILE;
			}
			pItem->uFor = pItem->uFor ? pItem->uFor : APPMENU_FILE;
			pItem->sExtensions = pKept[uIndex].sExtensions[0] ? pKept[uIndex].sExtensions : NULL;
			pItem->bSingle = IsTrue(TextOf(pNode, "single"));
			pItem->sArguments = TextOf(pNode, "arguments");
			pItem->sMenu = TextOf(pNode, "menu");
			pItem->bDrag = IsTrue(TextOf(pNode, "drag"));
		}
		bOk = AppMenus::Register(sApplication, pItems, uItems);
		if(!bOk)
		{
			snprintf(pInstall->sWhy, SETUP_WHY_SIZE, "The items of the context menus could not be added.");
		}
		bOk = bOk && Record(pInstall, SETUP_MENU, sApplication);
	}
	free(pKept);
	free(pItems);
	return bOk;
}

//An entry goes before the first one that the start waits for, like the desktop: after that it would only start when that one exits.
static bool AddStartup(INSTALLATION *pInstall, const DataNode *pItem, const char *sName)
{
	const char *sEntry = TextOf(pItem, "name");
	sEntry = sEntry ? sEntry : sName;
	StartupFile *pStartup = new StartupFile();
	StartupEntry *pNew = new StartupEntry();
	char sWhy[STARTUPFILE_WHY_SIZE];
	bool bOk = pStartup->Load(sWhy);
	uint uFound = 0;
	while(bOk && uFound < pStartup->Count() && strcmpi(pStartup->Entry(uFound)->sName, sEntry) != 0)
	{
		uFound++;
	}
	const bool bThere = bOk && uFound < pStartup->Count();
	//One of the same name that this setup did not make stays.
	const bool bLeave = bThere && pInstall->Old.Find(sEntry, SETUP_STARTUP) < 0;
	if(bOk && !bLeave)
	{
		const char *sDirectory = TextOf(pItem, "directory");
		const char *sArguments = TextOf(pItem, "arguments");
		const char *sEnabled = TextOf(pItem, "enabled");
		snprintf(pNew->sName, sizeof(pNew->sName), "%s", sEntry);
		ApplicationOf(pInstall, pItem, sName, pNew->sApplication);
		snprintf(pNew->sDirectory, sizeof(pNew->sDirectory), "%s", sDirectory ? sDirectory : pInstall->sDirectory);
		pNew->bWait = IsTrue(TextOf(pItem, "wait"));
		//What the user turned on or off stays.
		pNew->bEnabled = bThere ? pStartup->Entry(uFound)->bEnabled : !sEnabled || IsTrue(sEnabled);
		bOk = !sArguments || pNew->SetArguments(sArguments);
		if(bOk && bThere)
		{
			bOk = pStartup->Set(uFound, pNew);
		}
		else if(bOk)
		{
			bOk = pStartup->Add(pNew);
			uint uBefore = 0;
			while(bOk && uBefore < pStartup->Count() - 1 && !pStartup->Entry(uBefore)->bWait)
			{
				uBefore++;
			}
			for(uint uAt = bOk ? pStartup->Count() - 1 : 0; uAt > uBefore; uAt--)
			{
				pStartup->Swap(uAt, uAt - 1);
			}
		}
		bOk = bOk && pStartup->Save(sWhy) && Record(pInstall, SETUP_STARTUP, sEntry);
	}
	if(!bOk && !pInstall->sWhy[0])
	{
		snprintf(pInstall->sWhy, SETUP_WHY_SIZE, "The startup entry could not be added. %s", sWhy);
	}
	delete pNew;
	delete pStartup;
	return bOk;
}

//Associations, context menu, PATH, startup entries and batch files.
static bool Register(INSTALLATION *pInstall, const DataDocument *pManifest, const char *sName)
{
	const DataNode *pRoot = pManifest->Root();
	bool bOk = true;
	const DataNode *pList = pRoot->Child("associations");
	for(const DataNode *pItem = pList ? pList->First() : NULL; pItem && bOk; pItem = pItem->Next())
	{
		bOk = AddAssociation(pInstall, pItem, sName);
	}
	pList = pRoot->Child("context_menu");
	if(bOk && pList && pList->First())
	{
		bOk = AddMenus(pInstall, pList, sName);
	}
	if(bOk && IsTrue(TextOf(pRoot, "path")))
	{
		StartupFile *pStartup = new StartupFile();
		char sWhy[STARTUPFILE_WHY_SIZE];
		bOk = pStartup->Load(sWhy) && pStartup->AddPath(pInstall->sDirectory) && pStartup->Save(sWhy) && Record(pInstall, SETUP_PATH, pInstall->sDirectory);
		if(bOk)
		{
			//Without a restart: for what the setup starts itself, and the applications on the desktop read it again, like Explore.
			(void)pStartup->UpdateSearchPath();
			(void)Desktop::PreferencesChanged();
		}
		if(!bOk && !pInstall->sWhy[0])
		{
			snprintf(pInstall->sWhy, SETUP_WHY_SIZE, "PATH could not be changed. %s", sWhy);
		}
		delete pStartup;
	}
	pList = pRoot->Child("startup");
	for(const DataNode *pItem = pList ? pList->First() : NULL; pItem && bOk; pItem = pItem->Next())
	{
		bOk = AddStartup(pInstall, pItem, sName);
	}
	char sScript[APPLICATION_MAX_PATH];
	const char *sBefore = TextOf(pRoot, "before_uninstall");
	if(bOk && sBefore && SetupFiles::ValidTarget(sBefore))
	{
		snprintf(sScript, sizeof(sScript), "%s\\%s", pInstall->sDirectory, sBefore);
		bOk = Record(pInstall, SETUP_BEFORE, sScript);
	}
	const char *sAfter = TextOf(pRoot, "after_install");
	if(bOk && sAfter && SetupFiles::ValidTarget(sAfter))
	{
		snprintf(sScript, sizeof(sScript), "%s\\%s", pInstall->sDirectory, sAfter);
		bOk = SetupFiles::RunBatch(sScript, pInstall->sDirectory);
		if(!bOk)
		{
			snprintf(pInstall->sWhy, SETUP_WHY_SIZE, "%s failed.", sAfter);
		}
	}
	return bOk;
}

//The system is new enough, and the disk has room. pRoot is the manifest.
static bool CanInstall(const DataNode *pRoot, ZipReader *pZip, const char *sName, char *sWhy)
{
	const char *sRequires = TextOf(pRoot, "requires");
	uint uMajor;
	uint uMinor;
	if(sRequires && (!SetupFiles::ReadVersion(sRequires, &uMajor, &uMinor) || GetSystemVersion() < TIGHTOS_VERSION(uMajor, uMinor)))
	{
		snprintf(sWhy, SETUP_WHY_SIZE, "%s needs TightOS %s or later.", sName, sRequires);
		return false;
	}
	ui64 uNeeded = 0;
	ZIPENTRY *pEntry = (ZIPENTRY *)malloc(sizeof(ZIPENTRY));
	for(uint uIndex = 0; pEntry && uIndex < pZip->Count(); uIndex++)
	{
		uNeeded += pZip->GetEntry(uIndex, pEntry) ? pEntry->uSize : 0;
	}
	free(pEntry);
	const char sDisk[4] = { SetupFiles::BootDisk(), ':', '\\', '\0' };
	ui64 uFree = 0;
	if(FileSystem::GetFreeSpace(sDisk, &uFree) && uFree < uNeeded)
	{
		snprintf(sWhy, SETUP_WHY_SIZE, "There is not enough room on disk %c: for %s.", sDisk[0], sName);
		return false;
	}
	return true;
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
		if(pInstall->Old.Find(pAction->sPath, pAction->uKind) >= 0)
		{
			continue;
		}
		if(pAction->uKind > SETUP_DIRECTORY)
		{
			SetupFiles::Unregister(pAction);
		}
		else if(pAction->uKind == SETUP_DIRECTORY)
		{
			(void)FileSystem::DeleteDirectory(pAction->sPath);
		}
		else if(pAction->uKind != SETUP_SHARED || !SetupFiles::UsedByOthers(pAction->sPath, pInfo->sName))
		{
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

void SetupPackage::AskAbout(SETUPASK Ask, void *pUser)
{
	const DataNode *pList = this->pManifest->Find("ask");
	char sDirectory[APPLICATION_MAX_PATH];
	Setup::DirectoryOf(this->About.sName, sDirectory);
	for(const DataNode *pItem = pList ? pList->First() : NULL; pItem; pItem = pItem->Next())
	{
		char sPath[APPLICATION_MAX_PATH];
		if(!pItem->Text())
		{
			continue;
		}
		TargetOf(pItem->Text(), sDirectory, sPath);
		if(!SetupFiles::Exists(sPath) || this->pReplace->Find(sPath) >= 0)
		{
			continue;
		}
		FILEVERSION Version;
		if(Ask(pUser, sPath, FileVersion::Read(sPath, &Version) ? Version.sNumber : ""))
		{
			(void)this->pReplace->Add(SETUP_FILE, sPath);
		}
	}
}

bool SetupPackage::Install(bool bOptional, SETUPPROGRESS Progress, void *pUser, char *sWhy)
{
	sWhy[0] = '\0';
	INSTALLATION *pInstall = new INSTALLATION();
	pInstall->sWhy = sWhy;
	pInstall->pManifest = this->pManifest;
	pInstall->pReplace = this->pReplace;
	Setup::DirectoryOf(this->About.sName, pInstall->sDirectory);
	snprintf(pInstall->sLog, sizeof(pInstall->sLog), "%s\\" SETUP_UNINSTALL_FILE, pInstall->sDirectory);

	//Never over an application that no setup installed, like those that come with TightOS.
	char sBeside[APPLICATION_MAX_PATH];
	snprintf(sBeside, sizeof(sBeside), "%s.bxe", pInstall->sDirectory);
	const bool bOwn = SetupFiles::Exists(pInstall->sLog);		//A setup made the directory.
	const bool bUpgrade = bOwn && this->sInstalled[0];
	bool bOk = false;
	if(!CanInstall(this->pManifest->Root(), this->pZip, this->About.sName, sWhy))
	{
	}
	else if(!bOwn && (SetupFiles::Exists(pInstall->sDirectory) || SetupFiles::Exists(sBeside)))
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
		bOk = bOk && Copy(pInstall, this->pZip, this->pManifest, bOptional, this->About.sName, Progress, pUser)
			&& Register(pInstall, this->pManifest, this->About.sName) && AddToList(pInstall, &this->About);
		pInstall->Log.Close();
		if(bOk && bUpgrade)
		{
			//What the old version had and this one has not is deleted. Directories stay in the log as long as they are there.
			for(uint uIndex = 0; uIndex < pInstall->Old.Count() && bOk; uIndex++)
			{
				const SETUPACTION *pAction = pInstall->Old.Get(uIndex);
				if(pInstall->New.Find(pAction->sPath, pAction->uKind) >= 0)
				{
					continue;
				}
				if(pAction->uKind > SETUP_DIRECTORY)
				{
					//What the new version does not register goes. Its batch file is not run for that.
					SetupFiles::Unregister(pAction);
					continue;
				}
				if(pAction->uKind == SETUP_FILE || pAction->uKind == SETUP_SHARED)
				{
					if(SetupFiles::MayDeleteFile(pAction, pInstall->sDirectory, this->About.sName))
					{
						(void)FileSystem::DeleteFile(pAction->sPath);
					}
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
