////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETOOLS_APPMENUS_CPP_
#define _FILETOOLS_APPMENUS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The items of applications in the menus for files, see AppMenus.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"
#include "../Application/API.h"
#include "../Application/API/AppSettings.h"
#include "../Associations/FileAssociations.h"
#include "../Forms/FileIcons.h"
#include "../Text/TextParser.h"

#include "AppMenus.h"
#include "Shortcut.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define APPMENUS_APPLICATION	"Explore"
#define APPMENUS_FILE			"ContextMenu.yaml"
#define APPMENUS_ICON_SIZE		16

static const char sHeader[] =
	"# The items of applications in the menus for files, in Explore and on the desktop. It is read each time a menu opens.\r\n"
	"# See Documentation/Guide/ContextMenus.md. AppMenus::Register() writes this file again, without comments that were added.\r\n"
	"\r\n"
	"items:\r\n";

typedef struct _tag_For_Name {
	uint uFor;
	const char *sName;
} FORNAME;

static const FORNAME gForNames[] = {
	{ APPMENU_FILE, "file" },
	{ APPMENU_DIRECTORY, "directory" },
	{ APPMENU_EMPTY, "empty" }
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Reading:

static const char *TextOf(const DataNode *pItem, const char *sName)
{
	const DataNode *pNode = pItem->Child(sName);
	return pNode ? pNode->Text() : NULL;
}

//APPMENU_* of "for:", files when there is none. 0 if it has a word that is not one of them.
static uint ForOf(const DataNode *pItem)
{
	const DataNode *pList = pItem->Child("for");
	if(!pList)
	{
		return APPMENU_FILE;
	}
	uint uFor = 0;
	for(const DataNode *pValue = FileAssociations::FirstValue(pList); pValue; pValue = FileAssociations::NextValue(pList, pValue))
	{
		uint uFound = 0;
		for(uint uName = 0; uName < sizeof(gForNames) / sizeof(gForNames[0]); uName++)
		{
			if(pValue->Text() && strcmpi(pValue->Text(), gForNames[uName].sName) == 0)
			{
				uFound = gForNames[uName].uFor;
			}
		}
		if(!uFound)
		{
			return 0;
		}
		uFor |= uFound;
	}
	return uFor;
}

static bool IsSingle(const DataNode *pItem)
{
	const char *sSingle = TextOf(pItem, "single");
	return sSingle && (strcmpi(sSingle, "true") == 0 || strcmpi(sSingle, "yes") == 0);
}

static bool IsDrag(const DataNode *pItem)
{
	const char *sDrag = TextOf(pItem, "drag");
	return sDrag && (strcmpi(sDrag, "true") == 0 || strcmpi(sDrag, "yes") == 0);
}

static bool HasOneOf(const char *sFile, const DataNode *pExtensions)
{
	const char *sExtension = FileAssociations::ExtensionOf(sFile);
	for(const DataNode *pValue = FileAssociations::FirstValue(pExtensions); pValue;
		pValue = FileAssociations::NextValue(pExtensions, pValue))
	{
		const char *sText = pValue->Text();
		if(sText && strcmpi((sText[0] == '.') ? sText + 1 : sText, sExtension) == 0)
		{
			return true;
		}
	}
	return false;
}

//Every selected path has to fit.
static bool Fits(const DataNode *pItem, uint uFor, const PathList *pSelected)
{
	if(!pSelected->Count())
	{
		return (uFor & APPMENU_EMPTY) != 0;
	}
	if(IsSingle(pItem) && pSelected->Count() != 1)
	{
		return false;
	}
	const DataNode *pExtensions = pItem->Child("extensions");
	for(uint uPath = 0; uPath < pSelected->Count(); uPath++)
	{
		const bool bDirectory = FilePaths::IsDirectory(pSelected->Get(uPath));
		if(!(uFor & (bDirectory ? APPMENU_DIRECTORY : APPMENU_FILE))
			|| (!bDirectory && pExtensions && !HasOneOf(pSelected->Get(uPath), pExtensions)))
		{
			return false;
		}
	}
	return true;
}

//False if there is a file and it can not be read. Without a file the document is empty.
static bool Load(DataDocument *pDocument)
{
	char sPath[APPLICATION_MAX_PATH];
	AppSettings::GetPath(APPMENUS_APPLICATION, APPMENUS_FILE, sPath);
	if(!FilePaths::Exists(sPath))
	{
		pDocument->Clear();
		return true;
	}
	return pDocument->Load(sPath);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The menu:

static char *CopyText(const char *sText)
{
	char *sCopy = (char *)malloc(strlen(sText) + 1);
	if(sCopy)
	{
		strcpy(sCopy, sText);
	}
	return sCopy;
}

ApplicationMenu::ApplicationMenu(void)
{
	this->pMenu = NULL;
	this->pPlace = NULL;
	this->uAdded = 0;
	this->uEntries = 0;
	this->pChosen = NULL;
	this->bDrag = false;
}

ApplicationMenu::~ApplicationMenu(void)
{
	//The menu itself may be gone already, only the texts are left to free.
	for(uint uEntry = 0; uEntry < this->uEntries; uEntry++)
	{
		free(this->Entries[uEntry].sApplication);
		free(this->Entries[uEntry].sArguments);
	}
}

void ApplicationMenu::AddTo(ContextMenu *pMenu)
{
	this->pMenu = pMenu;
	this->pPlace = pMenu->Add("");
	this->pPlace->SetVisible(false);
}

void ApplicationMenu::Empty(void)
{
	for(uint uItem = 0; uItem < this->uAdded; uItem++)
	{
		this->pMenu->Remove(this->pAdded[uItem]);
	}
	this->uAdded = 0;
	for(uint uEntry = 0; uEntry < this->uEntries; uEntry++)
	{
		free(this->Entries[uEntry].sApplication);
		free(this->Entries[uEntry].sArguments);
	}
	this->uEntries = 0;
	this->pChosen = NULL;
}

void ApplicationMenu::Keep(MenuItem *pItem)
{
	//The line in front of the items, when something is above them.
	if(!this->uAdded)
	{
		MenuItem *pBefore = NULL;
		for(MenuItem *pOther = this->pMenu->First(); pOther && pOther != pItem; pOther = this->pMenu->Next(pOther))
		{
			pBefore = pOther->Visible() ? pOther : pBefore;
		}
		if(pBefore)
		{
			this->pMenu->InsertSeparator(pItem);
			MenuItem *pLine = this->pMenu->First();
			while(this->pMenu->Next(pLine) != pItem)
			{
				pLine = this->pMenu->Next(pLine);
			}
			this->pAdded[this->uAdded++] = pLine;
		}
	}
	this->pAdded[this->uAdded++] = pItem;
}

void ApplicationMenu::Fill(const PathList *pSelected, const char *sDirectory, bool bForDrag)
{
	this->Empty();
	this->bDrag = bForDrag;
	DataDocument Document;
	bool bMistake = !Load(&Document);
	const DataNode *pList = bMistake ? NULL : Document.Find("items");
	for(const DataNode *pItem = pList ? pList->First() : NULL; pItem && this->uEntries < APPMENU_MAX_ITEMS; pItem = pItem->Next())
	{
		const char *sText = TextOf(pItem, "text");
		const char *sApplication = TextOf(pItem, "application");
		const uint uFor = ForOf(pItem);
		if(!sText || !sApplication || !uFor)
		{
			bMistake = true;
			continue;
		}
		char sPath[APPLICATION_MAX_PATH];
		if(IsDrag(pItem) != bForDrag || !Fits(pItem, uFor, pSelected) || !FindInstalledApplication(sApplication, sPath))
		{
			continue;
		}
		const char *sArguments = TextOf(pItem, "arguments");
		ENTRY *pEntry = &this->Entries[this->uEntries];
		pEntry->sApplication = CopyText(sPath);
		pEntry->sArguments = CopyText(sArguments ? sArguments : "");
		if(!pEntry->sApplication || !pEntry->sArguments)
		{
			free(pEntry->sApplication);
			free(pEntry->sArguments);
			break;
		}
		this->uEntries++;

		MenuItem *pNew;
		const char *sMenu = TextOf(pItem, "menu");
		if(sMenu && sMenu[0])
		{
			//The submenu of that name, which the first of its items makes.
			MenuItem *pSub = NULL;
			for(uint uItem = 0; uItem < this->uAdded && !pSub; uItem++)
			{
				pSub = (this->pAdded[uItem]->SubMenu() && strcmp(this->pAdded[uItem]->Text(), sMenu) == 0) ? this->pAdded[uItem] : NULL;
			}
			if(!pSub)
			{
				pSub = this->pMenu->Insert(this->pPlace, sMenu);
				(void)pSub->AddSubMenu();
				this->Keep(pSub);
			}
			pNew = pSub->SubMenu()->Add(sText, this, &ApplicationMenu::OnItem);
		}
		else{
			pNew = this->pMenu->Insert(this->pPlace, sText, this, &ApplicationMenu::OnItem);
			this->Keep(pNew);
		}
		pNew->SetTag(pEntry);
		pNew->SetImage(FileIcons::Get(sPath, APPMENUS_ICON_SIZE));
	}
	if(bMistake)
	{
		MenuItem *pItem = this->pMenu->Insert(this->pPlace, "Mistake in " APPMENUS_FILE);
		pItem->SetEnabled(false);
		this->Keep(pItem);
	}
}

void ApplicationMenu::OnItem(Component *pSender)
{
	this->pChosen = (const ENTRY *)static_cast<MenuItem *>(pSender)->Tag();
	this->Chosen.Raise(this);
}

//A word of "arguments:" with {file}, {files} and {directory} replaced. False without memory.
static bool Expand(DataText *pOut, const char *sWord, const char *sFile, const char *sDirectory)
{
	bool bOk = true;
	while(*sWord && bOk)
	{
		const char *sValue = NULL;
		uint uLength = 0;
		if(strnicmp(sWord, "{file}", 6) == 0)
		{
			sValue = sFile;
			uLength = 6;
		}
		else if(strnicmp(sWord, "{files}", 7) == 0)
		{
			sValue = sFile;
			uLength = 7;
		}
		else if(strnicmp(sWord, "{directory}", 11) == 0)
		{
			sValue = sDirectory;
			uLength = 11;
		}
		if(sValue)
		{
			bOk = pOut->Add(sValue, strlen(sValue));
			sWord += uLength;
		}
		else{
			bOk = pOut->Add(*sWord++);
		}
	}
	return bOk;
}

bool ApplicationMenu::Start(const PathList *pSelected, const char *sDirectory, Form *pOwner, uint *pId)
{
	if(!this->pChosen)
	{
		return false;
	}
	//A single selected directory is the directory of the item, like for a right click on it.
	const char *sFile = pSelected->Count() ? pSelected->Get(0) : "";
	const char *sIn = (!this->bDrag && pSelected->Count() == 1 && FilePaths::IsDirectory(sFile)) ? sFile : sDirectory;

	PathList Words;
	bool bOk = true;
	const char *sRest = this->pChosen->sArguments;
	char *sWord;
	while(bOk && (sWord = TakeArgument(&sRest)) != NULL)
	{
		if(strcmpi(sWord, "{files}") == 0)
		{
			bOk = Words.AddAll(pSelected->All(), pSelected->Count());
		}
		else{
			DataText Text;
			Text.Init();
			bOk = Expand(&Text, sWord, sFile, sIn);
			char *sExpanded = bOk ? Text.Take() : NULL;
			bOk = sExpanded && Words.Add(sExpanded);
			free(sExpanded);
			Text.Free();
		}
		free(sWord);
	}
	char *sArguments = bOk ? JoinArguments(Words.Count(), Words.All()) : NULL;
	if(!sArguments)
	{
		MessageBox::Show(pOwner, "There is not enough memory.", "Files", MB_OK, ICON_ERROR);
		return false;
	}
	const bool bStarted = FileOpener::StartWith(this->pChosen->sApplication, sArguments, sIn, pOwner, pId);
	free(sArguments);
	return bStarted;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Writing:

static bool AddText(DataText *pOut, const char *sText)
{
	return pOut->Add(sText, strlen(sText));
}

//In single quotes, where a ' is written twice.
static bool AddQuoted(DataText *pOut, const char *sText)
{
	bool bOk = pOut->Add('\'');
	for(const char *pChar = sText; *pChar && bOk; pChar++)
	{
		bOk = pOut->Add(*pChar) && (*pChar != '\'' || pOut->Add('\''));
	}
	return bOk && pOut->Add('\'');
}

static bool AddKey(DataText *pOut, const char *sKey, const char *sValue)
{
	return !sValue || !sValue[0] || (AddText(pOut, sKey) && AddQuoted(pOut, sValue) && AddText(pOut, "\r\n"));
}

static bool AddFor(DataText *pOut, uint uFor)
{
	bool bOk = AddText(pOut, "    for: [");
	bool bAny = false;
	for(uint uName = 0; uName < sizeof(gForNames) / sizeof(gForNames[0]) && bOk; uName++)
	{
		if(uFor & gForNames[uName].uFor)
		{
			bOk = (!bAny || AddText(pOut, ", ")) && AddText(pOut, gForNames[uName].sName);
			bAny = true;
		}
	}
	return bOk && AddText(pOut, "]\r\n");
}

//sExtensions is a list like "zip, 7z".
static bool AddEntry(DataText *pOut, const char *sText, const char *sApplication, uint uFor, const char *sExtensions, bool bSingle,
	const char *sArguments, const char *sMenu, bool bDrag)
{
	bool bOk = AddText(pOut, "  - text: ") && AddQuoted(pOut, sText) && AddText(pOut, "\r\n")
		&& AddKey(pOut, "    application: ", sApplication) && AddFor(pOut, uFor);
	if(bOk && sExtensions && sExtensions[0])
	{
		bOk = AddText(pOut, "    extensions: [") && AddText(pOut, sExtensions) && AddText(pOut, "]\r\n");
	}
	return bOk && (!bSingle || AddText(pOut, "    single: true\r\n")) && (!bDrag || AddText(pOut, "    drag: true\r\n"))
		&& AddKey(pOut, "    arguments: ", sArguments) && AddKey(pOut, "    menu: ", sMenu);
}

//An item of the file, written again as it was.
static bool AddOld(DataText *pOut, const DataNode *pItem)
{
	DataText Extensions;
	Extensions.Init();
	bool bOk = true;
	const DataNode *pList = pItem->Child("extensions");
	for(const DataNode *pValue = FileAssociations::FirstValue(pList); pValue && bOk; pValue = FileAssociations::NextValue(pList, pValue))
	{
		if(pValue->Text())
		{
			bOk = (!Extensions.uLength || AddText(&Extensions, ", ")) && AddText(&Extensions, pValue->Text());
		}
	}
	char *sExtensions = bOk ? Extensions.Take() : NULL;
	const char *sText = TextOf(pItem, "text");
	const uint uFor = ForOf(pItem);
	bOk = bOk && AddEntry(pOut, sText ? sText : "", TextOf(pItem, "application"), uFor ? uFor : APPMENU_FILE, sExtensions,
		IsSingle(pItem), TextOf(pItem, "arguments"), TextOf(pItem, "menu"),
		IsDrag(pItem));
	free(sExtensions);
	Extensions.Free();
	return bOk;
}

//To a temporary file first, so the old one stays when the disk is full.
static bool WriteText(const char *sPath, const DataText *pText)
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

bool AppMenus::Register(const char *sApplication, const AppMenuItem *pItems, uint uCount)
{
	DataDocument Document;
	if(!Load(&Document))
	{
		return false;	//One with a mistake is not replaced.
	}
	DataText Text;
	Text.Init();
	bool bOk = AddText(&Text, sHeader);
	const DataNode *pList = Document.Find("items");
	for(const DataNode *pItem = pList ? pList->First() : NULL; pItem && bOk; pItem = pItem->Next())
	{
		const char *sOther = TextOf(pItem, "application");
		if(!sOther || !FileAssociations::SameApplication(sOther, sApplication))
		{
			bOk = AddOld(&Text, pItem);
		}
	}
	for(uint uItem = 0; uItem < uCount && bOk; uItem++)
	{
		const AppMenuItem *pItem = &pItems[uItem];
		bOk = AddEntry(&Text, pItem->sText, sApplication, pItem->uFor, pItem->sExtensions, pItem->bSingle, pItem->sArguments, pItem->sMenu,
			pItem->bDrag);
	}
	char sPath[APPLICATION_MAX_PATH];
	AppSettings::GetPath(APPMENUS_APPLICATION, APPMENUS_FILE, sPath);
	bOk = bOk && WriteText(sPath, &Text);
	Text.Free();
	return bOk;
}

bool AppMenus::Unregister(const char *sApplication)
{
	return AppMenus::Register(sApplication, NULL, 0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
