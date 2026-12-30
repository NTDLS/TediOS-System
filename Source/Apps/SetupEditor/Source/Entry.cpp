////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SETUPEDITOR_ENTRY_CPP_
#define _SETUPEDITOR_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    SETUPEDITOR [script]

    Writes setup scripts and compiles them: a toolbar, the script with the colors of YAML, and what the compiler says under it.
        See Documentation/Libraries/Setup.md.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Forms/Forms.h"
#include "../../../Common/Forms/FileDialog.h"
#include "../../../Common/Forms/TextFile.h"
#include "../../../Common/FileTools/FileJob.h"
#include "../../../Common/Text/TextParser.h"
#include "../../../Common/Setup/Setup.h"
#include "EditorFormDesign.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SCRIPT_MAX_SIZE		(256 * 1024)

static const char gNewScript[] =
	"name: MyApp\n"
	"version: 1.0.0\n"
	"publisher: Me\n"
	"website: https://example.com\n"
	"# license: License.txt\n"
	"# readme: Readme.md\n"
	"# icon: [MyApp_16.png, MyApp_32.png]\n"
	"\n"
	"# Paths in \"from\" are relative to this script, those in \"to\" to Apps\\MyApp.\n"
	"files:\n"
	"  - from: MyApp.bxe\n"
	"\n"
	"shortcuts:\n"
	"  task_menu:\n"
	"    - { name: MyApp, application: MyApp.bxe }\n"
	"  desktop:\n"
	"    - { name: MyApp, application: MyApp.bxe, optional: true }\n"
	"\n"
	"run_after: MyApp.bxe\n"
	"\n"
	"# requires: 1.2\n"
	"# associations: [{ extensions: [myx], application: MyApp.bxe, icon: [MyApp_16.png, MyApp_32.png] }]\n"
	"# context_menu: [{ text: Open with &MyApp, application: MyApp.bxe, extensions: [myx], arguments: '{file}' }]\n"
	"# path: true\n"
	"# startup: [{ name: MyApp, application: MyApp.bxe }]\n"
	"# after_install: Setup.bat\n"
	"# before_uninstall: Cleanup.bat\n";

typedef struct _tag_Compile_Work {
	const char *sScript;
	char *sOutput;
	DataText Messages;		//One on each line. The thread of the job can not add them to the form.
	FileJob *pJob;
	bool bOk;
} COMPILEWORK;

static void AddMessage(COMPILEWORK *pWork, const char *sText)
{
	(void)pWork->Messages.Add(sText, strlen(sText));
	(void)pWork->Messages.Add('\n');
}

static void OnCompilerMessage(void *pUser, const char *sText)
{
	COMPILEWORK *pWork = (COMPILEWORK *)pUser;
	AddMessage(pWork, sText);
	(void)pWork->pJob->Progress(sText, 0, 0);
}

static void CompileWork(FileJob *pJob, void *pArgument)
{
	COMPILEWORK *pWork = (COMPILEWORK *)pArgument;
	char sWhy[SETUP_WHY_SIZE];
	pWork->pJob = pJob;
	pJob->SetWhat("Compiling");
	pWork->bOk = Setup::Compile(pWork->sScript, NULL, pWork->sOutput, OnCompilerMessage, pWork, sWhy);
	if(pWork->bOk)
	{
		char sText[APPLICATION_MAX_PATH + 16];
		snprintf(sText, sizeof(sText), "Made %s", pWork->sOutput);
		AddMessage(pWork, sText);
	}
	else{
		char sText[SETUP_WHY_SIZE + 16];
		snprintf(sText, sizeof(sText), "Error: %s", sWhy);
		AddMessage(pWork, sText);
	}
}

//The line that a message names, like "Line 4: ..." or "..., line 4.", from 0. -1 for none.
static int LineOf(const char *sText)
{
	for(const char *sPos = sText; *sPos; sPos++)
	{
		if(strnicmp(sPos, "line ", 5) == 0 && sPos[5] >= '0' && sPos[5] <= '9')
		{
			int iLine = 0;
			for(sPos += 5; *sPos >= '0' && *sPos <= '9' && iLine < 1000000; sPos++)
			{
				iLine = iLine * 10 + (*sPos - '0');
			}
			return iLine - 1;
		}
	}
	return -1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////

class EditorForm : public EditorFormDesign {
public:
	EditorForm(void)
	{
		this->sPath[0] = '\0';
		this->Editor.SetLanguage("yaml");
		this->Editor.SetLineNumbers(true);
		this->Editor.SetMarks(true);
		this->Editor.Send(SCI_SETUSETABS, false);
		this->Editor.Send(SCI_SETTABWIDTH, 2);
		this->Editor.Changed.Add(this, &EditorForm::OnChanged);
		this->New();
		this->Editor.Focus();
	}

	void Start(const char *sFile)
	{
		char sFull[APPLICATION_MAX_PATH];
		if(sFile[0] && FullPath(sFile, sFull))
		{
			this->Load(sFull);
		}
	}

protected:
	virtual void OnNew(Component *pSender)
	{
		if(this->AskToSave())
		{
			this->New();
		}
	}

	virtual void OnOpen(Component *pSender)
	{
		if(!this->AskToSave())
		{
			return;
		}
		OpenFileDialog Dialog;
		Dialog.SetExtensions(".setup;*");
		if(Dialog.ShowDialog(this) == DIALOG_OK)
		{
			this->Load(Dialog.FileName());
		}
	}

	virtual void OnSave(Component *pSender)
	{
		(void)this->Save();
	}

	virtual void OnCompile(Component *pSender)
	{
		char sOutput[APPLICATION_MAX_PATH];
		(void)this->Compile(sOutput);
	}

	virtual void OnRun(Component *pSender)
	{
		char sOutput[APPLICATION_MAX_PATH];
		uint uId;
		if(this->Compile(sOutput) && StartApplication(sOutput, "", &uId) != PROCESS_EXITED)
		{
			this->Output.Add("Error: the setup could not be started.");
		}
	}

	virtual void OnMessage(Component *pSender)
	{
		const int iLine = LineOf(this->Output.ItemText(this->Output.SelectedIndex()));
		if(iLine >= 0)
		{
			this->Editor.GoToLine(iLine);
			this->Editor.Focus();
		}
	}

	virtual bool OnClosing(void)
	{
		return this->AskToSave();
	}

	virtual bool OnKeyDown(const KEYPRESS *pKey)
	{
		const uint uModifiers = pKey->uModifiers & (KEYMOD_CTRL | KEYMOD_ALT | KEYMOD_SHIFT);
		if(uModifiers == KEYMOD_CTRL && pKey->uKey == KEY_N)
		{
			this->OnNew(this);
		}
		else if(uModifiers == KEYMOD_CTRL && pKey->uKey == KEY_O)
		{
			this->OnOpen(this);
		}
		else if(uModifiers == KEYMOD_CTRL && pKey->uKey == KEY_S)
		{
			(void)this->Save();
		}
		else if(!uModifiers && pKey->uKey == KEY_F7)
		{
			this->OnCompile(this);
		}
		else if(!uModifiers && pKey->uKey == KEY_F5)
		{
			this->OnRun(this);
		}
		else{
			return EditorFormDesign::OnKeyDown(pKey);
		}
		return true;
	}

private:
	void OnChanged(Component *pSender)
	{
		this->UpdateTitle();
	}

	void New(void)
	{
		this->Editor.LoadText(gNewScript, strlen(gNewScript));
		this->sPath[0] = '\0';
		this->ClearOutput();
		this->UpdateTitle();
	}

	void ClearOutput(void)
	{
		this->Output.Clear();
		this->sLast[0] = '\0';
		this->Editor.ClearMarks(LINEMARK_ERROR);
	}

	const char *FileName(void)
	{
		return this->sPath[0] ? this->sPath + LastIndexOf(this->sPath, '\\') + 1 : "Untitled";
	}

	void UpdateTitle(void)
	{
		char sTitle[APPLICATION_MAX_PATH + 24];
		snprintf(sTitle, sizeof(sTitle), "%s%s - Setup Editor", this->Editor.IsModified() ? "*" : "", this->FileName());
		this->SetText(sTitle);
	}

	void Load(const char *sFile)
	{
		char sWhy[TEXTFILE_WHY_SIZE];
		if(!this->Editor.LoadFile(sFile, SCRIPT_MAX_SIZE, sWhy))
		{
			MessageBox::Show(this, sWhy, "Setup Editor", MB_OK, ICON_ERROR);
			return;
		}
		snprintf(this->sPath, sizeof(this->sPath), "%s", sFile);
		this->ClearOutput();
		this->UpdateTitle();
	}

	bool Save(void)
	{
		char sFile[APPLICATION_MAX_PATH];
		snprintf(sFile, sizeof(sFile), "%s", this->sPath);
		if(!sFile[0])
		{
			SaveFileDialog Dialog;
			Dialog.SetExtensions(".setup;*");
			Dialog.SetDefaultExtension(".setup");
			Dialog.SetFileName("MyApp.setup");
			if(Dialog.ShowDialog(this) != DIALOG_OK)
			{
				return false;
			}
			snprintf(sFile, sizeof(sFile), "%s", Dialog.FileName());
		}
		char sWhy[TEXTFILE_WHY_SIZE];
		if(!this->Editor.SaveFile(sFile, sWhy))
		{
			MessageBox::Show(this, sWhy, "Setup Editor", MB_OK, ICON_ERROR);
			return false;
		}
		strcpy(this->sPath, sFile);
		this->UpdateTitle();
		return true;
	}

	bool AskToSave(void)
	{
		if(!this->Editor.IsModified())
		{
			return true;
		}
		char sText[APPLICATION_MAX_PATH + 48];
		snprintf(sText, sizeof(sText), "Save the changes to %s?", this->FileName());
		switch(MessageBox::Show(this, sText, "Setup Editor", MB_YESNOCANCEL, ICON_QUESTION))
		{
			case DIALOG_YES:	return this->Save();
			case DIALOG_NO:		return true;
			default:			return false;
		}
	}

	//Saves, and compiles into {Name}-Setup.bxe next to the script, which sOutput gets.
	bool Compile(char *sOutput)
	{
		this->ClearOutput();
		if(!this->Save())
		{
			return false;
		}
		COMPILEWORK Work;
		sOutput[0] = '\0';
		Work.sScript = this->sPath;
		Work.sOutput = sOutput;
		Work.Messages.Init();
		Work.bOk = false;
		bool bCanceled = false;
		(void)FileJob::Run(this, "Compiling", CompileWork, &Work, &bCanceled);

		const char *sText = Work.Messages.uLength ? Work.Messages.sText : "";
		uint uLength = Work.Messages.uLength;
		uint uStart = 0;
		for(uint uChar = 0; uChar < uLength; uChar++)
		{
			if(sText[uChar] == '\n')
			{
				snprintf(this->sLast, sizeof(this->sLast), "%.*s", (int)(uChar - uStart), sText + uStart);
				this->Output.Add(this->sLast);
				uStart = uChar + 1;
			}
		}
		Work.Messages.Free();
		if(this->Output.Count())
		{
			this->Output.SetSelectedIndex(this->Output.Count() - 1);
		}
		//The last message is the result. An error that names a line gets a mark there.
		const int iLine = Work.bOk ? -1 : LineOf(this->sLast);
		if(iLine >= 0)
		{
			this->Editor.SetMark(iLine, LINEMARK_ERROR);
			this->Editor.GoToLine(iLine);
		}
		return Work.bOk;
	}

	char sPath[APPLICATION_MAX_PATH];	//Of the script, "" until it is saved.
	char sLast[SETUP_WHY_SIZE + 16];	//The last message.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	if(!Application::Initialize())
	{
		return 1; //Not on a desktop.
	}
	char sFile[APPLICATION_MAX_PATH] = "";
	const char *sArguments = GetArguments();
	(void)NextArgument(&sArguments, sFile, sizeof(sFile));
	EditorForm *pForm = new EditorForm();
	pForm->Start(sFile);
	const int iResult = Application::Run(pForm);
	delete pForm;
	return iResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
