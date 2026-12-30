////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETOOLS_FILEPATHS_CPP_
#define _FILETOOLS_FILEPATHS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of FilePaths.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Associations/FileAssociations.h"
#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"

#include "FilePaths.h"
#include "Shortcut.h"
#include "ViewSettings.h"

#define ASSOCIATIONS_AGE	2000	//Milliseconds.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_DISKS	26

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FilePaths::Join(char *sOut, const char *sDirectory, const char *sName)
{
	const uint uLength = strlen(sDirectory);
	snprintf(sOut, APPLICATION_MAX_PATH, "%s%s%s", sDirectory, (uLength > 0 && sDirectory[uLength - 1] == '\\') ? "" : "\\", sName);
}

const char *FilePaths::NameOf(const char *sPath)
{
	return sPath + LastIndexOf(sPath, '\\') + 1;
}

void FilePaths::ParentOf(const char *sPath, char *sOut)
{
	strcpy(sOut, sPath);
	const int iSlash = LastIndexOf(sOut, '\\');
	sOut[(iSlash > 2) ? iSlash : 3] = '\0';
}

bool FilePaths::IsRoot(const char *sPath)
{
	return strlen(sPath) <= 3;
}

bool FilePaths::IsInside(const char *sPath, const char *sDirectory)
{
	const uint uLength = strlen(sDirectory);
	return strnicmp(sPath, sDirectory, uLength) == 0
		&& (sPath[uLength] == '\0' || sPath[uLength] == '\\' || (uLength > 0 && sDirectory[uLength - 1] == '\\'));
}

bool FilePaths::HasExtension(const char *sName, const char *sExtension)
{
	const uint uName = strlen(sName);
	const uint uExtension = strlen(sExtension);
	return uName > uExtension && strcmpi(sName + uName - uExtension, sExtension) == 0;
}

bool FilePaths::IsShortcut(const char *sName)
{
	return HasExtension(sName, SHORTCUT_EXTENSION);
}

bool FilePaths::IsApplication(const char *sName)
{
	return HasExtension(sName, APPLICATION_EXTENSION);
}

bool FilePaths::IsDirectory(const char *sPath)
{
	SYSFILEINFO Info;
	return FileSystem::GetFileInfo(sPath, &Info) && (Info.uAttributes & FILEATTRIB_DIRECTORY);
}

bool FilePaths::Exists(const char *sPath)
{
	SYSFILEINFO Info;
	return FileSystem::GetFileInfo(sPath, &Info);
}

bool FilePaths::GetDisk(const char *sPath, SYSDISKINFO *pOut)
{
	SYSDISKINFO *pDisks = (SYSDISKINFO *)malloc(MAX_DISKS * sizeof(SYSDISKINFO));
	if(!pDisks)
	{
		return false;
	}
	uint uCount = FileSystem::ListDisks(pDisks, MAX_DISKS);
	uCount = (uCount > MAX_DISKS) ? MAX_DISKS : uCount;
	bool bFound = false;
	for(uint uDisk = 0; uDisk < uCount && !bFound; uDisk++)
	{
		if(pDisks[uDisk].cLetter == ToUpper(sPath[0]))
		{
			*pOut = pDisks[uDisk];
			bFound = true;
		}
	}
	free(pDisks);
	return bFound;
}

bool FilePaths::IsReadOnly(const char *sPath)
{
	SYSDISKINFO Disk;
	return !GetDisk(sPath, &Disk) || Disk.bReadOnly;
}

//Does System\Associations.yaml have the extension? The file is read again when it was read a while ago: names come by the hundred.
static bool IsAssociated(const char *sName)
{
	static DataDocument *pDocument;
	static uint uRead;
	if(!pDocument || GetTickCount() - uRead >= ASSOCIATIONS_AGE)
	{
		delete pDocument;
		pDocument = new DataDocument;
		char sWhy[ASSOCIATIONS_WHY_SIZE];
		(void)FileAssociations::Load(pDocument, sWhy);	//With a mistake in it there are none.
		uRead = GetTickCount();
	}
	return FileAssociations::ApplicationsFor(pDocument, sName) != NULL;
}

uint FilePaths::KnownExtension(const char *sName)
{
	const int iDot = LastIndexOf(sName, '.');
	if(iDot <= 0 || !(IsShortcut(sName) || IsApplication(sName) || IsAssociated(sName)))
	{
		return 0;
	}
	return (uint)(strlen(sName) - iDot);
}

void FilePaths::DisplayName(const char *sName, char *sOut)
{
	strcpy(sOut, sName);
	if(!ViewSettings::ShowExtensions())
	{
		sOut[strlen(sOut) - KnownExtension(sName)] = '\0';
	}
}

void FilePaths::TypeText(const SYSFILEINFO *pInfo, char *sOut, uint uSize)
{
	const int iDot = LastIndexOf(pInfo->sName, '.');
	if(pInfo->uAttributes & FILEATTRIB_DIRECTORY)
	{
		snprintf(sOut, uSize, "Directory");
	}
	else if(IsShortcut(pInfo->sName))
	{
		snprintf(sOut, uSize, "Shortcut");
	}
	else if(IsApplication(pInfo->sName))
	{
		snprintf(sOut, uSize, "Application");
	}
	else if(iDot <= 0 || !pInfo->sName[iDot + 1])
	{
		snprintf(sOut, uSize, "File");
	}
	else{
		snprintf(sOut, uSize, "%s", pInfo->sName + iDot + 1);
		UCase(sOut);
		strncat(sOut, " file", uSize - strlen(sOut) - 1);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

PathList::PathList(void)
{
	this->sPaths = NULL;
	this->uCount = 0;
	this->uSpace = 0;
}

PathList::~PathList(void)
{
	this->Clear();
	free(this->sPaths);
}

bool PathList::Add(const char *sPath)
{
	if(this->uCount >= this->uSpace)
	{
		const uint uNew = this->uSpace ? this->uSpace * 2 : 8;
		char **sNew = (char **)realloc(this->sPaths, uNew * sizeof(char *));
		if(!sNew)
		{
			return false;
		}
		this->sPaths = sNew;
		this->uSpace = uNew;
	}
	char *sCopy = DuplicateText(sPath);
	if(!sCopy)
	{
		return false;
	}
	this->sPaths[this->uCount++] = sCopy;
	return true;
}

bool PathList::AddAll(const char *const *sFrom, uint uFrom)
{
	for(uint uPath = 0; uPath < uFrom; uPath++)
	{
		if(!this->Add(sFrom[uPath]))
		{
			return false;
		}
	}
	return true;
}

void PathList::Clear(void)
{
	for(uint uPath = 0; uPath < this->uCount; uPath++)
	{
		free(this->sPaths[uPath]);
	}
	this->uCount = 0;
}

void PathList::Describe(char *sOut, uint uSize) const
{
	if(this->uCount == 1)
	{
		char sName[FILE_MAX_NAME];
		if(FilePaths::IsDirectory(this->sPaths[0]))
		{
			snprintf(sName, sizeof(sName), "%s", FilePaths::NameOf(this->sPaths[0]));
		}
		else{
			FilePaths::DisplayName(FilePaths::NameOf(this->sPaths[0]), sName);
		}
		snprintf(sOut, uSize, "%s", sName);
	}
	else{
		snprintf(sOut, uSize, "%u items", this->uCount);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
