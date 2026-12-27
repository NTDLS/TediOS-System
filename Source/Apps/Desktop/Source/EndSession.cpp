////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DESKTOP_ENDSESSION_CPP_
#define _DESKTOP_ENDSESSION_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The form of "End Session" in the menu of Task, see Desktop.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Desktop.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MARGIN				16
#define BUTTON_GAP			10
#define BUTTON_HEIGHT		44
#define BUTTON_SPACE		20		//At the left and the right of the icon and the text.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

EndSessionForm::EndSessionForm(void)
{
	this->PlaceButtons();
}

//Beside each other, all as wide as the widest one needs, and the form around them.
void EndSessionForm::PlaceButtons(void)
{
	Button *pButtons[] = { &this->Exit, &this->Restart, &this->ShutDown };
	const int iCount = (int)(sizeof(pButtons) / sizeof(pButtons[0]));
	int iWidth = 0;
	for(int i = 0; i < iCount; i++)
	{
		const int iNeeded = pButtons[i]->ContentWidth() + 2 * BUTTON_SPACE;
		iWidth = (iNeeded > iWidth) ? iNeeded : iWidth;
	}
	for(int i = 0; i < iCount; i++)
	{
		pButtons[i]->SetBounds(MARGIN + i * (iWidth + BUTTON_GAP), MARGIN, iWidth, BUTTON_HEIGHT);
	}
	this->SetClientSize(2 * MARGIN + iCount * iWidth + (iCount - 1) * BUTTON_GAP, 2 * MARGIN + BUTTON_HEIGHT);
}

void EndSessionForm::Open(void)
{
	if(!this->IsOpen())
	{
		this->CenterToScreen();
	}
	this->Show();
	this->Exit.Focus();
}

void EndSessionForm::OnFontChanged(void)
{
	Form::OnFontChanged();
	this->PlaceButtons(); //The texts have another width.
}

bool EndSessionForm::OnKeyDown(const KEYPRESS *pKey)
{
	if(pKey->uKey == KEY_ESCAPE)
	{
		this->Close();
		return true;
	}
	return Form::OnKeyDown(pKey);
}

bool EndSessionForm::Confirm(const char *sQuestion, const char *sCaption)
{
	return MessageBox::Show(this, sQuestion, sCaption, MB_YESNO, ICON_QUESTION) == DIALOG_YES;
}

void EndSessionForm::OnExit(Component *pSender)
{
	if(this->Confirm("Exit the desktop?\n\nAll applications on it are closed. Changes that are not saved are lost.", "Exit"))
	{
		Application::Exit(); //The kernel terminates the processes on the desktop when it closes.
	}
}

void EndSessionForm::OnRestart(Component *pSender)
{
	if(this->Confirm("Restart the system?\n\nApplications can ask you to save changes first. After 15 seconds, it restarts anyway.", "Restart"))
	{
		this->Close();
		::ShutDown(true);
	}
}

void EndSessionForm::OnShutDown(Component *pSender)
{
	if(this->Confirm("Shut down the system?\n\nApplications can ask you to save changes first. After 15 seconds, it shuts down anyway.", "Shutdown"))
	{
		this->Close();
		::ShutDown(false);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
