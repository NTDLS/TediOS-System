////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETOOLS_FILECOMMANDS_CPP_
#define _FILETOOLS_FILECOMMANDS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The menu for files and what its commands do, see FileCommands.h. FileTransfer.cpp copies and moves, FileTrash.cpp deletes and
        restores.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"
#include "../Trash/Trash.h"

#include "FileCommands.h"
#include "TaskPins.h"
#include "FileJob.h"
#include "Shortcut.h"
#include "DiskPropertiesForm.h"
#include "FilePropertiesForm.h"
#include "ViewSettings.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Command_Text {
	uint uCommand;
	uint uGroup;			//A line is between two groups.
	const char *sText;
	uint uKey;
	uint uModifiers;
} COMMANDTEXT;

//In the order of the menu.
static const COMMANDTEXT gCommands[] = {
	{ FILECOMMAND_OPEN, 0, "&Open", 0, 0 },
	{ FILECOMMAND_RUN, 0, "R&un", 0, 0 },
	{ FILECOMMAND_OPEN_WITH, 0, NULL, 0, 0 },
	{ FILECOMMAND_OPEN_LOCATION, 0, "Open &file location", 0, 0 },
	{ FILECOMMAND_PIN, 0, "Pi&n to Task menu", 0, 0 },
	{ FILECOMMAND_RESTORE, 0, "Re&store", 0, 0 },
	{ FILECOMMAND_CUT, 1, "Cu&t", KEY_X, KEYMOD_CTRL },
	{ FILECOMMAND_COPY, 1, "&Copy", KEY_C, KEYMOD_CTRL },
	{ FILECOMMAND_PASTE, 1, "&Paste", KEY_V, KEYMOD_CTRL },
	{ FILECOMMAND_COPY_NAME, 2, "Copy n&ame", 0, 0 },
	{ FILECOMMAND_COPY_PATH, 2, "Cop&y path", KEY_C, KEYMOD_CTRL | KEYMOD_SHIFT },
	{ FILECOMMAND_RENAME, 3, "&Rename...", KEY_F2, 0 },
	{ FILECOMMAND_DELETE, 3, "&Delete", KEY_DELETE, 0 },
	{ FILECOMMAND_DELETE_FOREVER, 3, "Delete for &good...", KEY_DELETE, KEYMOD_SHIFT },
	{ FILECOMMAND_EMPTY_TRASH, 3, "E&mpty the Trash Bin...", 0, 0 },
	{ FILECOMMAND_APPLICATIONS, 4, NULL, 0, 0 },
	{ FILECOMMAND_NEW_DIRECTORY, 5, "&New directory...", KEY_N, KEYMOD_CTRL | KEYMOD_SHIFT },
	{ FILECOMMAND_DISK_PROPERTIES, 6, "D&isk properties...", 0, 0 },
	{ FILECOMMAND_PROPERTIES, 6, "Propert&ies...", KEY_RETURN, KEYMOD_ALT }
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

FileCommands::FileCommands(void)
{
	this->pView = NULL;
	this->uItems = 0;
	this->uOpenWith = 0;
	this->uApplications = 0;
	this->sDropDirectory[0] = '\0';
	this->pDropMove = this->DropMenu.Add("&Move here", this, &FileCommands::OnDropMove);
	this->pDropCopy = this->DropMenu.Add("&Copy here", this, &FileCommands::OnDropCopy);
	this->pDropShortcut = this->DropMenu.Add("Create &shortcut here", this, &FileCommands::OnDropShortcut);
	this->DropApplications.AddTo(&this->DropMenu);
	this->DropApplications.Chosen.Add(this, &FileCommands::OnDropApplication);
	this->DropMenu.AddSeparator();
	this->DropMenu.Add("Cancel");
}

FileCommands::~FileCommands(void)
{
	for(uint uMenu = 0; uMenu < this->uOpenWith; uMenu++)
	{
		delete this->pOpenWith[uMenu];
	}
	for(uint uMenu = 0; uMenu < this->uApplications; uMenu++)
	{
		delete this->pApplications[uMenu];
	}
}

void FileCommands::AddTo(ContextMenu *pMenu, uint uCommands, bool bShortcuts)
{
	uint uGroup = 0;
	bool bAny = false;
	for(uint uIndex = 0; uIndex < sizeof(gCommands) / sizeof(gCommands[0]); uIndex++)
	{
		const COMMANDTEXT *pCommand = &gCommands[uIndex];
		if(!(uCommands & pCommand->uCommand) || this->uItems >= FILECOMMANDS_MAX_ITEMS)
		{
			continue;
		}
		//Their items come with their own line, when there are any: the groups around this place stay as they are.
		if(pCommand->uCommand == FILECOMMAND_APPLICATIONS)
		{
			if(this->uApplications < FILECOMMANDS_MAX_MENUS)
			{
				ApplicationMenu *pNew = new ApplicationMenu();
				pNew->AddTo(pMenu);
				pNew->Chosen.Add(this, &FileCommands::OnApplication);
				this->bEmptyPlace[this->uApplications] = !(uCommands & FILECOMMAND_OPEN);
				this->pApplications[this->uApplications++] = pNew;
			}
			continue;
		}
		if(bAny && pCommand->uGroup != uGroup)
		{
			pMenu->AddSeparator();
		}
		bAny = true;
		uGroup = pCommand->uGroup;
		if(pCommand->uCommand == FILECOMMAND_OPEN_WITH)
		{
			if(this->uOpenWith < FILECOMMANDS_MAX_MENUS)
			{
				OpenWithMenu *pNew = new OpenWithMenu();
				pNew->AddTo(pMenu);
				pNew->Chosen.Add(this, &FileCommands::OnOpenWith);
				this->pOpenWith[this->uOpenWith++] = pNew;
			}
			continue;
		}
		MenuItem *pItem = pMenu->Add(pCommand->sText, this, &FileCommands::OnItem);
		pItem->SetTag((void *)(uintptr_t)pCommand->uCommand);
		if(bShortcuts && pCommand->uKey)
		{
			pItem->SetShortcut(pCommand->uKey, pCommand->uModifiers);
		}
		this->pItems[this->uItems++] = pItem;
	}
	pMenu->Opening.Add(this, &FileCommands::OnOpening);
}

uint FileCommands::Usable(void)
{
	PathList Selected;
	char sDirectory[APPLICATION_MAX_PATH];
	this->pView->SelectedFiles(&Selected);
	this->pView->CurrentDirectory(sDirectory);
	const uint uCount = Selected.Count();

	//The Trash Bin itself is only opened and emptied. What is in it can be restored, or taken out of it.
	bool bTrash = false;
	for(uint uPath = 0; uPath < uCount && !bTrash; uPath++)
	{
		bTrash = TrashBin::IsTrash(Selected.Get(uPath));
	}
	const bool bInTrash = !bTrash && TrashBin::IsTrash(sDirectory);
	if(bTrash || bInTrash)
	{
		uint uTrash = FILECOMMAND_COPY_NAME | FILECOMMAND_COPY_PATH | FILECOMMAND_DISK_PROPERTIES | FILECOMMAND_PROPERTIES;
		uTrash |= TrashBin::IsEmpty() ? 0 : FILECOMMAND_EMPTY_TRASH;
		uTrash |= (bTrash && this->pView->CanOpen(uCount)) ? FILECOMMAND_OPEN : 0;
		uTrash |= (bInTrash && uCount) ? (FILECOMMAND_RESTORE | FILECOMMAND_CUT | FILECOMMAND_COPY | FILECOMMAND_DELETE | FILECOMMAND_DELETE_FOREVER) : 0;
		return uTrash;
	}

	uint uUsable = FILECOMMAND_COPY_NAME | FILECOMMAND_COPY_PATH | FILECOMMAND_DISK_PROPERTIES | FILECOMMAND_PROPERTIES;
	uUsable |= this->pView->CanOpen(uCount) ? FILECOMMAND_OPEN : 0;
	uUsable |= (uCount == 1 && !FilePaths::IsDirectory(Selected.Get(0))) ? FILECOMMAND_OPEN_WITH : 0;
	uUsable |= (uCount == 1 && FilePaths::HasExtension(Selected.Get(0), BATCH_EXTENSION) && !FilePaths::IsDirectory(Selected.Get(0))) ? FILECOMMAND_RUN : 0;
	uUsable |= (uCount == 1 && FilePaths::IsShortcut(Selected.Get(0)) && !FilePaths::IsDirectory(Selected.Get(0))) ? FILECOMMAND_OPEN_LOCATION : 0;
	uUsable |= uCount ? (FILECOMMAND_COPY | FILECOMMAND_PIN) : 0;
	if(!FilePaths::IsReadOnly(sDirectory) && !TrashBin::IsInside(sDirectory))
	{
		uUsable |= FILECOMMAND_NEW_DIRECTORY;
		uUsable |= Clipboard::HasFiles() ? FILECOMMAND_PASTE : 0;
		uUsable |= uCount ? (FILECOMMAND_CUT | FILECOMMAND_DELETE | FILECOMMAND_DELETE_FOREVER) : 0;
		uUsable |= (uCount == 1) ? FILECOMMAND_RENAME : 0;
	}
	return uUsable;
}

void FileCommands::OnOpening(Component *pSender)
{
	const uint uUsable = this->Usable();
	for(uint uItem = 0; uItem < this->uItems; uItem++)
	{
		const uint uCommand = (uint)(uintptr_t)this->pItems[uItem]->Tag();
		this->pItems[uItem]->SetEnabled((uUsable & uCommand) != 0);
		//Only a shortcut has it: for anything else it is not there, instead of gray.
		if(uCommand == FILECOMMAND_OPEN_LOCATION)
		{
			this->pItems[uItem]->SetVisible((uUsable & uCommand) != 0);
		}
	}
	PathList Selected;
	this->pView->SelectedFiles(&Selected);
	const bool bPinned = Selected.Count() > 0 && TaskPins::IsPinned(Selected.Get(0));
	for(uint uItem = 0; uItem < this->uItems; uItem++)
	{
		if((uint)(uintptr_t)this->pItems[uItem]->Tag() == FILECOMMAND_PIN)
		{
			this->pItems[uItem]->SetText(bPinned ? "Unpi&n from Task menu" : "Pi&n to Task menu");
		}
	}
	for(uint uMenu = 0; uMenu < this->uOpenWith; uMenu++)
	{
		this->pOpenWith[uMenu]->SetFile(this->pView->OwnerForm(), (uUsable & FILECOMMAND_OPEN_WITH) ? Selected.Get(0) : NULL);
	}
	//Only the menu that opens reads the file of the applications. Nothing of theirs is for the Trash Bin.
	for(uint uMenu = 0; uMenu < this->uApplications; uMenu++)
	{
		if(this->pApplications[uMenu]->Menu() != pSender)
		{
			continue;
		}
		char sDirectory[APPLICATION_MAX_PATH];
		this->pView->CurrentDirectory(sDirectory);
		bool bTrash = TrashBin::IsTrash(sDirectory) || TrashBin::IsInside(sDirectory);
		for(uint uPath = 0; uPath < Selected.Count() && !bTrash; uPath++)
		{
			bTrash = TrashBin::IsTrash(Selected.Get(uPath));
		}
		PathList None;
		if(bTrash)
		{
			this->pApplications[uMenu]->Empty();
		}
		else{
			this->pApplications[uMenu]->Fill(this->bEmptyPlace[uMenu] ? &None : &Selected, sDirectory);
		}
	}
}

void FileCommands::OnItem(Component *pSender)
{
	this->Run((uint)(uintptr_t)static_cast<MenuItem *>(pSender)->Tag());
}

void FileCommands::OnOpenWith(Component *pSender)
{
	OpenWithMenu *pChosen = static_cast<OpenWithMenu *>(pSender);
	char sDirectory[APPLICATION_MAX_PATH];
	uint uId;
	this->pView->CurrentDirectory(sDirectory);
	if(FileOpener::OpenWith(pChosen->ApplicationPath(), pChosen->File(), sDirectory, this->pView->OwnerForm(), &uId))
	{
		this->pView->ProcessStarted(uId);
	}
}

void FileCommands::OnApplication(Component *pSender)
{
	ApplicationMenu *pChosen = static_cast<ApplicationMenu *>(pSender);
	PathList Selected;
	PathList None;
	char sDirectory[APPLICATION_MAX_PATH];
	uint uId;
	this->pView->SelectedFiles(&Selected);
	this->pView->CurrentDirectory(sDirectory);
	bool bEmpty = false;
	for(uint uMenu = 0; uMenu < this->uApplications; uMenu++)
	{
		bEmpty = bEmpty || (this->pApplications[uMenu] == pChosen && this->bEmptyPlace[uMenu]);
	}
	if(pChosen->Start(bEmpty ? &None : &Selected, sDirectory, this->pView->OwnerForm(), &uId))
	{
		this->pView->ProcessStarted(uId);
	}
}

void FileCommands::RunBatchFile(void)
{
	PathList Selected;
	char sDirectory[APPLICATION_MAX_PATH];
	uint uId;
	this->pView->SelectedFiles(&Selected);
	this->pView->CurrentDirectory(sDirectory);
	if(Selected.Count() == 1 && FileOpener::RunBatchFile(Selected.Get(0), sDirectory, this->pView->OwnerForm(), &uId))
	{
		this->pView->ProcessStarted(uId);
	}
}

//In the view when it can go there, else in Explore.
void FileCommands::OpenLocation(void)
{
	PathList Selected;
	char sTarget[APPLICATION_MAX_PATH];
	uint uId;
	this->pView->SelectedFiles(&Selected);
	if(Selected.Count() != 1 || !FileOpener::Target(Selected.Get(0), sTarget, this->pView->OwnerForm()) || this->pView->ShowFile(sTarget))
	{
		return;
	}
	if(FileOpener::OpenLocation(Selected.Get(0), this->pView->OwnerForm(), &uId))
	{
		this->pView->ProcessStarted(uId);
	}
}

//All of them: off the Task menu when the first one is on it, else onto it.
void FileCommands::PinSelected(void)
{
	PathList Selected;
	this->pView->SelectedFiles(&Selected);
	if(!Selected.Count())
	{
		return;
	}
	const bool bUnpin = TaskPins::IsPinned(Selected.Get(0));
	for(uint uPath = 0; uPath < Selected.Count(); uPath++)
	{
		if(!(bUnpin ? TaskPins::Unpin(Selected.Get(uPath)) : TaskPins::Pin(Selected.Get(uPath))))
		{
			MessageBox::Show(this->pView->OwnerForm(), "It could not be pinned: the Task menu is full, or its list can not be written.",
				"Pin to Task menu", MB_OK, ICON_ERROR);
			return;
		}
	}
	this->pView->ShowStatus(bUnpin ? "Unpinned from the Task menu" : "Pinned to the Task menu");
}

void FileCommands::Run(uint uCommand)
{
	if(this->Usable() & uCommand)
	{
		this->Choose(uCommand);
	}
}

void FileCommands::Choose(uint uCommand)
{
	switch(uCommand)
	{
		case FILECOMMAND_OPEN: this->pView->OpenSelected(); break;
		case FILECOMMAND_RUN: this->RunBatchFile(); break;
		case FILECOMMAND_CUT: this->ToClipboard(true); break;
		case FILECOMMAND_COPY: this->ToClipboard(false); break;
		case FILECOMMAND_PASTE: this->Paste(); break;
		case FILECOMMAND_COPY_NAME: this->CopyText(false); break;
		case FILECOMMAND_COPY_PATH: this->CopyText(true); break;
		case FILECOMMAND_RENAME: this->Rename(); break;
		case FILECOMMAND_DELETE: this->Delete(false); break;
		case FILECOMMAND_DELETE_FOREVER: this->Delete(true); break;
		case FILECOMMAND_RESTORE: this->Restore(); break;
		case FILECOMMAND_EMPTY_TRASH: this->EmptyTrash(); break;
		case FILECOMMAND_NEW_DIRECTORY: this->NewDirectory(); break;
		case FILECOMMAND_DISK_PROPERTIES:
		{
			char sDirectory[APPLICATION_MAX_PATH];
			this->pView->CurrentDirectory(sDirectory);
			DiskPropertiesForm::Show(this->pView->OwnerForm(), sDirectory[0]);
			break;
		}
		case FILECOMMAND_PROPERTIES: this->Properties(); break;
		case FILECOMMAND_PIN: this->PinSelected(); break;
		case FILECOMMAND_OPEN_LOCATION: this->OpenLocation(); break;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileCommands::Fail(const char *sWhat, const char *sPath)
{
	char sText[APPLICATION_MAX_PATH + 128];
	snprintf(sText, sizeof(sText), "%s %s:\n%s.", sWhat, sPath, FileSystem::LastErrorText());
	MessageBox::Show(this->pView->OwnerForm(), sText, "Files", MB_OK, ICON_ERROR);
}

void FileCommands::Properties(void)
{
	PathList Selected;
	this->pView->SelectedFiles(&Selected);
	if(!Selected.Count())
	{
		char sDirectory[APPLICATION_MAX_PATH];
		this->pView->CurrentDirectory(sDirectory);
		if(FilePaths::IsRoot(sDirectory))
		{
			DiskPropertiesForm::Show(this->pView->OwnerForm(), sDirectory[0]);
			return;
		}
		(void)Selected.Add(sDirectory);
	}
	if(FilePropertiesForm::Show(this->pView->OwnerForm(), &Selected))
	{
		this->pView->FilesChanged(NULL);
	}
}

static bool IsValidName(const char *sName)
{
	for(; *sName; sName++)
	{
		if(*sName == '\\' || *sName == '/' || *sName == ':')
		{
			return false;
		}
	}
	return true;
}

bool FileCommands::InputName(const char *sCaption, const char *sPrompt, char *sName, uint uSize)
{
	while(true)
	{
		if(!InputBox::Show(this->pView->OwnerForm(), sCaption, sPrompt, sName, uSize))
		{
			return false;
		}
		Trim(sName);
		if(sName[0] && IsValidName(sName))
		{
			return true;
		}
		MessageBox::Show(this->pView->OwnerForm(), "A name can not be empty or contain \\, / or :.", sCaption, MB_OK, ICON_WARNING);
	}
}

void FileCommands::NewDirectory(void)
{
	char sDirectory[APPLICATION_MAX_PATH];
	char sPath[APPLICATION_MAX_PATH];
	char sName[FILE_MAX_NAME] = "New directory";
	this->pView->CurrentDirectory(sDirectory);
	FilePaths::Join(sPath, sDirectory, sName);
	for(int iNumber = 2; FilePaths::Exists(sPath) && iNumber < 100; iNumber++)
	{
		snprintf(sName, sizeof(sName), "New directory (%d)", iNumber);
		FilePaths::Join(sPath, sDirectory, sName);
	}
	if(!this->InputName("New directory", "The name of the new directory:", sName, sizeof(sName)))
	{
		return;
	}
	FilePaths::Join(sPath, sDirectory, sName);
	if(!FileSystem::CreateDirectory(sPath))
	{
		this->Fail("Could not create", sPath);
		return;
	}
	this->pView->FilesChanged(sName);
}

void FileCommands::Rename(void)
{
	PathList Selected;
	this->pView->SelectedFiles(&Selected);
	if(Selected.Count() != 1)
	{
		return;
	}
	//An extension that is not displayed stays.
	const char *sOld = Selected.Get(0);
	const uint uHidden = (!ViewSettings::ShowExtensions() && !FilePaths::IsDirectory(sOld)) ? FilePaths::KnownExtension(FilePaths::NameOf(sOld)) : 0;
	char sName[FILE_MAX_NAME];
	strncpy(sName, FilePaths::NameOf(sOld), sizeof(sName) - 1);
	sName[sizeof(sName) - 1] = '\0';
	char sExtension[FILE_MAX_NAME];
	strcpy(sExtension, sName + strlen(sName) - uHidden);
	sName[strlen(sName) - uHidden] = '\0';
	if(!this->InputName("Rename", "The new name:", sName, sizeof(sName) - uHidden))
	{
		return;
	}
	char sLabel[FILE_MAX_NAME];
	strcpy(sLabel, sName);
	strcat(sName, sExtension);
	if(strcmp(sName, FilePaths::NameOf(sOld)) == 0)
	{
		return;
	}
	char sParent[APPLICATION_MAX_PATH];
	char sNew[APPLICATION_MAX_PATH];
	FilePaths::ParentOf(sOld, sParent);
	FilePaths::Join(sNew, sParent, sName);
	if(!FileSystem::Rename(sOld, sNew))
	{
		this->Fail("Could not rename", sOld);
		return;
	}
	if(uHidden && FilePaths::IsShortcut(sNew))
	{
		//The desktop displays the name that is in the shortcut, if it has one.
		Shortcut *pShortcut = new Shortcut();
		char sError[8];
		if(pShortcut->Load(sNew, sError, sizeof(sError)) && pShortcut->sName[0])
		{
			const SETTING Setting = { "name", sLabel };
			(void)SettingsFile::Write(sNew, &Setting, 1);
		}
		delete pShortcut;
	}
	this->pView->FileMoved(sOld, sNew);
	this->pView->FilesChanged(sName);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileCommands::ToClipboard(bool bCut)
{
	PathList Selected;
	this->pView->SelectedFiles(&Selected);
	if(!Selected.Count())
	{
		return;
	}
	if(!Clipboard::SetFiles(Selected.All(), Selected.Count(), bCut))
	{
		MessageBox::Show(this->pView->OwnerForm(), "These are too many for the clipboard.", bCut ? "Cut" : "Copy", MB_OK, ICON_ERROR);
		return;
	}
	char sWhat[FILE_MAX_NAME];
	char sText[FILE_MAX_NAME + 64];
	Selected.Describe(sWhat, sizeof(sWhat));
	snprintf(sText, sizeof(sText), "%s %s, Paste puts %s in a directory.", bCut ? "Cut" : "Copied", sWhat, (Selected.Count() == 1) ? "it" : "them");
	this->pView->ShowStatus(sText);
}

//The names or paths of what is selected as text, each on a line of its own. With nothing selected, of the directory.
void FileCommands::CopyText(bool bPath)
{
	PathList Selected;
	this->pView->SelectedFiles(&Selected);
	if(!Selected.Count())
	{
		char sDirectory[APPLICATION_MAX_PATH];
		this->pView->CurrentDirectory(sDirectory);
		(void)Selected.Add(sDirectory);
	}
	uint uSize = 1;
	for(uint uPath = 0; uPath < Selected.Count(); uPath++)
	{
		uSize += strlen(Selected.Get(uPath)) + 2;
	}
	char *sText = (char *)malloc(uSize);
	if(!sText)
	{
		return;
	}
	uint uAt = 0;
	for(uint uPath = 0; uPath < Selected.Count(); uPath++)
	{
		const char *sPath = Selected.Get(uPath);
		const char *sPart = (bPath || FilePaths::IsRoot(sPath)) ? sPath : FilePaths::NameOf(sPath);
		uAt += snprintf(sText + uAt, uSize - uAt, "%s%s", uPath ? "\r\n" : "", sPart);
	}
	if(Clipboard::SetText(sText, uAt))
	{
		char sStatus[APPLICATION_MAX_PATH + 32];
		if(Selected.Count() == 1)
		{
			snprintf(sStatus, sizeof(sStatus), "Copied the text %s", sText);
		}
		else{
			snprintf(sStatus, sizeof(sStatus), "Copied %u %s.", Selected.Count(), bPath ? "paths" : "names");
		}
		this->pView->ShowStatus(sStatus);
	}
	free(sText);
}

void FileCommands::Paste(void)
{
	uint uCount = 0;
	bool bMove = false;
	const uint uChange = Clipboard::Changes();
	char **sPaths = Clipboard::GetFiles(&uCount, &bMove);
	if(!sPaths)
	{
		return;
	}
	char sDirectory[APPLICATION_MAX_PATH];
	this->pView->CurrentDirectory(sDirectory);
	this->Transfer(sPaths, uCount, sDirectory, bMove);
	free(sPaths);

	//What was cut can only be pasted once, what was copied can be pasted again.
	if(bMove && Clipboard::Changes() == uChange)
	{
		Clipboard::Clear();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Drag and drop:

void FileCommands::Drag(Control *pSource)
{
	PathList Selected;
	this->pView->SelectedFiles(&Selected);
	if(Selected.Count())
	{
		pSource->FindForm()->DoDragFiles(pSource, Selected.All(), Selected.Count());
	}
}

//Without bMove, whether they can be copied.
bool FileCommands::CanDrop(const char *const *sPaths, uint uCount, const char *sDirectory, bool bMove)
{
	if(!uCount || FilePaths::IsReadOnly(sDirectory) || (bMove && FilePaths::IsReadOnly(sPaths[0])))
	{
		return false;
	}
	//Moving to the Trash Bin is deleting. Nothing else puts something in it.
	const bool bTrash = TrashBin::IsTrash(sDirectory);
	if((bTrash && !bMove) || TrashBin::IsInside(sDirectory))
	{
		return false;
	}
	char sParent[APPLICATION_MAX_PATH];
	uint uUsable = 0;
	for(uint uPath = 0; uPath < uCount; uPath++)
	{
		if(TrashBin::IsTrash(sPaths[uPath]))
		{
			continue; //It is dragged with others, on the desktop: it stays.
		}
		uUsable++;
		if(bTrash && !TrashBin::CanPut(sPaths[uPath]))
		{
			return false;
		}
		if(FilePaths::IsInside(sDirectory, sPaths[uPath]))
		{
			return false; //Into itself.
		}
		FilePaths::ParentOf(sPaths[uPath], sParent);
		if(bMove && strcmpi(sParent, sDirectory) == 0)
		{
			return false; //It is there already.
		}
	}
	return uUsable > 0;
}

//They are in this directory already, and the view gives them another place in it. The Trash Bin of the desktop is not in it, but it is displayed there.
bool FileCommands::IsArranging(const char *const *sPaths, uint uCount, const char *sDirectory)
{
	char sParent[APPLICATION_MAX_PATH];
	this->pView->CurrentDirectory(sParent);
	if(!this->pView->CanArrange() || strcmpi(sParent, sDirectory) != 0)
	{
		return false;
	}
	for(uint uPath = 0; uPath < uCount; uPath++)
	{
		FilePaths::ParentOf(sPaths[uPath], sParent);
		if(strcmpi(sParent, sDirectory) != 0 && !TrashBin::IsTrash(sPaths[uPath]))
		{
			return false;
		}
	}
	return uCount > 0;
}

uint FileCommands::DropEffect(Form *pForm, const char *sDirectory)
{
	const char *const *sPaths = pForm->DragFiles();
	const uint uCount = pForm->DragFileCount();
	if(!uCount || !sDirectory)
	{
		return DRAG_NONE;
	}
	const bool bArrange = this->IsArranging(sPaths, uCount, sDirectory);
	if(pForm->DragButton() == MOUSEBUTTON_RIGHT)
	{
		return (bArrange || this->CanDrop(sPaths, uCount, sDirectory, false) || this->CanDrop(sPaths, uCount, sDirectory, true)) ? DRAG_COPY
			: DRAG_NONE; //The menu asks.
	}
	//From a disk that can not be written, moving can only copy.
	if((pForm->DragModifiers() & KEYMOD_CTRL) || FilePaths::IsReadOnly(sPaths[0]))
	{
		return this->CanDrop(sPaths, uCount, sDirectory, false) ? DRAG_COPY : DRAG_NONE;
	}
	return (bArrange || this->CanDrop(sPaths, uCount, sDirectory, true)) ? DRAG_MOVE : DRAG_NONE;
}

void FileCommands::DragOver(Control *pTarget, const char *sDirectory, const char *sName)
{
	Form *pForm = pTarget->FindForm();
	const uint uEffect = this->DropEffect(pForm, sDirectory);
	pForm->SetDragEffect(uEffect);
	if(uEffect == DRAG_NONE || (uEffect == DRAG_MOVE && this->IsArranging(pForm->DragFiles(), pForm->DragFileCount(), sDirectory)))
	{
		return;
	}
	PathList Files;
	char sWhat[FILE_MAX_NAME];
	char sText[FILE_MAX_NAME + APPLICATION_MAX_PATH + 32];
	(void)Files.AddAll(pForm->DragFiles(), pForm->DragFileCount());
	Files.Describe(sWhat, sizeof(sWhat));
	const char *sVerb = (pForm->DragButton() == MOUSEBUTTON_RIGHT) ? "Move or copy" : (uEffect == DRAG_MOVE) ? "Move" : "Copy";
	snprintf(sText, sizeof(sText), "%s %s to %s", sVerb, sWhat, sName);
	pForm->SetDragText(sText);
}

void FileCommands::Drop(Control *pTarget, const char *sDirectory)
{
	Form *pForm = pTarget->FindForm();
	const uint uEffect = this->DropEffect(pForm, sDirectory);
	if(uEffect == DRAG_NONE)
	{
		return;
	}
	//The next drag replaces the paths of the form.
	this->Dropped.Clear();
	(void)this->Dropped.AddAll(pForm->DragFiles(), pForm->DragFileCount());
	strcpy(this->sDropDirectory, sDirectory);
	if(pForm->DragButton() == MOUSEBUTTON_RIGHT)
	{
		const bool bArrange = this->IsArranging(this->Dropped.All(), this->Dropped.Count(), sDirectory);
		this->pDropMove->SetEnabled(bArrange || this->CanDrop(this->Dropped.All(), this->Dropped.Count(), sDirectory, true));
		this->pDropCopy->SetEnabled(this->CanDrop(this->Dropped.All(), this->Dropped.Count(), sDirectory, false));
		this->pDropShortcut->SetEnabled(!TrashBin::IsTrash(sDirectory));
		//Those of applications, like "Extract here". Nothing is extracted into the Trash Bin.
		if(TrashBin::IsTrash(sDirectory) || FilePaths::IsReadOnly(sDirectory))
		{
			this->DropApplications.Empty();
		}
		else{
			this->DropApplications.Fill(&this->Dropped, sDirectory, true);
		}
		this->DropMenu.Show(pTarget, pForm->DragX(), pForm->DragY());
		return;
	}
	(uEffect == DRAG_MOVE) ? this->OnDropMove(this) : this->OnDropCopy(this);
}

void FileCommands::OnDropMove(Component *pSender)
{
	if(this->IsArranging(this->Dropped.All(), this->Dropped.Count(), this->sDropDirectory))
	{
		this->pView->Arrange(this->Dropped.All(), this->Dropped.Count());
		return;
	}
	if(TrashBin::IsTrash(this->sDropDirectory))
	{
		this->Discard(this->Dropped.All(), this->Dropped.Count(), false);
		return;
	}
	this->Transfer(this->Dropped.All(), this->Dropped.Count(), this->sDropDirectory, true);
}

void FileCommands::OnDropCopy(Component *pSender)
{
	this->Transfer(this->Dropped.All(), this->Dropped.Count(), this->sDropDirectory, false);
}

void FileCommands::OnDropApplication(Component *pSender)
{
	uint uId;
	if(this->DropApplications.Start(&this->Dropped, this->sDropDirectory, this->pView->OwnerForm(), &uId))
	{
		this->pView->ProcessStarted(uId);
	}
}

void FileCommands::OnDropShortcut(Component *pSender)
{
	char sName[FILE_MAX_NAME];
	uint uMade = 0;
	for(; uMade < this->Dropped.Count(); uMade++)
	{
		if(!Shortcut::Create(this->Dropped.Get(uMade), this->sDropDirectory, sName))
		{
			this->Fail("Could not make a shortcut to", this->Dropped.Get(uMade));
			break;
		}
	}
	if(uMade)
	{
		this->pView->FilesChanged(sName);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Spare virtual functions, so that applications that derive from these classes keep running when one is added.
void FileCommands::ReservedFileCommands1(void) {}
void FileCommands::ReservedFileCommands2(void) {}
void FileView::ReservedFileView1(void) {}
void FileView::ReservedFileView2(void) {}
void FileView::ReservedFileView3(void) {}
void FileView::ReservedFileView4(void) {}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
