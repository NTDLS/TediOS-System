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
#include "../sprintf.H"
#include "../Application/API.h"
#include "../Text/Text.h"
#include "../Imaging/ApplicationIcon.h"
#include "FileIcons.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ASSOCIATIONS_FILE	"System\\Associations.yaml"
#define SHORTCUT_ENDING		".lnk"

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

//Whether the path ends with this, like ".lnk".
static bool Ends(const char *sPath, const char *sEnding)
{
	const size_t uPath = strlen(sPath);
	const size_t uEnding = strlen(sEnding);
	return uPath > uEnding && strcmpi(sPath + uPath - uEnding, sEnding) == 0;
}

//The icon of "icons:" for the extension of sPath.
static const Image *OfExtension(const char *sPath, int iSize)
{
	const char *sName = sPath + LastIndexOf(sPath, '\\') + 1;
	const int iDot = LastIndexOf(sName, '.');
	if(iDot < 0 || !sName[iDot + 1])
	{
		return NULL;
	}
	const char *sExtension = sName + iDot + 1;
	SYSFILEINFO Target;
	if(FileSystem::GetFileInfo(sPath, &Target) && (Target.uAttributes & FILEATTRIB_DIRECTORY))
	{
		return NULL;
	}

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

//The value of a shortcut without spaces around it, "" if it is not there or too long.
static void Value(const DataDocument *pDocument, const char *sName, char *sOut)
{
	const char *sText = pDocument->GetText(sName, "");
	snprintf(sOut, APPLICATION_MAX_PATH, "%s", (strlen(sText) < APPLICATION_MAX_PATH) ? sText : "");
	Trim(sOut);
}

//A path of a shortcut that starts with "\" is on the disk of the shortcut, like where FileTools opens it.
static void OnItsDisk(char *sValue, const char *sShortcut)
{
	const uint uLength = strlen(sValue);
	if(sValue[0] != '\\' || !sShortcut[0] || sShortcut[1] != ':' || uLength + 3 > APPLICATION_MAX_PATH)
	{
		return;
	}
	memmove(sValue + 2, sValue, uLength + 1);
	sValue[0] = sShortcut[0];
	sValue[1] = ':';
}

//The icon that a shortcut names, or else that of what it opens. NULL if it can not be read.
static const Image *OfShortcut(const char *sPath, int iSize)
{
	DataDocument Document;
	if(!Document.Load(sPath))
	{
		return NULL;
	}
	//"icon: path" or "icon: [small, large]".
	const DataNode *pIcon = Document.Find("icon");
	const bool bOne = !pIcon || pIcon->Kind() == DATA_VALUE;
	const DataNode *pSmall = bOne ? pIcon : pIcon->First();
	const DataNode *pLarge = (bOne || !pSmall) ? NULL : pSmall->Next();
	const Image *pNamed = ApplicationIcon::GetNamed(TextOf(pSmall), TextOf(pLarge), sPath, iSize);
	if(pNamed)
	{
		return pNamed;
	}

	char sTarget[APPLICATION_MAX_PATH];
	Value(&Document, "file", sTarget);
	OnItsDisk(sTarget, sPath);
	if(sTarget[0])
	{
		//A shortcut to a shortcut is not followed: it could be its own.
		return Ends(sTarget, APPLICATION_EXTENSION) ? ApplicationIcon::Get(sTarget, iSize) : OfExtension(sTarget, iSize);
	}
	char sApplication[APPLICATION_MAX_PATH];
	Value(&Document, "application", sTarget);
	OnItsDisk(sTarget, sPath);
	return (sTarget[0] && FindInstalledApplication(sTarget, sApplication)) ? ApplicationIcon::Get(sApplication, iSize) : NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const Image *FileIcons::Get(const char *sPath, int iSize)
{
	if(Ends(sPath, APPLICATION_EXTENSION))
	{
		return ApplicationIcon::Get(sPath, iSize);
	}
	return Ends(sPath, SHORTCUT_ENDING) ? OfShortcut(sPath, iSize) : OfExtension(sPath, iSize);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
