////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _ASSOCIATIONS_FILEASSOCIATIONS_CPP_
#define _ASSOCIATIONS_FILEASSOCIATIONS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"
#include "../Application/API.h"
#include "AssociationsFile.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ASSOCIATIONS_DIRECTORY	"System"
#define ASSOCIATIONS_FILE	ASSOCIATIONS_DIRECTORY "\\Associations.yaml"

static const char sHeader[] =
	"# Which applications open which files, for Desktop and Explore. It is read each time a file is opened, so a change works at once.\r\n"
	"# The first application opens the file, all of them are in the menu \"Open with\". The form \"Open with\" writes this file again when it\r\n"
	"# remembers a choice, without comments that were added. See Documentation/Libraries/Associations.md.\r\n"
	"\r\n"
	"associations:\r\n";

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static const char *NameOf(const char *sPath)
{
	return sPath + LastIndexOf(sPath, '\\') + 1;
}

const char *FileAssociations::ExtensionOf(const char *sFile)
{
	const char *sName = NameOf(sFile);
	const int iDot = LastIndexOf(sName, '.');
	return (iDot < 0) ? "" : sName + iDot + 1;
}

const DataNode *FileAssociations::FirstValue(const DataNode *pNode)
{
	return !pNode ? NULL : (pNode->Kind() == DATA_VALUE) ? pNode : pNode->First();
}

const DataNode *FileAssociations::NextValue(const DataNode *pNode, const DataNode *pValue)
{
	return (pValue == pNode) ? NULL : pValue->Next();
}

//A value of "extensions:" is this extension, with or without its dot.
static bool IsExtension(const DataNode *pValue, const char *sExtension)
{
	const char *sText = pValue->Text();
	return sText && strcmpi((sText[0] == '.') ? sText + 1 : sText, sExtension) == 0;
}

const DataNode *FileAssociations::ApplicationsFor(const DataDocument *pDocument, const char *sFile)
{
	const char *sExtension = ExtensionOf(sFile);
	const DataNode *pList = sExtension[0] ? pDocument->Find("associations") : NULL;
	for(const DataNode *pItem = pList ? pList->First() : NULL; pItem; pItem = pItem->Next())
	{
		const DataNode *pApplications = pItem->Child("applications");
		const DataNode *pExtensions = pItem->Child("extensions");
		const DataNode *pApplication = FirstValue(pApplications);
		if(!pApplication || !pApplication->Text())
		{
			continue;
		}
		for(const DataNode *pValue = FirstValue(pExtensions); pValue; pValue = NextValue(pExtensions, pValue))
		{
			if(IsExtension(pValue, sExtension))
			{
				return pApplications;
			}
		}
	}
	return NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const char *FileAssociations::TypeName(const DataDocument *pDocument, const char *sFile)
{
	const char *sExtension = ExtensionOf(sFile);
	const DataNode *pList = sExtension[0] ? pDocument->Find("types") : NULL;
	for(const DataNode *pItem = pList ? pList->First() : NULL; pItem; pItem = pItem->Next())
	{
		const DataNode *pName = FirstValue(pItem->Child("name"));
		const DataNode *pExtensions = pItem->Child("extensions");
		for(const DataNode *pValue = FirstValue(pExtensions); pValue && pName; pValue = NextValue(pExtensions, pValue))
		{
			if(IsExtension(pValue, sExtension))
			{
				return pName->Text();
			}
		}
	}
	return NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileAssociations::Load(DataDocument *pDocument, char *sWhy)
{
	char sPath[APPLICATION_MAX_PATH];
	sWhy[0] = '\0';
	if(!FindSystemFile(ASSOCIATIONS_FILE, sPath))
	{
		pDocument->Clear();
		return true;
	}
	if(pDocument->Load(sPath))
	{
		return true;
	}
	if(pDocument->ErrorLine())
	{
		snprintf(sWhy, ASSOCIATIONS_WHY_SIZE, "%s: %s, line %u.", sPath, pDocument->ErrorText(), pDocument->ErrorLine());
	}
	else{
		snprintf(sWhy, ASSOCIATIONS_WHY_SIZE, "%s: %s.", sPath, pDocument->ErrorText());
	}
	return false;
}

bool FileAssociations::Find(const char *sFile, char *sOut, char *sWhy)
{
	DataDocument Document;
	if(!Load(&Document, sWhy))
	{
		return false;
	}
	const DataNode *pApplications = ApplicationsFor(&Document, sFile);
	if(!pApplications)
	{
		return false;
	}
	//Not every disk has every application, so the next one can open it too.
	for(const DataNode *pValue = FirstValue(pApplications); pValue; pValue = NextValue(pApplications, pValue))
	{
		if(pValue->Text() && FindInstalledApplication(pValue->Text(), sOut))
		{
			return true;
		}
	}
	snprintf(sWhy, ASSOCIATIONS_WHY_SIZE, "The app for %s, \"%s\", is not there.", NameOf(sFile), FirstValue(pApplications)->Text());
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool FileAssociations::SameApplication(const char *sOne, const char *sOther)
{
	char sOnePath[APPLICATION_MAX_PATH];
	char sOtherPath[APPLICATION_MAX_PATH];
	return strcmpi(sOne, sOther) == 0 || (FindInstalledApplication(sOne, sOnePath) && FindInstalledApplication(sOther, sOtherPath)
		&& strcmpi(sOnePath, sOtherPath) == 0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
//Changing it:

bool FileAssociations::SetDefault(const char *sFile, const char *sApplication, char *sWhy)
{
	AssociationsFile Settings;
	if(!Settings.Load(sWhy))
	{
		return false;	//One with a mistake is not replaced.
	}
	char sExtension[ASSOCIATIONS_EXTENSION_SIZE];
	CopyText(sExtension, sizeof(sExtension), ExtensionOf(sFile));
	if(!sExtension[0])
	{
		snprintf(sWhy, ASSOCIATIONS_WHY_SIZE, "%s has no extension.", NameOf(sFile));
		return false;
	}
	for(char *pChar = sExtension; *pChar; pChar++)
	{
		*pChar = (*pChar >= 'A' && *pChar <= 'Z') ? *pChar + 'a' - 'A' : *pChar;
	}
	FileType Old;
	if(Settings.Get(sExtension, &Old) && Old.Applications.Count() && SameApplication(Old.Applications.Get(0), sApplication))
	{
		return true;	//It is the first one already.
	}
	AssociationValues Applications;
	bool bMade = Applications.Add(sApplication);
	for(uint uApp = 0; uApp < Old.Applications.Count() && bMade; uApp++)
	{
		bMade = SameApplication(Old.Applications.Get(uApp), sApplication) || Applications.Add(Old.Applications.Get(uApp));
	}
	if(!bMade || !Settings.SetApplications(sExtension, &Applications))
	{
		snprintf(sWhy, ASSOCIATIONS_WHY_SIZE, "There is not enough memory.");
		return false;
	}
	return Settings.Save(sWhy);
}

bool FileAssociations::RemoveApplication(const char *sExtension, const char *sApplication, char *sWhy)
{
	AssociationsFile Settings;
	if(!Settings.Load(sWhy))
	{
		return false;
	}
	FileType Old;
	AssociationValues Applications;
	bool bMade = Settings.Get(sExtension, &Old);
	for(uint uApp = 0; uApp < Old.Applications.Count() && bMade; uApp++)
	{
		bMade = SameApplication(Old.Applications.Get(uApp), sApplication) || Applications.Add(Old.Applications.Get(uApp));
	}
	if(bMade && Applications.Count() == Old.Applications.Count())
	{
		return true;	//It was not there.
	}
	if(!bMade || !Settings.SetApplications(sExtension, &Applications))
	{
		snprintf(sWhy, ASSOCIATIONS_WHY_SIZE, "There is not enough memory.");
		return false;
	}
	return Settings.Save(sWhy);
}

bool FileAssociations::AddIcon(const char *sExtension, const char *sSmall, const char *sLarge, char *sWhy)
{
	AssociationsFile Settings;
	if(!Settings.Load(sWhy))
	{
		return false;
	}
	if(!Settings.AddIcon(sExtension, sSmall, sLarge))
	{
		snprintf(sWhy, ASSOCIATIONS_WHY_SIZE, "There is not enough memory.");
		return false;
	}
	return Settings.Save(sWhy);
}

bool FileAssociations::RemoveIcon(const char *sExtension, const char *sSmall, char *sWhy)
{
	AssociationsFile Settings;
	return Settings.Load(sWhy) && Settings.RemoveIcon(sExtension, sSmall) && Settings.Save(sWhy);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
