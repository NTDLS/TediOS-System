////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMTEST_MAINFORM_CPP_
#define _FORMTEST_MAINFORM_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    MainForm, see MainForm.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "MainForm.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

MainForm::MainForm(void)
{
	char sTitle[64];
	snprintf(sTitle, sizeof(sTitle), "Forms test, process %u", GetProcessId());
	this->SetText(sTitle);
	this->uClicks = 0;
	this->uSeconds = 0;
	this->bStarted = false;
	this->ShowSize();
}

bool MainForm::OnClosing(void)
{
	printf("FormTest %u: closing\n", GetProcessId());
	this->Other.Close();
	this->Controls.Close();
	this->Pictures.Close();
	return true;
}

void MainForm::ShowSize(void)
{
	char sSize[64];
	snprintf(sSize, sizeof(sSize), "The form is %d x %d pixels.", this->Width(), this->Height());
	this->Size.SetText(sSize);
}

void MainForm::OnGreet(Component *pSender)
{
	char sGreeting[300];
	snprintf(sGreeting, sizeof(sGreeting), "Hello, %s!", *this->Name.Text() ? this->Name.Text() : "nobody");
	this->Greeting.SetText(sGreeting);
	printf("FormTest %u: %s\n", GetProcessId(), sGreeting);
}

void MainForm::OnCount(Component *pSender)
{
	char sCount[32];
	this->uClicks++;
	snprintf(sCount, sizeof(sCount), "Clicked %u time%s", this->uClicks, (this->uClicks == 1) ? "" : "s");
	this->Count.SetText(sCount);
	printf("FormTest %u: %s\n", GetProcessId(), sCount);
}

void MainForm::OnSecond(Component *pSender)
{
	printf("FormTest %u: second form\n", GetProcessId());
	this->Other.Show();
}

void MainForm::OnShowControls(Component *pSender)
{
	printf("FormTest %u: all controls\n", GetProcessId());
	this->Controls.Show();
}

void MainForm::OnShowPictures(Component *pSender)
{
	printf("FormTest %u: pictures\n", GetProcessId());
	this->Pictures.Show();
}

//The first time: a path after formtest opens the pictures with it.
void MainForm::OnActivated(Component *pSender)
{
	if(this->bStarted)
	{
		return;
	}
	this->bStarted = true;
	const char *sArguments = GetArguments();
	if(sArguments && *sArguments)
	{
		char sPath[APPLICATION_MAX_PATH];
		FullPath(sArguments, sPath);
		this->Pictures.Show();
		this->Pictures.LoadFile(sPath);
	}
}

void MainForm::OnAnother(Component *pSender)
{
	uint uId = 0;
	const uint uResult = StartApplication(GetApplicationPath(), "", &uId);
	printf("FormTest %u: started another one: %s %u\n", GetProcessId(), (uResult == PROCESS_EXITED) ? "id" : "failed", uId);
}

void MainForm::OnAbout(Component *pSender)
{
	char sVerBlurb[255];
	char sVerTitle[255];

	snprintf(sVerBlurb, sizeof(sVerBlurb), "%s v%s by %s\n\n%s", TOS_APP_NAME, TOS_APP_VERSION, TOS_APP_COMPANY, TOS_APP_DESCRIPTION);
	snprintf(sVerTitle, sizeof(sVerTitle), "About %s", TOS_APP_NAME);

	MessageBox::Show(this, sVerBlurb, sVerTitle, MB_OK, ICON_INFORMATION);
}

void MainForm::OnQuit(Component *pSender)
{
	this->Close();
}

void MainForm::OnBlue(Component *pSender)
{
	this->SetBackColor(RGB(200, 220, 245));
	this->Blue->SetChecked(true);
	printf("FormTest %u: blue\n", GetProcessId());
}

void MainForm::OnGray(Component *pSender)
{
	this->SetBackColor(COLOR_PARENT);
	this->Blue->SetChecked(false);
	printf("FormTest %u: gray\n", GetProcessId());
}

void MainForm::OnDisable(Component *pSender)
{
	const bool bEnable = this->Disable->Checked();
	this->Disable->SetChecked(!bEnable);
	this->Count.SetEnabled(bEnable);
	this->Second.SetEnabled(bEnable);
	this->Another.SetEnabled(bEnable);
	printf("FormTest %u: buttons %s\n", GetProcessId(), bEnable ? "enabled" : "disabled");
}

void MainForm::OnResized(Component *pSender)
{
	this->ShowSize();
}

void MainForm::OnTick(Component *pSender)
{
	char sClock[48];
	snprintf(sClock, sizeof(sClock), "Running for %u seconds.", ++this->uSeconds);
	this->Clock.SetText(sClock);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
