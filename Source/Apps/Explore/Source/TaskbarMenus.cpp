////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DESKTOP_TASKBARMENUS_CPP_
#define _DESKTOP_TASKBARMENUS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The menus of the right button on the taskbar, see Desktop.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/sprintf.H"
#include "Desktop.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_LISTED_PROCESSES	256

void Taskbar::MakeMenus(void)
{
	this->uMenuForm = 0;
	this->sMenuShortcut[0] = '\0';

	this->BarMenu.Add("Pre&ferences...", this, &Taskbar::OnBarPreferences);
	this->BarMenu.Add("Task &Manager", this, &Taskbar::OnBarTaskManager);
	this->BarMenu.Add("Show &desktop", this, &Taskbar::OnBarShowDesktop);
	this->SetContextMenu(&this->BarMenu);

	this->TaskButtonMenu.Add("Pre&ferences...", this, &Taskbar::OnBarPreferences);
	this->TaskButtonMenu.Add("&Open the menu's directory", this, &Taskbar::OnBarOpenMenuDirectory);
	this->Task.SetContextMenu(&this->TaskButtonMenu);

	this->pRestoreItem = this->FormMenu.Add("&Restore", this, &Taskbar::OnFormRestore);
	this->pMinimizeItem = this->FormMenu.Add("Mi&nimize", this, &Taskbar::OnFormMinimize);
	this->pMaximizeItem = this->FormMenu.Add("Ma&ximize", this, &Taskbar::OnFormMaximize);
	this->FormMenu.Add("&Close", this, &Taskbar::OnFormClose);
	this->FormMenu.AddSeparator();
	this->FormMenu.Add("&Pin to taskbar", this, &Taskbar::OnFormToTaskbar);

	this->NetworkMenu.Add("P&roperties...", this, &Taskbar::OnNetworkProperties);
	this->pNetworkWireless = this->NetworkMenu.Add("&Wi-Fi...", this, &Taskbar::OnNetworkWireless);
	this->pNetworkCopy = this->NetworkMenu.Add("&Copy IP address", this, &Taskbar::OnNetworkCopy);
	this->pNetworkRenew = this->NetworkMenu.Add("Re&new address", this, &Taskbar::OnNetworkRenew);
	this->NetworkMenu.Add("Network &status...", this, &Taskbar::OnStatusDetails);
	this->NetworkMenu.AddSeparator();
	this->NetworkMenu.Add("&Mute or unmute", this, &Taskbar::OnStatusMute);

	this->ShortcutMenu.Add("&Open", this, &Taskbar::OnShortcutOpen);
	this->ShortcutMenu.Add("&Unpin from taskbar", this, &Taskbar::OnShortcutUnpin);
}

void Taskbar::OnBarPreferences(Component *pSender)
{
	this->OpenPreferences(PREFERENCES_PAGE_TASKMENU);
}

void Taskbar::OnBarTaskManager(Component *pSender)
{
	this->OpenTaskManager();
}

void Taskbar::OnBarShowDesktop(Component *pSender)
{
	this->ShowDesktop();
}

void Taskbar::OnBarOpenMenuDirectory(Component *pSender)
{
	char sDirectory[APPLICATION_MAX_PATH];
	DesktopFiles::Directory(DESKTOP_TASKMENU, sDirectory);
	this->OpenPath(sDirectory);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The button of a form:

//By its number: the button can be for another form, or be gone, when an item is chosen.
bool Taskbar::FindForm(SYSFORMINFO *pOut)
{
	SYSFORMINFO Forms[MAX_FORMS];
	uint uCount = Desktop::List(Forms, MAX_FORMS);
	uCount = (uCount > MAX_FORMS) ? MAX_FORMS : uCount;
	for(uint uIndex = 0; uIndex < uCount; uIndex++)
	{
		if(Forms[uIndex].uForm == this->uMenuForm)
		{
			*pOut = Forms[uIndex];
			return true;
		}
	}
	return false;
}

void Taskbar::OnFormMenu(Component *pSender)
{
	this->uMenuForm = static_cast<TaskButton *>(pSender)->uForm;
	SYSFORMINFO Info;
	const bool bThere = this->FindForm(&Info);
	const bool bFixed = !bThere || (Info.uFlags & FORM_NOMAXIMIZE) != 0;
	this->pRestoreItem->SetEnabled(bThere && Info.uState != FORMSTATE_NORMAL);
	this->pMinimizeItem->SetEnabled(bThere && Info.uState != FORMSTATE_MINIMIZED);
	this->pMaximizeItem->SetEnabled(!bFixed && Info.uState != FORMSTATE_MAXIMIZED);
}

void Taskbar::OnFormRestore(Component *pSender)
{
	Desktop::SetState(this->uMenuForm, FORMSTATE_NORMAL);
}

void Taskbar::OnFormMinimize(Component *pSender)
{
	Desktop::SetState(this->uMenuForm, FORMSTATE_MINIMIZED);
}

void Taskbar::OnFormMaximize(Component *pSender)
{
	Desktop::SetState(this->uMenuForm, FORMSTATE_MAXIMIZED);
	Desktop::Activate(this->uMenuForm);
}

void Taskbar::OnFormClose(Component *pSender)
{
	Desktop::Activate(this->uMenuForm); //It may ask a question.
	Desktop::RequestClose(this->uMenuForm);
}

void Taskbar::OnFormToTaskbar(Component *pSender)
{
	SYSFORMINFO Info;
	PROCESSINFO *pProcesses = (PROCESSINFO *)malloc(MAX_LISTED_PROCESSES * sizeof(PROCESSINFO));
	if(pProcesses && this->FindForm(&Info))
	{
		uint uCount = ListProcesses(pProcesses, MAX_LISTED_PROCESSES);
		uCount = (uCount > MAX_LISTED_PROCESSES) ? MAX_LISTED_PROCESSES : uCount;
		for(uint uProcess = 0; uProcess < uCount; uProcess++)
		{
			if(pProcesses[uProcess].uId == Info.uProcessId)
			{
				this->PinToTaskbar(pProcesses[uProcess].sPath);
				break;
			}
		}
	}
	free(pProcesses);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Shortcuts:

//Nothing happens when one of them is for it already.
void Taskbar::PinToTaskbar(const char *sPath)
{
	Shortcut *pShortcut = new Shortcut;
	char sError[8];
	bool bThere = false;
	for(uint uEntry = 0; uEntry < this->uShortcutEntries && !bThere; uEntry++)
	{
		const char *sThere = this->pShortcutEntries[uEntry].sPath;
		bThere = strcmpi(sThere, sPath) == 0 || (pShortcut->Load(sThere, sError, sizeof(sError))
			&& (strcmpi(pShortcut->sApplication, sPath) == 0 || strcmpi(pShortcut->sFile, sPath) == 0));
	}
	delete pShortcut;
	if(bThere)
	{
		return;
	}
	char sDirectory[APPLICATION_MAX_PATH];
	char sName[FILE_MAX_NAME];
	DesktopFiles::Directory(DESKTOP_TASKBAR, sDirectory);
	if(!Shortcut::Create(sPath, sDirectory, sName))
	{
		MessageBox::Show(NULL, FileSystem::LastErrorText(), "Pin to taskbar", MB_OK, ICON_ERROR);
		return;
	}
	this->CheckShortcuts();
}

void Taskbar::OnShortcutMenu(Component *pSender)
{
	const DesktopEntry *pEntry = (const DesktopEntry *)static_cast<IconButton *>(pSender)->Tag();
	snprintf(this->sMenuShortcut, sizeof(this->sMenuShortcut), "%s", pEntry->sPath);
}

void Taskbar::OnShortcutOpen(Component *pSender)
{
	this->OpenPath(this->sMenuShortcut);
}

//The file in Taskbar is only the shortcut: it is deleted, not moved to the Trash Bin.
void Taskbar::OnShortcutUnpin(Component *pSender)
{
	if(!FileSystem::DeleteFile(this->sMenuShortcut))
	{
		MessageBox::Show(NULL, FileSystem::LastErrorText(), "Unpin from taskbar", MB_OK, ICON_ERROR);
	}
	this->CheckShortcuts();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
