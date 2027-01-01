////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CMD_CMDFORM_CPP_
#define _CMD_CMDFORM_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    CmdForm, see CmdForm.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "CmdForm.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SHELL_NAME		"Shell"
#define SCREEN_COLUMNS	100				//Of the shell, whatever the size of the first console is.
#define SCREEN_LINES	30
#define FORM_BORDERS	60				//Pixels, more than the title, the borders and the scroll bar need.
#define SHELL_ARGUMENTS	"NOSTARTUP"		//See CommandShell.h of the shell.
#define SHELL_COMMAND	"/C "
#define RUN_OPTION		"/RUN "			//Also in Common\FileTools\Shortcut.cpp.
#define ATTACH_OPTION	"/ATTACH "		//Also in TaskMan\Source\Tasks.cpp.
#define MAX_PROCESSES	128

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

CmdForm::CmdForm(void)
{
}

//False, with a message, if the shell could not start.
bool CmdForm::Start(void)
{
	char sPath[APPLICATION_MAX_PATH];
	//As large as SCREEN_COLUMNS and SCREEN_LINES, or as the desktop has room for.
	const Rect rWork = Application::WorkArea();
	const int iColumns = (rWork.iWidth - FORM_BORDERS) / CHAR_WIDTH;
	const int iLines = (rWork.iHeight - MAINMENU_HEIGHT - FORM_BORDERS) / LINE_HEIGHT;
	this->View.SetScreenSize((iColumns < SCREEN_COLUMNS) ? iColumns : SCREEN_COLUMNS, (iLines < SCREEN_LINES) ? iLines : SCREEN_LINES);
	const char *sCommand = GetArguments();
	this->bCommand = sCommand[0] != '\0';
	if(strncmp(sCommand, ATTACH_OPTION, sizeof(ATTACH_OPTION) - 1) == 0)
	{
		return this->AttachTo((uint)atoi(sCommand + sizeof(ATTACH_OPTION) - 1));
	}
	if(strncmp(sCommand, RUN_OPTION, sizeof(RUN_OPTION) - 1) == 0)
	{
		return this->StartOne(sCommand + sizeof(RUN_OPTION) - 1);
	}
	char *sArguments = (char *)malloc(strlen(sCommand) + sizeof(SHELL_ARGUMENTS) + sizeof(SHELL_COMMAND));
	if(sArguments)
	{
		strcpy(sArguments, this->bCommand ? SHELL_COMMAND : SHELL_ARGUMENTS);
		strcat(sArguments, sCommand);
	}
	if(this->bCommand)
	{
		this->SetText(sCommand);
	}
	const uint uResult = !sArguments ? (uint)PROCESS_NO_MEMORY : FindApplication(SHELL_NAME, sPath) ? this->View.Start(sPath, sArguments)
		: (uint)PROCESS_FILE_ERROR;
	free(sArguments);
	if(uResult != PROCESS_EXITED)
	{
		MessageBox::Show(NULL, (uResult == PROCESS_NO_MEMORY) ? "There is not enough memory."
			: "The shell, " SHELL_NAME APPLICATION_EXTENSION ", could not be started. Is it in PATH?", "Cmd", MB_OK, ICON_ERROR);
		return false;
	}
	this->Place();
	return true;
}

void CmdForm::OnConsoleChanged(uint uProcessId)
{
	this->View.ConsoleChanged(uProcessId);
}

bool CmdForm::OnKeyDown(const KEYPRESS *pKey)
{
	if((pKey->uKey == KEY_RETURN || this->bCommand) && !this->View.IsRunning())
	{
		this->Close();
		return true;
	}
	return Form::OnKeyDown(pKey);
}

//Starts the application at the start of the text, with the rest as its arguments. False, with a message, if it could not start.
bool CmdForm::StartOne(const char *sText)
{
	char sName[APPLICATION_MAX_PATH] = "";
	char sPath[APPLICATION_MAX_PATH];
	(void)NextArgument(&sText, sName, sizeof(sName));
	while(*sText == ' ')
	{
		sText++;
	}
	const uint uResult = FindInstalledApplication(sName, sPath) ? this->View.Start(sPath, sText) : (uint)PROCESS_FILE_ERROR;
	if(uResult != PROCESS_EXITED)
	{
		char sError[APPLICATION_MAX_PATH + 96];
		snprintf(sError, sizeof(sError), "%s %s.", sName, StartErrorText(uResult));
		MessageBox::Show(NULL, sError, "Cmd", MB_OK, ICON_ERROR);
		return false;
	}
	this->SetText(sPath);
	this->Place();
	return true;
}

//Displays the console that a process is on. False, with a message, if it can not be.
bool CmdForm::AttachTo(uint uId)
{
	if(!this->View.Attach(uId))
	{
		MessageBox::Show(NULL, "The console of this application can not be displayed. It has ended, or another form has it.", "Cmd", MB_OK, ICON_ERROR);
		return false;
	}
	static PROCESSINFO Processes[MAX_PROCESSES];
	const uint uCount = ListProcesses(Processes, MAX_PROCESSES);
	for(uint uProcess = 0; uProcess < uCount && uProcess < MAX_PROCESSES; uProcess++)
	{
		if(Processes[uProcess].uId == uId)
		{
			this->SetText(FilePaths::NameOf(Processes[uProcess].sPath));
		}
	}
	this->Place();
	return true;
}

//The form around the screen of what has started.
void CmdForm::Place(void)
{
	//A console that was attached keeps its size, which can be more than the desktop has room for.
	const Rect rWork = Application::WorkArea();
	const int iWidth = this->View.FullWidth();
	const int iHeight = MAINMENU_HEIGHT + this->View.FullHeight();
	this->SetClientSize((iWidth > rWork.iWidth - FORM_BORDERS) ? rWork.iWidth - FORM_BORDERS : iWidth,
		(iHeight > rWork.iHeight - FORM_BORDERS) ? rWork.iHeight - FORM_BORDERS : iHeight);
	this->SetMinimumSize(240, 120);
	this->View.SetBounds(0, MAINMENU_HEIGHT, this->ClientWidth(), this->ClientHeight() - MAINMENU_HEIGHT);
	this->View.Focus();
}

void CmdForm::OnEditOpening(Component *pSender)
{
	this->CopyItem->SetEnabled(this->View.CanCopy());
	this->PasteItem->SetEnabled(this->View.CanPaste());
}

void CmdForm::OnCopy(Component *pSender)
{
	this->View.Copy();
}

void CmdForm::OnPaste(Component *pSender)
{
	this->View.Paste();
}

void CmdForm::OnSelectAll(Component *pSender)
{
	this->View.SelectAll();
}

void CmdForm::OnAbout(Component *pSender)
{
	char sVerBlurb[255];
	char sVerTitle[255];

	snprintf(sVerBlurb, sizeof(sVerBlurb), "%s v%s by %s\n\n%s", TOS_APP_NAME, TOS_APP_VERSION, TOS_APP_COMPANY, TOS_APP_DESCRIPTION);
	snprintf(sVerTitle, sizeof(sVerTitle), "About %s", TOS_APP_NAME);

	MessageBox::Show(this, sVerBlurb, sVerTitle, MB_OK, ICON_INFORMATION);
}

void CmdForm::OnEnded(Component *pSender)
{
	if(this->bCommand)
	{
		//The shell exits with the code of what it ran.
		char sText[64];
		snprintf(sText, sizeof(sText), "Finished with code %d - press any key to close", this->View.ExitCode());
		this->SetText((this->View.Result() == PROCESS_EXITED) ? sText : "Finished - press any key to close");
	}
	else if(this->View.Result() == PROCESS_EXITED)
	{
		this->Close(); //"Exit"
	}
	else{
		this->SetText("Cmd - the shell has exited, Enter closes"); //Its text says why.
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
