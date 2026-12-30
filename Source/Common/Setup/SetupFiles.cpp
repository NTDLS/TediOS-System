////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SETUP_SETUPFILES_CPP_
#define _SETUP_SETUPFILES_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Paths, Uninstall.yaml and InstallLog.yaml, and removing an application, see Setup.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"
#include "../Text/Text.h"
#include "../Associations/FileAssociations.h"
#include "../FileTools/AppMenus.h"
#include "../StartupFile/StartupFile.h"

#include "SetupFiles.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define INSTALL_LOG		"InstallLog.yaml"

static const char *const gKinds[SETUP_KINDS] = { "file", "kept", "directory", "association", "icon", "menu", "path", "startup", "before" };

SetupActions::SetupActions(void)
{
	this->pActions = NULL;
	this->uCount = 0;
	this->uSpace = 0;
}

SetupActions::~SetupActions(void)
{
	for(uint uIndex = 0; uIndex < this->uCount; uIndex++)
	{
		free(this->pActions[uIndex].sPath);
	}
	free(this->pActions);
}

int SetupActions::Find(const char *sPath, uint uKind) const
{
	for(uint uIndex = 0; uIndex < this->uCount; uIndex++)
	{
		const uint uOther = this->pActions[uIndex].uKind;
		if((uOther == uKind || (uOther <= SETUP_DIRECTORY && uKind <= SETUP_DIRECTORY)) && strcmpi(this->pActions[uIndex].sPath, sPath) == 0)
		{
			return (int)uIndex;
		}
	}
	return -1;
}

bool SetupActions::Add(uint uKind, const char *sPath)
{
	if(this->Find(sPath, uKind) >= 0)
	{
		return true;
	}
	if(this->uCount == this->uSpace)
	{
		const uint uNewSpace = this->uSpace ? this->uSpace * 2 : 32;
		SETUPACTION *pNew = (SETUPACTION *)realloc(this->pActions, uNewSpace * sizeof(SETUPACTION));
		if(!pNew)
		{
			return false;
		}
		this->pActions = pNew;
		this->uSpace = uNewSpace;
	}
	char *sCopy = (char *)malloc(strlen(sPath) + 1);
	if(!sCopy)
	{
		return false;
	}
	strcpy(sCopy, sPath);
	this->pActions[this->uCount].uKind = uKind;
	this->pActions[this->uCount++].sPath = sCopy;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

char SetupFiles::BootDisk(void)
{
	const char cDisk = FileSystem::GetBootDisk();
	return cDisk ? cDisk : 'C';
}

void Setup::DirectoryOf(const char *sName, char *sOut)
{
	snprintf(sOut, APPLICATION_MAX_PATH, "%c:\\Apps\\%s", SetupFiles::BootDisk(), sName);
}

void SetupFiles::ExploreDirectory(char *sOut)
{
	Setup::DirectoryOf("Explore", sOut);
}

bool SetupFiles::ValidName(const char *sName)
{
	const uint uLength = sName ? strlen(sName) : 0;
	if(!uLength || uLength > 64 || sName[0] == '.' || sName[0] == ' ' || sName[uLength - 1] == ' ' || sName[uLength - 1] == '.')
	{
		return false;
	}
	for(uint uChar = 0; uChar < uLength; uChar++)
	{
		const char c = sName[uChar];
		if((uchar)c < ' ' || c == '\\' || c == '/' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|')
		{
			return false;
		}
	}
	return true;
}

bool SetupFiles::ValidTarget(const char *sPath)
{
	if(!sPath[0] || sPath[0] == '\\' || strlen(sPath) > 200)
	{
		return false;
	}
	uint uStart = 0;
	for(uint uChar = 0; ; uChar++)
	{
		const char c = sPath[uChar];
		if(c == ':' || c == '*' || c == '?' || c == '/')
		{
			return false;
		}
		if(c == '\\' || !c)
		{
			const uint uLength = uChar - uStart;
			//No empty name, "." or "..".
			if(!uLength || (sPath[uStart] == '.' && (uLength == 1 || (uLength == 2 && sPath[uStart + 1] == '.'))))
			{
				return false;
			}
			uStart = uChar + 1;
		}
		if(!c)
		{
			return true;
		}
	}
}

bool SetupFiles::IsInside(const char *sPath, const char *sDirectory)
{
	const uint uLength = strlen(sDirectory);
	return strnicmp(sPath, sDirectory, uLength) == 0 && sPath[uLength] == '\\';
}

bool SetupFiles::MayTouch(const char *sPath, const char *sApplicationDirectory)
{
	static const char *const sShortcutDirectories[] = { "Menu", "Taskbar", "Contents" };
	//No ".." that would lead out of it again.
	if(strlen(sPath) < 4 || !SetupFiles::ValidTarget(sPath + 3))
	{
		return false;
	}
	if(SetupFiles::IsInside(sPath, sApplicationDirectory) || strcmpi(sPath, sApplicationDirectory) == 0)
	{
		return true;
	}
	char sExplore[APPLICATION_MAX_PATH];
	char sDirectory[APPLICATION_MAX_PATH];
	SetupFiles::ExploreDirectory(sExplore);
	for(uint uIndex = 0; uIndex < 3; uIndex++)
	{
		snprintf(sDirectory, sizeof(sDirectory), "%s\\%s", sExplore, sShortcutDirectories[uIndex]);
		if(SetupFiles::IsInside(sPath, sDirectory))
		{
			return true;
		}
	}
	return false;
}

bool SetupFiles::IsRunning(const char *sDirectory)
{
	const uint uRoom = 512;
	PROCESSINFO *pProcesses = (PROCESSINFO *)malloc(uRoom * sizeof(PROCESSINFO));
	if(!pProcesses)
	{
		return false;
	}
	const uint uAll = ListProcesses(pProcesses, uRoom);
	bool bRunning = false;
	for(uint uIndex = 0; uIndex < uAll && uIndex < uRoom && !bRunning; uIndex++)
	{
		bRunning = SetupFiles::IsInside(pProcesses[uIndex].sPath, sDirectory) && strcmpi(pProcesses[uIndex].sPath, GetApplicationPath()) != 0;
	}
	free(pProcesses);
	return bRunning;
}

bool SetupFiles::ReadVersion(const char *sText, uint *puMajor, uint *puMinor)
{
	uint uPart[2] = { 0, 0 };
	uint uAt = 0;
	uint uDigits = 0;
	for(const char *pChar = sText; *pChar; pChar++)
	{
		if(*pChar >= '0' && *pChar <= '9' && uDigits < 4)
		{
			uPart[uAt] = uPart[uAt] * 10 + (*pChar - '0');
			uDigits++;
		}
		else if(*pChar == '.' && uAt == 0 && uDigits)
		{
			uAt = 1;
			uDigits = 0;
		}
		else{
			return false;
		}
	}
	*puMajor = uPart[0];
	*puMinor = uPart[1];
	return uDigits > 0;
}

bool SetupFiles::Exists(const char *sPath)
{
	SYSFILEINFO Info;
	return FileSystem::GetFileInfo(sPath, &Info);
}

bool SetupFiles::IsDirectory(const char *sPath)
{
	SYSFILEINFO Info;
	return FileSystem::GetFileInfo(sPath, &Info) && (Info.uAttributes & FILEATTRIB_DIRECTORY);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void SetupFiles::Unregister(const SETUPACTION *pAction)
{
	const char *sValue = pAction->sPath;
	char sWhy[ASSOCIATIONS_WHY_SIZE + STARTUPFILE_WHY_SIZE];
	if(pAction->uKind == SETUP_ASSOCIATION || pAction->uKind == SETUP_ICON)
	{
		char sExtension[FILE_MAX_NAME];
		const int iBar = IndexOf(sValue, '|');
		if(iBar <= 0 || iBar >= (int)sizeof(sExtension))
		{
			return;
		}
		snprintf(sExtension, sizeof(sExtension), "%.*s", iBar, sValue);
		if(pAction->uKind == SETUP_ICON)
		{
			(void)FileAssociations::RemoveIcon(sExtension, sValue + iBar + 1, sWhy);
		}
		else{
			(void)FileAssociations::RemoveApplication(sExtension, sValue + iBar + 1, sWhy);
		}
	}
	else if(pAction->uKind == SETUP_MENU)
	{
		(void)AppMenus::Unregister(sValue);
	}
	else if(pAction->uKind == SETUP_PATH || pAction->uKind == SETUP_STARTUP)
	{
		StartupFile *pStartup = new StartupFile();
		if(pStartup->Load(sWhy))
		{
			if(pAction->uKind == SETUP_PATH)
			{
				pStartup->RemovePath(sValue);
			}
			for(uint uEntry = 0; pAction->uKind == SETUP_STARTUP && uEntry < pStartup->Count(); uEntry++)
			{
				if(strcmpi(pStartup->Entry(uEntry)->sName, sValue) == 0)
				{
					pStartup->Remove(uEntry);
					break;
				}
			}
			(void)pStartup->Save(sWhy);
		}
		delete pStartup;
	}
}

bool SetupFiles::RunBatch(const char *sPath, const char *sDirectory)
{
	char sShell[APPLICATION_MAX_PATH];
	char sArguments[APPLICATION_MAX_PATH + 8];
	char sBefore[APPLICATION_MAX_PATH];
	if(!FindSystemApplication("Shell", sShell))
	{
		return false;
	}
	snprintf(sBefore, sizeof(sBefore), "%s", GetCurrentDirectory());
	(void)SetCurrentDirectory(sDirectory);	//The batch file starts in the directory of the application.
	snprintf(sArguments, sizeof(sArguments), "/C \"%s\"", sPath);
	int iExitCode = 0;
	const bool bRan = RunApplication(sShell, sArguments, &iExitCode) == PROCESS_EXITED && iExitCode == 0;
	if(sBefore[0])
	{
		(void)SetCurrentDirectory(sBefore);
	}
	return bRan;
}

//The log of an upgraded application has its directories in any order, so again as long as one goes away.
void SetupFiles::DeleteEmpty(const SetupActions *pActions, const char *sApplicationDirectory)
{
	bool bDeleted = true;
	while(bDeleted)
	{
		bDeleted = false;
		for(uint uIndex = 0; uIndex < pActions->Count(); uIndex++)
		{
			const SETUPACTION *pAction = pActions->Get(uIndex);
			if(pAction->uKind == SETUP_DIRECTORY && MayTouch(pAction->sPath, sApplicationDirectory) && IsDirectory(pAction->sPath)
				&& FileSystem::DeleteDirectory(pAction->sPath))	//Only when it is empty.
			{
				bDeleted = true;
			}
		}
	}
}

bool SetupFiles::AddText(DataText *pOut, const char *sText)
{
	return pOut->Add(sText, strlen(sText));
}

bool SetupFiles::AddQuoted(DataText *pOut, const char *sText)
{
	bool bOk = pOut->Add('\'');
	for(const char *pChar = sText; *pChar && bOk; pChar++)
	{
		bOk = pOut->Add(*pChar) && (*pChar != '\'' || pOut->Add('\''));
	}
	return bOk && pOut->Add('\'');
}

bool SetupFiles::AddKey(DataText *pOut, const char *sKey, const char *sValue)
{
	return !sValue || !sValue[0] || (AddText(pOut, sKey) && AddQuoted(pOut, sValue) && AddText(pOut, "\r\n"));
}

bool SetupFiles::WriteText(const char *sPath, const DataText *pText)
{
	char sTemporary[APPLICATION_MAX_PATH];
	File Output;
	if(!FileSystem::MakeTemporary(sPath, sTemporary) || !Output.Open(sTemporary, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE))
	{
		return false;
	}
	const bool bWritten = Output.Write(pText->sText, pText->uLength) == pText->uLength;
	Output.Close();
	if(!bWritten || !FileSystem::Replace(sTemporary, sPath))
	{
		FileSystem::DeleteFile(sTemporary);
		return false;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SetupFiles::ReadActions(const char *sPath, SetupActions *pActions)
{
	DataDocument Document;
	if(!Document.Load(sPath, DATA_FORMAT_YAML))
	{
		return false;
	}
	const DataNode *pList = Document.Find("actions");
	for(const DataNode *pItem = pList ? pList->First() : NULL; pItem; pItem = pItem->Next())
	{
		for(uint uKind = 0; uKind < SETUP_KINDS; uKind++)
		{
			const DataNode *pPath = pItem->Child(gKinds[uKind]);
			if(pPath && pPath->Text() && !pActions->Add(uKind, pPath->Text()))
			{
				return false;
			}
		}
	}
	return true;
}

bool SetupFiles::AddAction(DataText *pOut, uint uKind, const char *sPath)
{
	return AddText(pOut, "  - ") && AddText(pOut, gKinds[uKind]) && AddText(pOut, ": ") && AddQuoted(pOut, sPath) && AddText(pOut, "\r\n");
}

bool SetupFiles::WriteActions(const char *sPath, const SETUPINFO *pInfo, const SetupActions *pActions)
{
	DataText Text;
	Text.Init();
	bool bOk = AddText(&Text, "# What the setup did, which removing the application undoes.\r\n\r\n")
		&& AddKey(&Text, "name: ", pInfo->sName) && AddKey(&Text, "version: ", pInfo->sVersion) && AddText(&Text, "actions:\r\n");
	for(uint uIndex = 0; uIndex < pActions->Count() && bOk; uIndex++)
	{
		bOk = AddAction(&Text, pActions->Get(uIndex)->uKind, pActions->Get(uIndex)->sPath);
	}
	bOk = bOk && WriteText(sPath, &Text);
	Text.Free();
	return bOk;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void CopyValue(const DataNode *pItem, const char *sName, char *sOut, uint uSize)
{
	const DataNode *pNode = pItem->Child(sName);
	snprintf(sOut, uSize, "%s", (pNode && pNode->Text()) ? pNode->Text() : "");
}

bool Setup::ListInstalled(SETUPINSTALLED **ppOut, uint *pCount, char *sWhy)
{
	*ppOut = NULL;
	*pCount = 0;
	sWhy[0] = '\0';
	char sExplore[APPLICATION_MAX_PATH];
	char sPath[APPLICATION_MAX_PATH];
	SetupFiles::ExploreDirectory(sExplore);
	snprintf(sPath, sizeof(sPath), "%s\\" INSTALL_LOG, sExplore);
	if(!SetupFiles::Exists(sPath))
	{
		return true;
	}
	DataDocument Document;
	if(!Document.Load(sPath, DATA_FORMAT_YAML))
	{
		snprintf(sWhy, SETUP_WHY_SIZE, "%s: %s, line %u.", sPath, Document.ErrorText(), Document.ErrorLine());
		return false;
	}
	const DataNode *pList = Document.Find("applications");
	if(!pList || !pList->Count())
	{
		return true;
	}
	SETUPINSTALLED *pOut = (SETUPINSTALLED *)calloc(pList->Count(), sizeof(SETUPINSTALLED));
	if(!pOut)
	{
		snprintf(sWhy, SETUP_WHY_SIZE, "There is not enough memory.");
		return false;
	}
	for(const DataNode *pItem = pList->First(); pItem; pItem = pItem->Next())
	{
		SETUPINSTALLED *pEntry = &pOut[*pCount];
		CopyValue(pItem, "name", pEntry->Info.sName, sizeof(pEntry->Info.sName));
		CopyValue(pItem, "version", pEntry->Info.sVersion, sizeof(pEntry->Info.sVersion));
		CopyValue(pItem, "publisher", pEntry->Info.sPublisher, sizeof(pEntry->Info.sPublisher));
		CopyValue(pItem, "website", pEntry->Info.sWebsite, sizeof(pEntry->Info.sWebsite));
		CopyValue(pItem, "uninstall", pEntry->sUninstall, sizeof(pEntry->sUninstall));
		if(pEntry->Info.sName[0])
		{
			(*pCount)++;
		}
	}
	*ppOut = pOut;
	return true;
}

bool SetupFiles::WriteInstalled(const SETUPINSTALLED *pList, uint uCount)
{
	char sExplore[APPLICATION_MAX_PATH];
	char sPath[APPLICATION_MAX_PATH];
	ExploreDirectory(sExplore);
	snprintf(sPath, sizeof(sPath), "%s\\" INSTALL_LOG, sExplore);

	DataText Text;
	Text.Init();
	bool bOk = AddText(&Text, "# The applications that setups installed, see Add / Remove Programs.\r\n\r\napplications:\r\n");
	for(uint uIndex = 0; uIndex < uCount && bOk; uIndex++)
	{
		const SETUPINSTALLED *pEntry = &pList[uIndex];
		bOk = AddText(&Text, "  - name: ") && AddQuoted(&Text, pEntry->Info.sName) && AddText(&Text, "\r\n")
			&& AddKey(&Text, "    version: ", pEntry->Info.sVersion) && AddKey(&Text, "    publisher: ", pEntry->Info.sPublisher)
			&& AddKey(&Text, "    website: ", pEntry->Info.sWebsite) && AddKey(&Text, "    uninstall: ", pEntry->sUninstall);
	}
	bOk = bOk && WriteText(sPath, &Text);
	Text.Free();
	return bOk;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Setup::Remove(const char *sName, bool bData, SETUPPROGRESS Progress, void *pUser, char *sWhy)
{
	SETUPINSTALLED *pList;
	uint uCount;
	if(!ListInstalled(&pList, &uCount, sWhy))
	{
		return false;
	}
	uint uFound = 0;
	while(uFound < uCount && strcmpi(pList[uFound].Info.sName, sName) != 0)
	{
		uFound++;
	}
	char sDirectory[APPLICATION_MAX_PATH];
	SetupActions Actions;
	if(uFound == uCount || !SetupFiles::ValidName(pList[uFound].Info.sName))
	{
		snprintf(sWhy, SETUP_WHY_SIZE, "%s is not installed.", sName);
		free(pList);
		return false;
	}
	DirectoryOf(pList[uFound].Info.sName, sDirectory);
	if(SetupFiles::IsRunning(sDirectory))
	{
		snprintf(sWhy, SETUP_WHY_SIZE, "%s is running. Exit it first.", sName);
		free(pList);
		return false;
	}
	const char *sLog = pList[uFound].sUninstall;
	//Without the log only the entry can be taken out.
	if(SetupFiles::Exists(sLog) && !SetupFiles::ReadActions(sLog, &Actions))
	{
		snprintf(sWhy, SETUP_WHY_SIZE, "%s can not be read.", sLog);
		free(pList);
		return false;
	}

	//The batch file first, while everything is still there. Its result does not keep the application installed.
	for(uint uIndex = 0; uIndex < Actions.Count(); uIndex++)
	{
		const SETUPACTION *pAction = Actions.Get(uIndex);
		if(pAction->uKind == SETUP_BEFORE && SetupFiles::MayTouch(pAction->sPath, sDirectory) && SetupFiles::Exists(pAction->sPath))
		{
			(void)SetupFiles::RunBatch(pAction->sPath, sDirectory);
		}
	}
	//What was registered, then the files, then the directories.
	for(uint uIndex = 0; uIndex < Actions.Count(); uIndex++)
	{
		SetupFiles::Unregister(Actions.Get(uIndex));
	}
	uint uFailed = 0;
	for(uint uDone = 0; uDone < Actions.Count(); uDone++)
	{
		const SETUPACTION *pAction = Actions.Get(Actions.Count() - 1 - uDone);
		if(Progress)
		{
			(void)Progress(pUser, pAction->sPath, uDone, Actions.Count());
		}
		if(pAction->uKind > SETUP_DIRECTORY || !SetupFiles::MayTouch(pAction->sPath, sDirectory) || !SetupFiles::Exists(pAction->sPath))
		{
			continue;
		}
		if(pAction->uKind != SETUP_DIRECTORY && (pAction->uKind == SETUP_FILE || bData) && !FileSystem::DeleteFile(pAction->sPath))
		{
			uFailed++;
		}
	}
	SetupFiles::DeleteEmpty(&Actions, sDirectory);
	if(uFailed)
	{
		snprintf(sWhy, SETUP_WHY_SIZE, "%u files of %s could not be deleted. It is still in the list.", uFailed, sName);
		free(pList);
		return false;
	}
	(void)FileSystem::DeleteFile(sLog);
	if(bData)
	{
		(void)FileSystem::DeleteTree(sDirectory);
	}
	else if(!FileSystem::DeleteDirectory(sDirectory) && SetupFiles::IsDirectory(sDirectory))
	{
		//Data is left. The log stays with what is left of it, so that a setup knows the directory as its own.
		SetupActions Left;
		for(uint uIndex = 0; uIndex < Actions.Count(); uIndex++)
		{
			const SETUPACTION *pAction = Actions.Get(uIndex);
			if((pAction->uKind == SETUP_KEPT || pAction->uKind == SETUP_DIRECTORY) && SetupFiles::Exists(pAction->sPath))
			{
				(void)Left.Add(pAction->uKind, pAction->sPath);
			}
		}
		(void)SetupFiles::WriteActions(sLog, &pList[uFound].Info, &Left);
	}

	memmove(&pList[uFound], &pList[uFound + 1], (uCount - uFound - 1) * sizeof(SETUPINSTALLED));
	const bool bWritten = SetupFiles::WriteInstalled(pList, uCount - 1);
	free(pList);
	if(!bWritten)
	{
		snprintf(sWhy, SETUP_WHY_SIZE, "The list of installed applications could not be written.");
	}
	return bWritten;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
