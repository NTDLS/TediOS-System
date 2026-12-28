////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_RECENTITEMS_CPP_
#define _FORMS_RECENTITEMS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What was used lately, see RecentItems.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"
#include "../Text/Text.h"
#include "RecentItems.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_ALL_FILES	64		//Of all applications.
#define LINE_SIZE		(2 * APPLICATION_MAX_PATH + 32)

struct RecentFile {
	char sApplication[FILE_MAX_NAME];
	char sPath[APPLICATION_MAX_PATH];
};

//The whole list. Newest first.
struct RecentList {
	RecentPath Applications[RECENT_MAX_APPLICATIONS];
	uint uApplications;
	RecentFile Files[MAX_ALL_FILES];
	uint uFiles;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static char Lower(char cChar)
{
	return (cChar >= 'A' && cChar <= 'Z') ? (char)(cChar - 'A' + 'a') : cChar;
}

static bool EndsWith(const char *sText, const char *sEnd)
{
	const uint uText = strlen(sText);
	const uint uEnd = strlen(sEnd);
	return uText >= uEnd && strcmpi(sText + uText - uEnd, sEnd) == 0;
}

static RecentList *Load(void)
{
	RecentList *pList = new RecentList;
	pList->uApplications = 0;
	pList->uFiles = 0;
	char sFile[APPLICATION_MAX_PATH];
	AppSettings::GetPath("Desktop", RECENT_FILE, sFile);
	DataDocument Document;
	if(!Document.Load(sFile))
	{
		return pList;
	}
	const DataNode *pApplications = Document.Find("applications");
	for(const DataNode *pItem = pApplications ? pApplications->First() : NULL; pItem && pList->uApplications < RECENT_MAX_APPLICATIONS;
		pItem = pItem->Next())
	{
		if(pItem->Text() && pItem->Text()[0])
		{
			snprintf(pList->Applications[pList->uApplications++].sPath, APPLICATION_MAX_PATH, "%s", pItem->Text());
		}
	}
	const DataNode *pFiles = Document.Find("files");
	for(const DataNode *pItem = pFiles ? pFiles->First() : NULL; pItem && pList->uFiles < MAX_ALL_FILES; pItem = pItem->Next())
	{
		const DataNode *pApplication = pItem->Child("application");
		const DataNode *pPath = pItem->Child("path");
		if(pApplication && pApplication->Text() && pPath && pPath->Text())
		{
			RecentFile *pFile = &pList->Files[pList->uFiles++];
			snprintf(pFile->sApplication, sizeof(pFile->sApplication), "%s", pApplication->Text());
			snprintf(pFile->sPath, sizeof(pFile->sPath), "%s", pPath->Text());
		}
	}
	return pList;
}

//Adds it as YAML between single quotes, in which only the quote itself is written twice.
static void Append(char *sOut, uint *pLength, const char *sStart, const char *sValue)
{
	uint uAt = *pLength;
	strcpy(sOut + uAt, sStart);
	uAt += strlen(sStart);
	sOut[uAt++] = '\'';
	for(const char *sEnd = sValue + strlen(sValue); sValue < sEnd; sValue++)
	{
		if(*sValue == '\'')
		{
			sOut[uAt++] = '\'';
		}
		sOut[uAt++] = *sValue;
	}
	sOut[uAt++] = '\'';
	sOut[uAt++] = '\r';
	sOut[uAt++] = '\n';
	sOut[uAt] = '\0';
	*pLength = uAt;
}

//In one write: another application may read it at the same time. A list that can not be saved, like on a CD, is not worth a message.
static void Save(const RecentList *pList)
{
	char sFile[APPLICATION_MAX_PATH];
	AppSettings::GetPath("Desktop", RECENT_FILE, sFile);
	char *sText = (char *)malloc((pList->uApplications + 2 * pList->uFiles + 3) * LINE_SIZE);
	if(!sText)
	{
		return;
	}
	strcpy(sText, "#What was used lately, for the Task menu.\r\napplications:\r\n");
	uint uLength = strlen(sText);
	for(uint uApplication = 0; uApplication < pList->uApplications; uApplication++)
	{
		Append(sText, &uLength, "  - ", pList->Applications[uApplication].sPath);
	}
	strcpy(sText + uLength, "files:\r\n");
	uLength += strlen(sText + uLength);
	for(uint uFile = 0; uFile < pList->uFiles; uFile++)
	{
		Append(sText, &uLength, "  - application: ", pList->Files[uFile].sApplication);
		Append(sText, &uLength, "    path: ", pList->Files[uFile].sPath);
	}
	File Output;
	if(Output.Open(sFile, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE))
	{
		Output.Write(sText, uLength);
	}
	free(sText);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint RecentItems::Limit(void)
{
	char sFile[APPLICATION_MAX_PATH];
	AppSettings::GetPath("Desktop", "Settings.yaml", sFile);
	uint uLimit = RECENT_DEFAULT;
	char *sText = SettingsFile::Read(sFile);
	if(sText)
	{
		char *pNext = sText;
		char *sName;
		char *sValue;
		while(SettingsFile::Next(&pNext, &sName, &sValue))
		{
			if(strcmpi(sName, RECENT_SETTING) == 0)
			{
				const int iValue = atoi(sValue);
				uLimit = (iValue < 0) ? 0 : (iValue > RECENT_MAX_APPLICATIONS) ? RECENT_MAX_APPLICATIONS : (uint)iValue;
			}
		}
		delete[] sText;
	}
	return uLimit;
}

void RecentItems::NameOf(const char *sApplication, char *sOut)
{
	const char *sName = sApplication;
	for(const char *pChar = sApplication; *pChar; pChar++)
	{
		if(*pChar == '\\' || *pChar == ':')
		{
			sName = pChar + 1;
		}
	}
	uint uLength = strlen(sName);
	uLength -= EndsWith(sName, ".bxe") ? 4 : 0;
	uLength = (uLength < FILE_MAX_NAME) ? uLength : FILE_MAX_NAME - 1;
	for(uint uChar = 0; uChar < uLength; uChar++)
	{
		sOut[uChar] = Lower(sName[uChar]);
	}
	sOut[uLength] = '\0';
}

void RecentItems::AddApplication(const char *sPath)
{
	if(!RecentItems::Limit())
	{
		return;
	}
	RecentList *pList = Load();
	if(!pList->uApplications || strcmpi(pList->Applications[0].sPath, sPath) != 0)
	{
		uint uAt = 0;
		while(uAt < pList->uApplications && strcmpi(pList->Applications[uAt].sPath, sPath) != 0)
		{
			uAt++;
		}
		if(uAt == pList->uApplications && pList->uApplications < RECENT_MAX_APPLICATIONS)
		{
			pList->uApplications++;
		}
		for(uAt = (uAt < pList->uApplications) ? uAt : pList->uApplications - 1; uAt > 0; uAt--)
		{
			pList->Applications[uAt] = pList->Applications[uAt - 1];
		}
		snprintf(pList->Applications[0].sPath, APPLICATION_MAX_PATH, "%s", sPath);
		Save(pList);
	}
	delete pList;
}

void RecentItems::RemoveApplication(const char *sPath)
{
	RecentList *pList = Load();
	uint uKept = 0;
	for(uint uAt = 0; uAt < pList->uApplications; uAt++)
	{
		if(strcmpi(pList->Applications[uAt].sPath, sPath) != 0)
		{
			pList->Applications[uKept++] = pList->Applications[uAt];
		}
	}
	if(uKept != pList->uApplications)
	{
		pList->uApplications = uKept;
		Save(pList);
	}
	delete pList;
}

void RecentItems::AddFile(const char *sApplication, const char *sFile)
{
	SYSFILEINFO Info;
	if(EndsWith(sFile, ".lnk") || EndsWith(sFile, ".bxe") || (FileSystem::GetFileInfo(sFile, &Info) && (Info.uAttributes & FILEATTRIB_DIRECTORY))
		|| !RecentItems::Limit())
	{
		return;
	}
	RecentFile *pNew = new RecentFile;
	RecentItems::NameOf(sApplication, pNew->sApplication);
	snprintf(pNew->sPath, sizeof(pNew->sPath), "%s", sFile);

	//The new one first, then the others, without it and without more of this application than are kept.
	RecentList *pList = Load();
	RecentList *pSaved = new RecentList;
	*pSaved = *pList;
	pSaved->Files[0] = *pNew;
	pSaved->uFiles = 1;
	uint uOfThis = 1;
	for(uint uAt = 0; uAt < pList->uFiles && pSaved->uFiles < MAX_ALL_FILES; uAt++)
	{
		const bool bThis = strcmpi(pList->Files[uAt].sApplication, pNew->sApplication) == 0;
		if(bThis && (strcmpi(pList->Files[uAt].sPath, pNew->sPath) == 0 || uOfThis >= RECENT_MAX_FILES))
		{
			continue;
		}
		uOfThis += bThis ? 1 : 0;
		pSaved->Files[pSaved->uFiles++] = pList->Files[uAt];
	}
	Save(pSaved);
	delete pSaved;
	delete pList;
	delete pNew;
}

void RecentItems::AddOwnFile(const char *sFile)
{
	RecentItems::AddFile(GetApplicationPath(), sFile);
}

void RecentItems::Clear(void)
{
	RecentList *pList = Load();
	pList->uApplications = 0;
	pList->uFiles = 0;
	Save(pList);
	delete pList;
}

uint RecentItems::Applications(RecentPath *pOut, uint uMax)
{
	RecentList *pList = Load();
	uint uCount = 0;
	while(uCount < pList->uApplications && uCount < uMax)
	{
		pOut[uCount] = pList->Applications[uCount];
		uCount++;
	}
	delete pList;
	return uCount;
}

uint RecentItems::WithFiles(RecentPath *pOut, uint uMax)
{
	RecentList *pList = Load();
	uint uCount = 0;
	for(uint uAt = 0; uAt < pList->uFiles && uCount < uMax; uAt++)
	{
		uint uSeen = 0;
		while(uSeen < uCount && strcmpi(pOut[uSeen].sPath, pList->Files[uAt].sApplication) != 0)
		{
			uSeen++;
		}
		if(uSeen == uCount)
		{
			snprintf(pOut[uCount++].sPath, APPLICATION_MAX_PATH, "%s", pList->Files[uAt].sApplication);
		}
	}
	delete pList;
	return uCount;
}

uint RecentItems::Files(const char *sApplication, RecentPath *pOut, uint uMax)
{
	char sName[FILE_MAX_NAME];
	RecentItems::NameOf(sApplication, sName);
	RecentList *pList = Load();
	uint uCount = 0;
	for(uint uAt = 0; uAt < pList->uFiles && uCount < uMax; uAt++)
	{
		if(strcmpi(pList->Files[uAt].sApplication, sName) == 0)
		{
			snprintf(pOut[uCount++].sPath, APPLICATION_MAX_PATH, "%s", pList->Files[uAt].sPath);
		}
	}
	delete pList;
	return uCount;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
