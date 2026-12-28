////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DESKTOP_TASKMENUPAGE_CPP_
#define _DESKTOP_TASKMENUPAGE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The tab "Task menu" of the preferences, see PreferencesPages.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/sprintf.H"
#include "Desktop.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define LIST_WIDTH		300
#define LIST_HEIGHT		220
#define BUTTON_LEFT		(LIST_WIDTH + 12)
#define BUTTON_SPACE	32

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

TaskMenuPage::TaskMenuPage(void)
{
	this->pPins = new TaskPins;
	this->bChanged = false;

	this->AddLabel(&this->Title, "Pinned to the Task menu:", 0, 0);
	this->List.SetBounds(0, 22, LIST_WIDTH, LIST_HEIGHT);
	this->List.SelectedIndexChanged.Add(this, &TaskMenuPage::OnSelected);
	this->Add(&this->List);

	Button *pButtons[] = { &this->AddButton, &this->RemoveButton, &this->RenameButton, &this->UpButton, &this->DownButton };
	static const char * const sTexts[] = { "Add...", "Remove", "Rename...", "Move up", "Move down" };
	for(int iButton = 0; iButton < 5; iButton++)
	{
		pButtons[iButton]->SetText(sTexts[iButton]);
		pButtons[iButton]->SetBounds(BUTTON_LEFT, 22 + iButton * BUTTON_SPACE, 100, 26);
		this->Add(pButtons[iButton]);
	}
	this->AddButton.Click.Add(this, &TaskMenuPage::OnAdd);
	this->RemoveButton.Click.Add(this, &TaskMenuPage::OnRemove);
	this->RenameButton.Click.Add(this, &TaskMenuPage::OnRename);
	this->UpButton.Click.Add(this, &TaskMenuPage::OnUp);
	this->DownButton.Click.Add(this, &TaskMenuPage::OnDown);
	this->AddLabel(&this->Hint, "Files and directories can also be dragged onto Task.", 0, 22 + LIST_HEIGHT + 10);
}

TaskMenuPage::~TaskMenuPage(void)
{
	delete this->pPins;
}

//The name that the menu displays, or the path of one that is not there.
void TaskMenuPage::Fill(int iSelect)
{
	this->List.Clear();
	DesktopEntry *pEntry = new DesktopEntry;
	for(uint uPin = 0; uPin < this->pPins->Count(); uPin++)
	{
		const TaskPin *pPin = this->pPins->Get(uPin);
		if(!DesktopFiles::ReadEntry(pPin->sPath, ICONS_SMALL, pEntry))
		{
			this->List.Add(pPin->sPath);
			continue;
		}
		const int iRow = this->List.Add(pPin->sName[0] ? pPin->sName : pEntry->sLabel);
		if(pEntry->pIcon)
		{
			this->List.SetItemImage(iRow, pEntry->pIcon);
		}
	}
	delete pEntry;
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
}

bool TaskMenuPage::StoreDesktop(void)
{
	if(this->bChanged && !this->pPins->Save())
	{
		return false;
	}
	this->bChanged = false;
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
