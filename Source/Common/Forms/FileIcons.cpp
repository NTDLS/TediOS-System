////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_FILEICONS_CPP_
#define _FORMS_FILEICONS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    FileIcons, see FileIcons.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../Application/API.h"
#include "../Text/Text.h"
#include "../Imaging/ApplicationIcon.h"
#include "FileIcons.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ASSOCIATIONS_FILE	"System\\Associations.yaml"

//The file is read again only when it has changed: a list asks for each of its files. All zero at the start: no constructors.
static Mutex IconLock;
static DataDocument *pIconDocument;
static char sIconFile[APPLICATION_MAX_PATH];
static ui64 uIconBytes;
static SYSFILETIME IconModified;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The text of a value, "" if it has none.
static const char *TextOf(const DataNode *pValue)
{
	return (pValue && pValue->Text()) ? pValue->Text() : "";
}

//A value of "extensions:" is this extension, with or without its dot.
static bool IsExtension(const DataNode *pValue, const char *sExtension)
{
	const char *sText = TextOf(pValue);
	return strcmpi((sText[0] == '.') ? sText + 1 : sText, sExtension) == 0;
}

//"extensions: png" or "extensions: [png, bmp]".
static bool HasExtension(const DataNode *pExtensions, const char *sExtension)
{
	if(!pExtensions || pExtensions->Kind() == DATA_VALUE)
	{
		return pExtensions && IsExtension(pExtensions, sExtension);
	}
	for(const DataNode *pValue = pExtensions->First(); pValue; pValue = pValue->Next())
	{
		if(IsExtension(pValue, sExtension))
		{
			return true;
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const Image *FileIcons::Get(const char *sFile, int iSize)
{
	const char *sName = sFile + LastIndexOf(sFile, '\\') + 1;
	const int iDot = LastIndexOf(sName, '.');
	if(iDot < 0 || !sName[iDot + 1])
	{
		return NULL;
	}
	const char *sExtension = sName + iDot + 1;

	MutexGuard Guard(&IconLock);

	SYSFILEINFO Info;
	if((!sIconFile[0] || !FileSystem::GetFileInfo(sIconFile, &Info))
		&& (!FindSystemFile(ASSOCIATIONS_FILE, sIconFile) || !FileSystem::GetFileInfo(sIconFile, &Info)))
	{
		sIconFile[0] = '\0';
		return NULL;
	}
	if(!pIconDocument || uIconBytes != Info.uSize || memcmp(&IconModified, &Info.Modified, sizeof(SYSFILETIME)) != 0)
	{
		if(!pIconDocument)
		{
			pIconDocument = new DataDocument();
		}
		(void)pIconDocument->Load(sIconFile);	//One with a mistake is empty: no icons. Opening a file says what is wrong.
		uIconBytes = Info.uSize;
		IconModified = Info.Modified;
	}

	const DataNode *pList = pIconDocument->Find("icons");
	for(const DataNode *pItem = pList ? pList->First() : NULL; pItem; pItem = pItem->Next())
	{
		if(HasExtension(pItem->Child("extensions"), sExtension))
		{
			//"icon: path" or "icon: [small, large]".
			const DataNode *pIcon = pItem->Child("icon");
			const bool bOne = !pIcon || pIcon->Kind() == DATA_VALUE;
			const DataNode *pSmall = bOne ? pIcon : pIcon->First();
			const DataNode *pLarge = (bOne || !pSmall) ? NULL : pSmall->Next();
			return ApplicationIcon::GetNamed(TextOf(pSmall), TextOf(pLarge), sIconFile, iSize);
		}
	}
	return NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
