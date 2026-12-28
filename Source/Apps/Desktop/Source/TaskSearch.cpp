////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DESKTOP_TASKSEARCH_CPP_
#define _DESKTOP_TASKSEARCH_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See TaskSearch.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/sprintf.H"
#include "Common/Text/Text.h"
#include "Common/Application/ShellCommands.h"
#include "Common/FileTools/ViewSettings.h"
#include "Common/FileTools/FilePaths.h"
#include "TaskSearch.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FILES_AT_ONCE	16

static char Lower(char cChar)
{
	return (cChar >= 'A' && cChar <= 'Z') ? (char)(cChar - 'A' + 'a') : cChar;
}

static bool StartsWith(const char *sText, const char *sWords)
{
	for(; *sWords; sText++, sWords++)
	{
		if(Lower(*sText) != Lower(*sWords))
		{
			return false;
		}
	}
	return true;
}

//A word starts after a space, "-" or "_", and at a capital after a small letter, like "Man" of "TaskMan".
static bool StartsWord(const char *sName, int iAt)
{
	if(iAt == 0)
	{
		return true;
	}
	const char cBefore = sName[iAt - 1];
	return cBefore == ' ' || cBefore == '-' || cBefore == '_'
		|| (cBefore >= 'a' && cBefore <= 'z' && sName[iAt] >= 'A' && sName[iAt] <= 'Z');
}

int TaskScore(const char *sName, const char *sWords)
{
	int iBest = TASKSEARCH_NO_MATCH;
	char sFirst[32];
	uint uFirst = 0;
	for(int iAt = 0; sName[iAt]; iAt++)
	{
		const bool bWord = StartsWord(sName, iAt);
		if(bWord && sName[iAt] != ' ' && uFirst + 1 < sizeof(sFirst))
		{
			sFirst[uFirst++] = sName[iAt];
		}
		if(!StartsWith(sName + iAt, sWords))
		{
			continue;
		}
		if(iAt == 0)
		{
			return 0;
		}
		const int iScore = bWord ? 1 : 3;
		iBest = (iScore < iBest) ? iScore : iBest;
	}
	sFirst[uFirst] = '\0';
	if(iBest > 2 && strlen(sWords) >= 2 && StartsWith(sFirst, sWords))
	{
		iBest = 2;
	}
	return iBest;
}

bool IsCommandLine(const char *sText)
{
	static const char *const sCommands[] = { SHELL_COMMAND_NAMES, SHELL_STATEMENT_NAMES, SHELL_FILE_COMMAND_NAMES };
	char sWord[APPLICATION_MAX_PATH] = "";
	char sPath[APPLICATION_MAX_PATH];
	const char *sRest = sText;
	if(!NextArgument(&sRest, sWord, sizeof(sWord)) || !sWord[0])
	{
		return false;
	}
	for(uint uCommand = 0; uCommand < sizeof(sCommands) / sizeof(sCommands[0]); uCommand++)
	{
		if(strcmpi(sWord, sCommands[uCommand]) == 0)
		{
			return true;
		}
	}
	return (sWord[1] == ':' && !sWord[2]) || FindInstalledApplication(sWord, sPath) || FindBatchFile(sWord, sPath);
}

void TaskFolderPath(const char *sFolder, char *sOut)
{
	if(sFolder[0] && sFolder[1] == ':')
	{
		snprintf(sOut, APPLICATION_MAX_PATH, "%s", sFolder);
		return;
	}
	char sOwn[APPLICATION_MAX_PATH];
	AppSettings::GetPath("Desktop", "Contents", sOwn);
	if(sFolder[0] == '\\')
	{
		snprintf(sOut, APPLICATION_MAX_PATH, "%.2s%s", sOwn, sFolder);
		return;
	}
	AppSettings::GetPath("Desktop", sFolder, sOut);
}

bool IsTypedPath(const char *sText, char *sOut)
{
	const bool bDisk = ((sText[0] >= 'A' && sText[0] <= 'Z') || (sText[0] >= 'a' && sText[0] <= 'z')) && sText[1] == ':';
	if(!bDisk && sText[0] != '\\')
	{
		return false;
	}
	TaskFolderPath(sText, sOut);
	uint uLength = strlen(sOut);
	if(uLength == 2 && uLength + 1 < APPLICATION_MAX_PATH)
	{
		strcpy(sOut + uLength, "\\"); //A disk: its root.
		uLength++;
	}
	while(uLength > 3 && sOut[uLength - 1] == '\\')
	{
		sOut[--uLength] = '\0';
	}
	if(uLength == 3)
	{
		SYSFILEINFO Info;
		uint uPosition = 0;
		return FileSystem::ReadDirectory(sOut, &uPosition, &Info, 1) != FILE_ERROR; //A root has no information of its own.
	}
	return FilePaths::Exists(sOut);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
//What is chosen most:

void TaskHabits::Load(void)
{
	this->uCount = 0;
	char sFile[APPLICATION_MAX_PATH];
	AppSettings::GetPath("Desktop", TASKHABITS_FILE, sFile);
	DataDocument Document;
	if(!Document.Load(sFile))
	{
		return;
	}
	const DataNode *pList = Document.Find("habits");
	for(const DataNode *pItem = pList ? pList->First() : NULL; pItem && this->uCount < TASKHABITS_MAX; pItem = pItem->Next())
	{
		const DataNode *pKey = pItem->Child("key");
		const DataNode *pUses = pItem->Child("uses");
		if(pKey && pKey->Text() && pUses && pUses->Text())
		{
			HABIT *pHabit = &this->Habits[this->uCount++];
			snprintf(pHabit->sKey, sizeof(pHabit->sKey), "%s", pKey->Text());
			pHabit->uUses = (uint)atoi(pUses->Text());
		}
	}
}

int TaskHabits::Find(const char *sKey) const
{
	for(uint uHabit = 0; uHabit < this->uCount; uHabit++)
	{
		if(strcmpi(this->Habits[uHabit].sKey, sKey) == 0)
		{
			return (int)uHabit;
		}
	}
	return -1;
}

uint TaskHabits::Uses(const char *sKey) const
{
	const int iHabit = this->Find(sKey);
	return (iHabit >= 0) ? this->Habits[iHabit].uUses : 0;
}

//When the list is full the least used one gives up its place. Large counts are halved, so that what is used now can pass what was used once.
void TaskHabits::Used(const char *sKey)
{
	this->Load();
	int iHabit = this->Find(sKey);
	if(iHabit < 0)
	{
		iHabit = (int)this->uCount;
		if(this->uCount < TASKHABITS_MAX)
		{
			this->uCount++;
		}
		else{
			iHabit = 0;
			for(uint uOther = 1; uOther < this->uCount; uOther++)
			{
				iHabit = (this->Habits[uOther].uUses < this->Habits[iHabit].uUses) ? (int)uOther : iHabit;
			}
		}
		snprintf(this->Habits[iHabit].sKey, sizeof(this->Habits[iHabit].sKey), "%s", sKey);
		this->Habits[iHabit].uUses = 0;
	}
	if(++this->Habits[iHabit].uUses >= 1000)
	{
		for(uint uOther = 0; uOther < this->uCount; uOther++)
		{
			this->Habits[uOther].uUses = (this->Habits[uOther].uUses + 1) / 2;
		}
	}
	this->Save();
}

void TaskHabits::Save(void) const
{
	char sFile[APPLICATION_MAX_PATH];
	char sLine[2 * APPLICATION_MAX_PATH + 64];
	AppSettings::GetPath("Desktop", TASKHABITS_FILE, sFile);
	File Output;
	if(!Output.Open(sFile, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE))
	{
		return; //Like on a CD: the order is then that of the names.
	}
	strcpy(sLine, "#How often each thing was chosen from the Task menu.\r\nhabits:\r\n");
	Output.Write(sLine, strlen(sLine));
	for(uint uHabit = 0; uHabit < this->uCount; uHabit++)
	{
		strcpy(sLine, "  - key: '");
		uint uAt = strlen(sLine);
		for(const char *pChar = this->Habits[uHabit].sKey; *pChar; pChar++)
		{
			if(*pChar == '\'')
			{
				sLine[uAt++] = '\'';
			}
			sLine[uAt++] = *pChar;
		}
		snprintf(sLine + uAt, sizeof(sLine) - uAt, "'\r\n    uses: %u\r\n", this->Habits[uHabit].uUses);
		Output.Write(sLine, strlen(sLine));
	}
}

void TaskHabits::Clear(void)
{
	char sFile[APPLICATION_MAX_PATH];
	AppSettings::GetPath("Desktop", TASKHABITS_FILE, sFile);
	if(FilePaths::Exists(sFile))
	{
		(void)FileSystem::DeleteFile(sFile);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
//The index:

TaskIndex::TaskIndex(void)
{
	this->pPaths = NULL;
	this->iCount = 0;
}

TaskIndex::~TaskIndex(void)
{
	this->Free();
}

void TaskIndex::Free(void)
{
	for(int iItem = 0; iItem < this->iCount; iItem++)
	{
		free(this->pPaths[iItem]);
	}
	free(this->pPaths);
	this->pPaths = NULL;
	this->iCount = 0;
}

const char *TaskIndex::Name(int iItem) const
{
	return FilePaths::NameOf(this->pPaths[iItem]);
}

void TaskIndex::Add(const char *sPath)
{
	if(!this->pPaths)
	{
		this->pPaths = (char **)malloc(TASKINDEX_MAX * sizeof(char *));
	}
	if(!this->pPaths || this->iCount >= TASKINDEX_MAX)
	{
		return;
	}
	char *sCopy = (char *)malloc(strlen(sPath) + 1);
	if(sCopy)
	{
		strcpy(sCopy, sPath);
		this->pPaths[this->iCount++] = sCopy;
	}
}

//For the applications: those of this directory, and of each directory in it. Else everything, also in directories.
void TaskIndex::ReadDirectory(const char *sDirectory, int iDepth, bool bApplications)
{
	SYSFILEINFO *pFiles = (SYSFILEINFO *)malloc(FILES_AT_ONCE * sizeof(SYSFILEINFO));
	if(!pFiles)
	{
		return;
	}
	const uint uDirectory = strlen(sDirectory);
	const char *sBetween = (uDirectory && sDirectory[uDirectory - 1] == '\\') ? "" : "\\";
	uint uPosition = 0;
	uint uFiles;
	while((uFiles = FileSystem::ReadDirectory(sDirectory, &uPosition, pFiles, FILES_AT_ONCE)) != 0 && uFiles != FILE_ERROR
		&& this->iCount < TASKINDEX_MAX)
	{
		for(uint uFile = 0; uFile < uFiles; uFile++)
		{
			if(!ViewSettings::IsDisplayed(&pFiles[uFile]))
			{
				continue;
			}
			char sPath[APPLICATION_MAX_PATH];
			snprintf(sPath, sizeof(sPath), "%s%s%s", sDirectory, sBetween, pFiles[uFile].sName);
			const bool bDirectory = (pFiles[uFile].uAttributes & FILEATTRIB_DIRECTORY) != 0;
			if(!bApplications || (!bDirectory && FilePaths::IsApplication(sPath)))
			{
				this->Add(sPath);
			}
			if(bDirectory && iDepth > 0)
			{
				this->ReadDirectory(sPath, iDepth - 1, bApplications);
			}
		}
	}
	free(pFiles);
}

void TaskIndex::ReadApplications(void)
{
	char sApps[APPLICATION_MAX_PATH];
	if(FindSystemFile("Apps", sApps))
	{
		this->ReadDirectory(sApps, 1, true);
	}
}

void TaskIndex::ReadFolders(const char *sFolders)
{
	while(*sFolders)
	{
		char sFolder[APPLICATION_MAX_PATH];
		uint uLength = 0;
		for(; *sFolders && *sFolders != ';'; sFolders++)
		{
			if(uLength + 1 < sizeof(sFolder))
			{
				sFolder[uLength++] = *sFolders;
			}
		}
		sFolders += *sFolders ? 1 : 0;
		sFolder[uLength] = '\0';
		if(uLength)
		{
			char sFull[APPLICATION_MAX_PATH];
			TaskFolderPath(sFolder, sFull);
			this->ReadDirectory(sFull, TASKINDEX_DEPTH, false);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
