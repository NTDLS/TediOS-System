////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _EXPLORE_DESKTOP_CPP_
#define _EXPLORE_DESKTOP_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Desktop: the desktop with icons and a taskbar, see Desktop.h. Start it from the shell: "\apps\desktop\desktop". Task, End Session, Exit ends it,
        and the applications on its desktop with it.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/sprintf.H"
#include "Desktop.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

RunForm::RunForm(Taskbar *pTaskbar)
{
	this->pTaskbar = pTaskbar;
}

void RunForm::Open(void)
{
	if(!this->IsOpen())
	{
		this->Command.SetText("");
		this->Error.SetText("");
		this->CenterToScreen();
	}
	this->Show();
	this->Command.Focus();
}

void RunForm::OnOk(Component *pSender)
{
	//The first word is the application, the rest is for it.
	const char *sArguments = this->Command.Text();
	char sName[APPLICATION_MAX_PATH] = "";
	(void)NextArgument(&sArguments, sName, sizeof(sName));
	while(*sArguments == ' ')
	{
		sArguments++;
	}
	if(!sName[0])
	{
		return;
	}

	char sPath[APPLICATION_MAX_PATH];
	if(!FindInstalledApplication(sName, sPath))
	{
		char sError[APPLICATION_MAX_PATH + 32];
		snprintf(sError, sizeof(sError), "There is no application \"%s\".", sName);
		this->Error.SetText(sError);
		return;
	}

	uint uId = 0;
	const uint uResult = FileOpener::StartAside(sPath, sArguments, &uId);
	if(uResult != PROCESS_EXITED)
	{
		char sError[128];
		snprintf(sError, sizeof(sError), "It %s.", StartErrorText(uResult));
		this->Error.SetText(sError);
		if(!this->IsOpen())	//It was closed while the application was starting.
		{
			MessageBox::Show(NULL, sError, "Run", MB_OK, ICON_ERROR);
		}
		return;
	}
	//printf("Desktop: started %s, application %u\n", sPath, uId);
	this->Close();
	this->pTaskbar->Started(uId);
}

void RunForm::OnCancel(Component *pSender)
{
	this->Close();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Does the screen have this size? When somebody at another system looks at it, the desktop can have another one than it asked for.
static bool HasSize(uint uWidth, uint uHeight)
{
	GRAPHICSMODE Mode;
	for(uint uIndex = 0; Graphics::GetMode(uIndex, &Mode); uIndex++)
	{
		if(Mode.uWidth == uWidth && Mode.uHeight == uHeight)
		{
			return true;
		}
	}
	return false;
}

int DesktopMain(void)
{
	SYSDESKTOPINFO Info;
	if(Desktop::GetInfo(&Info))
	{
		printf("Desktop is running already: start applications with Task, Run...\n");
		return 1;
	}
	uint uWidth, uHeight;
	DesktopSettings::Resolution(&uWidth, &uHeight);
	if(!Application::CreateDesktop(DesktopSettings::Color(), uWidth, uHeight))
	{
		return 1;
	}

	const int iWidth = Application::DesktopWidth();
	const int iHeight = Application::DesktopHeight();
	if(!HasSize(uWidth, uHeight))
	{
		printf("The desktop is %d x %d: this screen has no %u x %u. \"VidTest Modes\" lists the sizes that it has.\n", iWidth, iHeight, uWidth, uHeight);
	}
	Desktop::SetWorkArea(0, 0, iWidth, iHeight - TASKBAR_HEIGHT);

	Taskbar Bar;
	Background Back(&Bar);
	Bar.SetBounds(0, iHeight - TASKBAR_HEIGHT, iWidth, TASKBAR_HEIGHT);
	Back.SetBounds(0, 0, iWidth, iHeight - TASKBAR_HEIGHT);
	Back.View.Reload();
	if(!Bar.Show())
	{
		return 1;
	}
	const int iResult = Application::Run(&Back);
	//printf("Desktop: ended\n");
	return iResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
