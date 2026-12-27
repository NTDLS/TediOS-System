////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DESKTOP_HOTKEYS_CPP_
#define _DESKTOP_HOTKEYS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The keys of the desktop, which do the same in every form: the kernel gives them to Desktop and not to the active form, see FORMEVENT_SYSTEMKEY.
        Alt+Tab is in SwitcherForm.cpp, and Alt+F4 is a key of the form itself.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/sprintf.H"
#include "Desktop.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define EXPLORE			"Explore"
#define TASK_MANAGER	"TaskMan"
#define TASK_TITLE		"Task Manager"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Taskbar::OnSystemKey(const KEYPRESS *pKey)
{
	if(this->Switcher.HandleKey(pKey))
	{
		return;
	}
	if(pKey->uKey == KEY_LWIN)
	{
		this->ToggleMenu();
		return;
	}
	if(pKey->uKey == KEY_PRINTSCREEN)
	{
		this->Screenshot((pKey->uModifiers & KEYMOD_WIN) != 0); //Before the menu closes, it can be in the picture.
		return;
	}
	const bool bWindows = (pKey->uModifiers & KEYMOD_WIN) != 0;
	if(!bWindows && pKey->uKey != KEY_ESCAPE)
	{
		return;
	}
	if(this->Menu.IsOpen())
	{
		this->Menu.Close();
	}
	if(!bWindows)
	{
		this->OpenTaskManager(); //Ctrl+Shift+Esc.
		return;
	}
	uint uForms[MAX_FORMS];
	switch(pKey->uKey)
	{
		case KEY_R: this->Run.Open(); break;
		case KEY_D: this->ShowDesktop(); break;
		case KEY_M: (void)this->MinimizeAll(uForms); break;
		case KEY_E: this->StartNamed(EXPLORE); break;
		case KEY_I: this->OpenPreferences(); break;
		case KEY_ARROWLEFT: this->PlaceActive(FORMSTATE_LEFT); break;
		case KEY_ARROWRIGHT: this->PlaceActive(FORMSTATE_RIGHT); break;
		case KEY_ARROWUP: this->PlaceActive(FORMSTATE_MAXIMIZED); break;
		case KEY_ARROWDOWN: this->LowerActive(); break;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Taskbar::StartNamed(const char *sName)
{
	char sPath[APPLICATION_MAX_PATH];
	char sError[APPLICATION_MAX_PATH + 64];
	uint uId = 0;
	if(!FindInstalledApplication(sName, sPath))
	{
		snprintf(sError, sizeof(sError), "There is no application \"%s\".", sName);
		MessageBox::Show(this, sError, "Desktop", MB_OK, ICON_ERROR);
		return;
	}
	const uint uResult = FileOpener::StartOnDesktop(sPath, "", &uId);
	if(uResult != PROCESS_EXITED)
	{
		snprintf(sError, sizeof(sError), "%s could not be started: it %s.", sPath, StartErrorText(uResult));
		MessageBox::Show(this, sError, "Desktop", MB_OK, ICON_ERROR);
		return;
	}
	this->Started(uId);
}

//One is enough: when it runs already it comes to the front.
void Taskbar::OpenTaskManager(void)
{
	SYSFORMINFO Forms[MAX_FORMS];
	uint uCount = Desktop::List(Forms, MAX_FORMS);
	uCount = (uCount > MAX_FORMS) ? MAX_FORMS : uCount;
	for(uint uIndex = 0; uIndex < uCount; uIndex++)
	{
		if(strcmp(Forms[uIndex].sTitle, TASK_TITLE) == 0 && Desktop::Activate(Forms[uIndex].uForm))
		{
			return;
		}
	}
	this->StartNamed(TASK_MANAGER);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The form that has the keys. False if none has, or the desktop itself.
static bool FindActive(SYSFORMINFO *pOut)
{
	SYSFORMINFO Forms[MAX_FORMS];
	uint uCount = Desktop::List(Forms, MAX_FORMS);
	uCount = (uCount > MAX_FORMS) ? MAX_FORMS : uCount;
	for(uint uIndex = 0; uIndex < uCount; uIndex++)
	{
		if(Forms[uIndex].bActive && !(Forms[uIndex].uFlags & FORM_BOTTOM))
		{
			*pOut = Forms[uIndex];
			return true;
		}
	}
	return false;
}

//Without an active form it is the whole screen too.
void Taskbar::Screenshot(bool bActiveForm)
{
	SYSFORMINFO Form;
	const bool bForm = bActiveForm && FindActive(&Form);
	const uint uWidth = bForm ? Form.uWidth : (uint)Application::DesktopWidth();
	const uint uHeight = bForm ? Form.uHeight : (uint)Application::DesktopHeight();
	uint *pPixels = (uint *)malloc(uWidth * uHeight * sizeof(uint));
	if(pPixels && !Desktop::Capture(bForm ? Form.uForm : 0, pPixels, uWidth, uHeight))
	{
		free(pPixels);	//It has just got another size, or was closed.
		return;
	}
	for(uint uPixel = 0; pPixels && uPixel < uWidth * uHeight; uPixel++)
	{
		pPixels[uPixel] = ARGB_OPAQUE(pPixels[uPixel]);
	}
	if(!pPixels || !Clipboard::SetPicture(pPixels, uWidth, uHeight))
	{
		MessageBox::Show(this, "There is not enough memory for a picture of the screen.", "Desktop", MB_OK, ICON_ERROR);
	}
	free(pPixels);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Taskbar::PlaceActive(uint uState)
{
	SYSFORMINFO Form;
	if(FindActive(&Form) && !(Form.uFlags & (FORM_NOMAXIMIZE | FORM_TOPMOST)))
	{
		Desktop::SetState(Form.uForm, uState);
	}
}

void Taskbar::LowerActive(void)
{
	SYSFORMINFO Form;
	if(!FindActive(&Form) || (Form.uFlags & FORM_TOPMOST))
	{
		return;
	}
	if(Form.uState >= FORMSTATE_MAXIMIZED)
	{
		Desktop::SetState(Form.uForm, FORMSTATE_NORMAL);
	}
	else if(!(Form.uFlags & FORM_NOTASKBAR)) //Nothing would display that one again.
	{
		Desktop::SetState(Form.uForm, FORMSTATE_MINIMIZED);
	}
}

//The dialogs of other applications are not in it: they go with their form.
uint Taskbar::MinimizeAll(uint *pForms)
{
	SYSFORMINFO Forms[MAX_FORMS];
	uint uCount = Desktop::List(Forms, MAX_FORMS);
	uCount = (uCount > MAX_FORMS) ? MAX_FORMS : uCount;
	uint uFound = 0;
	for(uint uIndex = 0; uIndex < uCount; uIndex++)
	{
		const SYSFORMINFO *pInfo = &Forms[uIndex];
		const bool bDialog = (pInfo->uFlags & FORM_NOTASKBAR) && pInfo->uProcessId != GetProcessId();
		if(!bDialog && !(pInfo->uFlags & (FORM_BOTTOM | FORM_TOPMOST)) && pInfo->uState != FORMSTATE_HIDDEN && pInfo->uState != FORMSTATE_MINIMIZED)
		{
			pForms[uFound++] = pInfo->uForm;
		}
	}
	//From the lowest up, so that no other one becomes the active one in between.
	for(uint uIndex = uFound; uIndex > 0; uIndex--)
	{
		Desktop::SetState(pForms[uIndex - 1], FORMSTATE_MINIMIZED);
	}
	return uFound;
}

void Taskbar::ShowDesktop(void)
{
	uint uForms[MAX_FORMS];
	const uint uFound = this->MinimizeAll(uForms);
	if(uFound)
	{
		memcpy(this->uHidden, uForms, uFound * sizeof(uint));
		this->uHiddenCount = uFound;
		return;
	}
	//Nothing was displayed: what the last time has minimized comes back, the highest one last.
	while(this->uHiddenCount > 0)
	{
		Desktop::SetState(this->uHidden[--this->uHiddenCount], FORMSTATE_NORMAL);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
