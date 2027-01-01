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

#define RUN_FILE		"Run.yaml"		//What was run, the newest first, in the directory of Desktop.
#define RUN_MAX			20
#define RUN_GAP			8				//Between the form and the edges: the left one of the screen and the taskbar.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

RunForm::RunForm(Taskbar *pTaskbar)
{
	this->pTaskbar = pTaskbar;
}

void RunForm::Open(void)
{
	if(!this->IsOpen())
	{
		this->LoadHistory();
		this->Command.SetSelectedIndex(-1);
		this->Command.SetText("");
		this->Command.SetSelectedIndex(0); //Nothing without a history.
		this->Error.SetText("");
		const Rect rWork = Application::WorkArea();
		this->SetBounds(rWork.iX + RUN_GAP, rWork.Bottom() - this->Height() - RUN_GAP, this->Width(), this->Height());
	}
	this->Show();
	this->Command.Focus();
	this->Command.SelectAll();
}

void RunForm::LoadHistory(void)
{
	this->Command.Clear();
	char sFile[APPLICATION_MAX_PATH];
	AppSettings::GetPath("Desktop", RUN_FILE, sFile);
	DataDocument Document;
	if(!Document.Load(sFile))
	{
		return;
	}
	const DataNode *pCommands = Document.Find("commands");
	for(const DataNode *pItem = pCommands ? pCommands->First() : NULL; pItem && this->Command.Count() < RUN_MAX; pItem = pItem->Next())
	{
		if(pItem->Text() && pItem->Text()[0])
		{
			(void)this->Command.Add(pItem->Text());
		}
	}
}

//One line of the file: in quotes, in which a quote is written twice.
static void WriteCommand(File *pOutput, const char *sCommand)
{
	pOutput->Write("  - '", 5);
	for(; *sCommand; sCommand++)
	{
		if(*sCommand == '\'')
		{
			pOutput->Write("'", 1);
		}
		pOutput->Write(sCommand, 1);
	}
	pOutput->Write("'\r\n", 3);
}

void RunForm::AddHistory(const char *sCommand)
{
	char sFile[APPLICATION_MAX_PATH];
	AppSettings::GetPath("Desktop", RUN_FILE, sFile);
	File Output;
	if(!Output.Open(sFile, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE))
	{
		return;
	}
	static const char gStart[] = "#What the Run form has started.\r\ncommands:\r\n";
	Output.Write(gStart, sizeof(gStart) - 1);
	WriteCommand(&Output, sCommand);
	for(int iItem = 0, iCount = 1; iItem < this->Command.Count() && iCount < RUN_MAX; iItem++)
	{
		if(strcmp(this->Command.ItemText(iItem), sCommand))
		{
			WriteCommand(&Output, this->Command.ItemText(iItem));
			iCount++;
		}
	}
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
	this->AddHistory(this->Command.Text());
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
