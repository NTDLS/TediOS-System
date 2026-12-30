////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PREFERENCES_TASKMENUPAGE_CPP_
#define _PREFERENCES_TASKMENUPAGE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The tab "Task menu" of the preferences, see PreferencesPages.h. It has three parts: the pinned items, the options, and what the search looks in.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/sprintf.H"
#include "Common/Forms/RecentItems.h"
#include "Common/Forms/FileDialog.h"
#include "Common/Forms/FileIcons.h"
#include "Common/Imaging/ApplicationIcon.h"
#include "Common/FileTools/Shortcut.h"
#include "PreferencesForm.h"
#include "Resources.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define LIST_WIDTH		300
#define LIST_HEIGHT		220
#define BUTTON_LEFT		(LIST_WIDTH + 12)
#define BUTTON_SPACE	32
#define PART_TOP		32		//Below the choice of the part.
#define OPTION_X		150

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

TaskMenuPage::TaskMenuPage(void)
{
	this->pPins = new TaskPins;
	this->bChanged = false;

	this->Parts.SetBounds(0, 0, 416, 24);
	this->Parts.Add("Pinned items");
	this->Parts.Add("Options");
	this->Parts.Add("Search");
	this->Parts.SelectedIndexChanged.Add(this, &TaskMenuPage::OnPart);
	this->Add(&this->Parts);

	this->AddLabel(&this->Title, "Pinned to the Task menu:", 0, PART_TOP);
	this->List.SetBounds(0, PART_TOP + 22, LIST_WIDTH, LIST_HEIGHT);
	this->List.SelectedIndexChanged.Add(this, &TaskMenuPage::OnSelected);
	this->Add(&this->List);

	Button *pButtons[] = { &this->AddButton, &this->RemoveButton, &this->RenameButton, &this->UpButton, &this->DownButton };
	static const char * const sTexts[] = { "Add...", "Remove", "Rename...", "Move up", "Move down" };
	for(int iButton = 0; iButton < 5; iButton++)
	{
		pButtons[iButton]->SetText(sTexts[iButton]);
		pButtons[iButton]->SetBounds(BUTTON_LEFT, PART_TOP + 22 + iButton * BUTTON_SPACE, 100, 26);
		this->Add(pButtons[iButton]);
	}
	this->AddButton.Click.Add(this, &TaskMenuPage::OnAdd);
	this->RemoveButton.Click.Add(this, &TaskMenuPage::OnRemove);
	this->RenameButton.Click.Add(this, &TaskMenuPage::OnRename);
	this->UpButton.Click.Add(this, &TaskMenuPage::OnUp);
	this->DownButton.Click.Add(this, &TaskMenuPage::OnDown);
	this->AddLabel(&this->Hint, "Files and directories can also be dragged onto Task.", 0, PART_TOP + 22 + LIST_HEIGHT + 10);

	static const char * const sRecent[][2] = { { "None, and record nothing", "0" }, { "3", "3" }, { "5", "5" }, { "8", "8" }, { "10", "10" },
		{ "15", "15" } };
	for(int iChoice = 0; iChoice < 6; iChoice++)
	{
		this->RecentBox.AddChoice(sRecent[iChoice][0], sRecent[iChoice][1]);
	}
	this->IconsBox.AddChoice("Large", "large");
	this->IconsBox.AddChoice("Small", "small");
	for(uint uCommand = TASKMENU_SHUTDOWN; uCommand <= TASKMENU_EXIT; uCommand++)
	{
		this->ShutdownBox.AddChoice(TaskMenuSettings::Text(uCommand), TaskMenuSettings::Text(uCommand));
	}

	this->AddLabel(&this->RecentLabel, "Recent applications:", 0, PART_TOP + 5);
	this->RecentBox.SetBounds(OPTION_X, PART_TOP, 180, 24);
	this->Add(&this->RecentBox);
	this->ClearButton.SetText("Clear list");
	this->ClearButton.SetBounds(OPTION_X + 188, PART_TOP - 1, 76, 26);
	this->ClearButton.Click.Add(this, &TaskMenuPage::OnClear);
	this->Add(&this->ClearButton);
	this->AddLabel(&this->IconsLabel, "Icons:", 0, PART_TOP + 35);
	this->IconsBox.SetBounds(OPTION_X, PART_TOP + 30, 180, 24);
	this->Add(&this->IconsBox);
	this->AddLabel(&this->ShutdownLabel, "The large button:", 0, PART_TOP + 65);
	this->ShutdownBox.SetBounds(OPTION_X, PART_TOP + 60, 180, 24);
	this->Add(&this->ShutdownBox);
	this->MarkNew.SetText("Mark new applications until they are opened");
	this->MarkNew.SetLocation(0, PART_TOP + 94);
	this->Add(&this->MarkNew);
	this->AddLabel(&this->PlacesLabel, "At the right:", 0, PART_TOP + 122);
	for(int iPlace = 0; iPlace < TASKMENU_PLACES; iPlace++)
	{
		this->Places[iPlace].SetText(TaskMenuSettings::Text(TASKMENU_COMPUTER + iPlace));
		this->Places[iPlace].SetLocation(20 + (iPlace / 4) * 180, PART_TOP + 142 + (iPlace % 4) * 22);
		this->Add(&this->Places[iPlace]);
	}
	this->AddLabel(&this->SearchLabel, "Search looks in what is pinned, and in:", 0, PART_TOP);
	this->SearchAll.SetText("All applications");
	this->SearchRecent.SetText("Recent");
	this->SearchPlaces.SetText("Places and commands");
	this->SearchAll.SetLocation(20, PART_TOP + 22);
	this->SearchRecent.SetLocation(160, PART_TOP + 22);
	this->SearchPlaces.SetLocation(250, PART_TOP + 22);
	this->Add(&this->SearchAll);
	this->Add(&this->SearchRecent);
	this->Add(&this->SearchPlaces);
	this->SearchMore.SetText("Also all installed applications, preferences and files");
	this->SearchMore.SetLocation(0, PART_TOP + 52);
	this->Add(&this->SearchMore);
	this->AddLabel(&this->FoldersLabel, "Files are searched in these directories:", 0, PART_TOP + 84);
	this->Folders.SetBounds(0, PART_TOP + 106, LIST_WIDTH, 130);
	this->Add(&this->Folders);
	this->AddFolderButton.SetText("Add...");
	this->AddFolderButton.SetBounds(BUTTON_LEFT, PART_TOP + 106, 100, 26);
	this->AddFolderButton.Click.Add(this, &TaskMenuPage::OnAddFolder);
	this->Add(&this->AddFolderButton);
	this->RemoveFolderButton.SetText("Remove");
	this->RemoveFolderButton.SetBounds(BUTTON_LEFT, PART_TOP + 106 + BUTTON_SPACE, 100, 26);
	this->RemoveFolderButton.Click.Add(this, &TaskMenuPage::OnRemoveFolder);
	this->Add(&this->RemoveFolderButton);
	this->OnPart(NULL);
}

void TaskMenuPage::OnPart(Component *pSender)
{
	const int iPart = this->Parts.SelectedIndex();
	const bool bPinned = iPart <= 0;
	Control *pPinned[] = { &this->Title, &this->List, &this->AddButton, &this->RemoveButton, &this->RenameButton, &this->UpButton,
		&this->DownButton, &this->Hint };
	Control *pOptions[] = { &this->RecentLabel, &this->RecentBox, &this->ClearButton, &this->IconsLabel, &this->IconsBox, &this->ShutdownLabel,
		&this->ShutdownBox, &this->MarkNew, &this->PlacesLabel };
	Control *pSearch[] = { &this->SearchLabel, &this->SearchAll, &this->SearchRecent, &this->SearchPlaces, &this->SearchMore,
		&this->FoldersLabel, &this->Folders, &this->AddFolderButton, &this->RemoveFolderButton };
	for(uint uControl = 0; uControl < sizeof(pPinned) / sizeof(pPinned[0]); uControl++)
	{
		pPinned[uControl]->SetVisible(bPinned);
	}
	for(uint uControl = 0; uControl < sizeof(pOptions) / sizeof(pOptions[0]); uControl++)
	{
		pOptions[uControl]->SetVisible(iPart == 1);
	}
	for(uint uControl = 0; uControl < sizeof(pSearch) / sizeof(pSearch[0]); uControl++)
	{
		pSearch[uControl]->SetVisible(iPart == 2);
	}
	for(int iPlace = 0; iPlace < TASKMENU_PLACES; iPlace++)
	{
		this->Places[iPlace].SetVisible(iPart == 1);
	}
}

void TaskMenuPage::LoadOptions(void)
{
	this->Loaded.Load();
	char sRecent[12];
	snprintf(sRecent, sizeof(sRecent), "%u", this->Loaded.uRecent);
	this->RecentBox.Choose(sRecent);
	this->IconsBox.Choose(this->Loaded.bSmallIcons ? "small" : "large");
	this->ShutdownBox.Choose(TaskMenuSettings::Text(this->Loaded.uShutdown));
	this->MarkNew.SetChecked(this->Loaded.bMarkNew);
	for(int iPlace = 0; iPlace < TASKMENU_PLACES; iPlace++)
	{
		this->Places[iPlace].SetChecked(this->Loaded.bShow[iPlace]);
	}
	this->SearchAll.SetChecked(this->Loaded.bSearchAll);
	this->SearchRecent.SetChecked(this->Loaded.bSearchRecent);
	this->SearchPlaces.SetChecked(this->Loaded.bSearchPlaces);
	this->SearchMore.SetChecked(this->Loaded.bSearchMore);
	this->FillFolders(this->Loaded.sFolders);
}

void TaskMenuPage::FillFolders(const char *sFolders)
{
	this->Folders.Clear();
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
			this->Folders.Add(sFolder, NULL, ICON_DIRECTORY);
		}
	}
}

void TaskMenuPage::ReadFolderList(char *sOut, uint uSize)
{
	uint uAt = 0;
	sOut[0] = '\0';
	for(int iFolder = 0; iFolder < this->Folders.Count(); iFolder++)
	{
		const char *sFolder = this->Folders.ItemText(iFolder);
		if(uAt + strlen(sFolder) + 2 < uSize)
		{
			uAt += snprintf(sOut + uAt, uSize - uAt, uAt ? ";%s" : "%s", sFolder);
		}
	}
}

void TaskMenuPage::OnAddFolder(Component *pSender)
{
	DirectoryDialog Dialog;
	if(Dialog.ShowDialog(this->FindForm()) != DIALOG_OK)
	{
		return;
	}
	char sList[TASK_FOLDERS_SIZE];
	this->ReadFolderList(sList, sizeof(sList));
	if(strlen(sList) + strlen(Dialog.FileName()) + 2 >= sizeof(sList))
	{
		MessageBox::Show(this->FindForm(), "There is no room for more directories.", "Task menu", MB_OK, ICON_WARNING);
		return;
	}
	this->Folders.SetSelectedIndex(this->Folders.Add(Dialog.FileName(), NULL, ICON_DIRECTORY));
}

void TaskMenuPage::OnRemoveFolder(Component *pSender)
{
	const int iFolder = this->Folders.SelectedIndex();
	if(iFolder >= 0)
	{
		this->Folders.Remove(iFolder);
	}
}

void TaskMenuPage::ReadOptions(TaskMenuSettings *pOut)
{
	pOut->uRecent = (uint)atoi(this->RecentBox.Value());
	pOut->bSmallIcons = strcmp(this->IconsBox.Value(), "small") == 0;
	for(uint uCommand = TASKMENU_SHUTDOWN; uCommand <= TASKMENU_EXIT; uCommand++)
	{
		if(strcmp(this->ShutdownBox.Value(), TaskMenuSettings::Text(uCommand)) == 0)
		{
			pOut->uShutdown = uCommand;
		}
	}
	pOut->bMarkNew = this->MarkNew.Checked();
	for(int iPlace = 0; iPlace < TASKMENU_PLACES; iPlace++)
	{
		pOut->bShow[iPlace] = this->Places[iPlace].Checked();
	}
	pOut->bSearchAll = this->SearchAll.Checked();
	pOut->bSearchRecent = this->SearchRecent.Checked();
	pOut->bSearchPlaces = this->SearchPlaces.Checked();
	pOut->bSearchMore = this->SearchMore.Checked();
	this->ReadFolderList(pOut->sFolders, sizeof(pOut->sFolders));
}

//At once, not with OK.
void TaskMenuPage::OnClear(Component *pSender)
{
	if(MessageBox::Show(this->FindForm(), "Forget the recent applications and files, and what is chosen most?", "Clear list", MB_YESNO, ICON_QUESTION) == DIALOG_YES)
	{
		RecentItems::Clear();
		TaskHabits::Clear();
	}
}

TaskMenuPage::~TaskMenuPage(void)
{
	delete this->pPins;
}

//What the menu calls a pinned one that has no name of its own: that of the shortcut, or of the file without a known extension.
static void LabelOf(const char *sPath, char *sOut)
{
	if(FilePaths::IsShortcut(sPath))
	{
		Shortcut *pShortcut = new Shortcut();
		char sError[8];
		const bool bNamed = pShortcut->Load(sPath, sError, sizeof(sError)) && pShortcut->sName[0];
		if(bNamed)
		{
			snprintf(sOut, FILE_MAX_NAME, "%s", pShortcut->sName);
		}
		delete pShortcut;
		if(bNamed)
		{
			return;
		}
	}
	FilePaths::DisplayName(FilePaths::NameOf(sPath), sOut);
}

//The name that the menu displays, or the path of one that is not there.
void TaskMenuPage::Fill(int iSelect)
{
	this->List.Clear();
	for(uint uPin = 0; uPin < this->pPins->Count(); uPin++)
	{
		const TaskPin *pPin = this->pPins->Get(uPin);
		SYSFILEINFO Info;
		if(!FileSystem::GetFileInfo(pPin->sPath, &Info))
		{
			this->List.Add(pPin->sPath);
			continue;
		}
		char sLabel[FILE_MAX_NAME];
		LabelOf(pPin->sPath, sLabel);
		const int iRow = this->List.Add(pPin->sName[0] ? pPin->sName : sLabel);
		const Image *pIcon = FileIcons::Get(pPin->sPath, ICONS_SMALL);
		if(!pIcon)
		{
			pIcon = ((Info.uAttributes & FILEATTRIB_DIRECTORY) ? Resources::Folder16
				: (FilePaths::IsApplication(pPin->sPath) || FilePaths::IsShortcut(pPin->sPath)) ? Resources::Application16 : Resources::Document16).GetImage();
		}
		if(pIcon)
		{
			this->List.SetItemImage(iRow, pIcon);
		}
	}
	this->List.SetSelectedIndex((iSelect < this->List.Count()) ? iSelect : this->List.Count() - 1);
	this->Enable();
}

void TaskMenuPage::Enable(void)
{
	const int iSelected = this->List.SelectedIndex();
	this->RemoveButton.SetEnabled(iSelected >= 0);
	this->RenameButton.SetEnabled(iSelected >= 0);
	this->UpButton.SetEnabled(iSelected > 0);
	this->DownButton.SetEnabled(iSelected >= 0 && iSelected + 1 < this->List.Count());
}

void TaskMenuPage::Load(Preferences *pPrefs)
{
	this->pPins->Load();
	this->bChanged = false;
	this->Fill(0);
	this->LoadOptions();
}

bool TaskMenuPage::StoreDesktop(void)
{
	if(this->bChanged && !this->pPins->Save())
	{
		return false;
	}
	this->bChanged = false;

	//Only when it differs, so that a change in the file itself stays.
	TaskMenuSettings Now = this->Loaded;
	this->ReadOptions(&Now);
	bool bSame = Now.uRecent == this->Loaded.uRecent && Now.bSmallIcons == this->Loaded.bSmallIcons && Now.bMarkNew == this->Loaded.bMarkNew
		&& Now.uShutdown == this->Loaded.uShutdown && Now.bSearchAll == this->Loaded.bSearchAll
		&& Now.bSearchRecent == this->Loaded.bSearchRecent && Now.bSearchPlaces == this->Loaded.bSearchPlaces
		&& Now.bSearchMore == this->Loaded.bSearchMore && strcmp(Now.sFolders, this->Loaded.sFolders) == 0;
	for(int iPlace = 0; iPlace < TASKMENU_PLACES; iPlace++)
	{
		bSame = bSame && Now.bShow[iPlace] == this->Loaded.bShow[iPlace];
	}
	if(!bSame && !Now.Save())
	{
		return false;
	}
	this->Loaded = Now;
	return true;
}

void TaskMenuPage::OnSelected(Component *pSender)
{
	this->Enable();
}

void TaskMenuPage::OnAdd(Component *pSender)
{
	OpenFileDialog Dialog;
	if(Dialog.ShowDialog(this->FindForm()) != DIALOG_OK)
	{
		return;
	}
	if(!this->pPins->Add(Dialog.FileName()))
	{
		MessageBox::Show(this->FindForm(), "The Task menu is full.", "Pin to Task menu", MB_OK, ICON_INFORMATION);
		return;
	}
	this->bChanged = true;
	this->Fill(this->pPins->Find(Dialog.FileName()));
}

void TaskMenuPage::OnRemove(Component *pSender)
{
	const int iSelected = this->List.SelectedIndex();
	if(iSelected >= 0)
	{
		this->pPins->Remove((uint)iSelected);
		this->bChanged = true;
		this->Fill(iSelected);
	}
}

void TaskMenuPage::OnRename(Component *pSender)
{
	const int iSelected = this->List.SelectedIndex();
	if(iSelected < 0)
	{
		return;
	}
	char sName[FILE_MAX_NAME];
	snprintf(sName, sizeof(sName), "%s", this->List.ItemText(iSelected));
	if(InputBox::Show(this->FindForm(), "Rename", "The name in the Task menu:", sName, sizeof(sName)))
	{
		this->pPins->Rename((uint)iSelected, sName);
		this->bChanged = true;
		this->Fill(iSelected);
	}
}

void TaskMenuPage::OnUp(Component *pSender)
{
	const int iSelected = this->List.SelectedIndex();
	if(iSelected > 0)
	{
		this->pPins->Move((uint)iSelected, (uint)(iSelected - 1));
		this->bChanged = true;
		this->Fill(iSelected - 1);
	}
}

void TaskMenuPage::OnDown(Component *pSender)
{
	const int iSelected = this->List.SelectedIndex();
	if(iSelected >= 0 && iSelected + 1 < this->List.Count())
	{
		this->pPins->Move((uint)iSelected, (uint)(iSelected + 1));
		this->bChanged = true;
		this->Fill(iSelected + 1);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
