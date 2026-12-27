////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMTEST_ENTRY_CPP_
#define _FORMTEST_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Tests the Forms library: a form with labels, text boxes, buttons, a timer and a context menu, and a second form.
        "All controls" opens a form with the other controls and the dialogs, see Controls.h, and "Pictures" one with
        pictures, see Pictures.h: "formtest C:\Pics\Logo.png" opens it with that file. "Run another" starts one
        more FORMTEST on the same desktop. What happens is printed, which also puts it in the
        serial log.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/sprintf.H"
#include "SecondFormDesign.h"
#include "MainFormDesign.h"
#include "Controls.h"
#include "Pictures.h"
#include "TOSVersion.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class SecondForm : public SecondFormDesign {
public:
	SecondForm(void)
	{
	}

private:
	void OnOk(Component *pSender)
	{
		printf("FormTest %u: the password has %u characters\n", GetProcessId(), strlen(this->Password.Text()));
		this->Close();
	}

};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class MainForm : public MainFormDesign {
public:
	MainForm(void)
	{
		char sTitle[64];
		snprintf(sTitle, sizeof(sTitle), "Forms test, process %u", GetProcessId());
		this->SetText(sTitle);
		this->uClicks = 0;
		this->uSeconds = 0;
		this->bStarted = false;
		this->ShowSize();
	}

protected:
	virtual bool OnClosing(void)
	{
		printf("FormTest %u: closing\n", GetProcessId());
		this->Other.Close();
		this->Controls.Close();
		this->Pictures.Close();
		return true;
	}

private:
	void ShowSize(void)
	{
		char sSize[64];
		snprintf(sSize, sizeof(sSize), "The form is %d x %d pixels.", this->Width(), this->Height());
		this->Size.SetText(sSize);
	}

	void OnGreet(Component *pSender)
	{
		char sGreeting[300];
		snprintf(sGreeting, sizeof(sGreeting), "Hello, %s!", *this->Name.Text() ? this->Name.Text() : "nobody");
		this->Greeting.SetText(sGreeting);
		printf("FormTest %u: %s\n", GetProcessId(), sGreeting);
	}

	void OnCount(Component *pSender)
	{
		char sCount[32];
		this->uClicks++;
		snprintf(sCount, sizeof(sCount), "Clicked %u time%s", this->uClicks, (this->uClicks == 1) ? "" : "s");
		this->Count.SetText(sCount);
		printf("FormTest %u: %s\n", GetProcessId(), sCount);
	}

	void OnSecond(Component *pSender)
	{
		printf("FormTest %u: second form\n", GetProcessId());
		this->Other.Show();
	}

	void OnShowControls(Component *pSender)
	{
		printf("FormTest %u: all controls\n", GetProcessId());
		this->Controls.Show();
	}

	void OnShowPictures(Component *pSender)
	{
		printf("FormTest %u: pictures\n", GetProcessId());
		this->Pictures.Show();
	}

	//The first time: a path after formtest opens the pictures with it.
	void OnActivated(Component *pSender)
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

	void OnAnother(Component *pSender)
	{
		uint uId = 0;
		const uint uResult = StartApplication(GetApplicationPath(), "", &uId);
		printf("FormTest %u: started another one: %s %u\n", GetProcessId(), (uResult == PROCESS_EXITED) ? "id" : "failed", uId);
	}

	void OnAbout(Component *pSender)
	{
		char sVerBlurb[255];
		char sVerTitle[255];

		snprintf(sVerBlurb, sizeof(sVerBlurb), "%s v%s by %s\n\n%s", TOS_APP_NAME, TOS_APP_VERSION, TOS_APP_COMPANY, TOS_APP_DESCRIPTION);
		snprintf(sVerTitle, sizeof(sVerTitle), "About %s", TOS_APP_NAME);

		MessageBox::Show(this, sVerBlurb, sVerTitle, MB_OK, ICON_INFORMATION);
	}

	void OnQuit(Component *pSender)
	{
		this->Close();
	}

	void OnBlue(Component *pSender)
	{
		this->SetBackColor(RGB(200, 220, 245));
		this->Blue->SetChecked(true);
		printf("FormTest %u: blue\n", GetProcessId());
	}

	void OnGray(Component *pSender)
	{
		this->SetBackColor(COLOR_PARENT);
		this->Blue->SetChecked(false);
		printf("FormTest %u: gray\n", GetProcessId());
	}

	void OnDisable(Component *pSender)
	{
		const bool bEnable = this->Disable->Checked();
		this->Disable->SetChecked(!bEnable);
		this->Count.SetEnabled(bEnable);
		this->Second.SetEnabled(bEnable);
		this->Another.SetEnabled(bEnable);
		printf("FormTest %u: buttons %s\n", GetProcessId(), bEnable ? "enabled" : "disabled");
	}

	void OnResized(Component *pSender)
	{
		this->ShowSize();
	}

	void OnTick(Component *pSender)
	{
		char sClock[48];
		snprintf(sClock, sizeof(sClock), "Running for %u seconds.", ++this->uSeconds);
		this->Clock.SetText(sClock);
	}

	SecondForm Other;
	ControlsForm Controls;
	PicturesForm Pictures;
	bool bStarted;
	uint uClicks;
	uint uSeconds;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	MainForm Main;
	const int iResult = Application::Run(&Main);
	printf("FormTest %u: exited\n", GetProcessId());
	return iResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
