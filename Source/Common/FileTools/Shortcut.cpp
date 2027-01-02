////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETOOLS_SHORTCUT_CPP_
#define _FILETOOLS_SHORTCUT_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Shortcuts, and opening files. See Shortcut.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"
#include "../Text/Text.h"
#include "../Associations/OpenWith.h"

#include "Shortcut.h"
#include "../Forms/RecentItems.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_LINKS			8	//Shortcuts that open shortcuts.
#define CONSOLE_APPLICATION	"Cmd"
#define CONSOLE_RUN			"/RUN "	//See its Entry.cpp.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void CopyText(char *sOut, uint uSize, const char *sText)
{
	strncpy(sOut, sText ? sText : "", uSize - 1);
	sOut[uSize - 1] = '\0';
}

Shortcut::Shortcut(void)
{
	this->sName[0] = '\0';
	this->sFile[0] = '\0';
	this->sApplication[0] = '\0';
	this->sArguments = NULL;
	this->sDirectory[0] = '\0';
}

Shortcut::~Shortcut(void)
{
	free(this->sArguments);
}

//A path of a shortcut that starts with "\" is on the disk of the shortcut, like its icons: not on the one that is current for who opens it.
static void OnItsDisk(char *sValue, const char *sShortcut)
{
	const uint uLength = strlen(sValue);
	if(sValue[0] != '\\' || !sShortcut[0] || sShortcut[1] != ':' || uLength + 3 > APPLICATION_MAX_PATH)
	{
		return;
	}
	memmove(sValue + 2, sValue, uLength + 1);
	sValue[0] = sShortcut[0];
	sValue[1] = ':';
}

bool Shortcut::Load(const char *sPath, char *sError, uint uErrorSize)
{
	DataDocument Document;
	if(!Document.Load(sPath))
	{
		if(Document.ErrorLine())
		{
			snprintf(sError, uErrorSize, "%s: %s, line %u.", sPath, Document.ErrorText(), Document.ErrorLine());
		}
		else{
			snprintf(sError, uErrorSize, "%s: %s.", sPath, Document.ErrorText());
		}
		return false;
	}
	CopyText(this->sName, sizeof(this->sName), Document.GetText("name", ""));
	CopyText(this->sFile, sizeof(this->sFile), Document.GetText("file", ""));
	CopyText(this->sApplication, sizeof(this->sApplication), Document.GetText("application", ""));
	free(this->sArguments);
	this->sArguments = DuplicateText(Document.GetText("arguments", ""));
	if(!this->sArguments)
	{
		snprintf(sError, uErrorSize, "%s: there is not enough memory.", sPath);
		return false;
	}
	CopyText(this->sDirectory, sizeof(this->sDirectory), Document.GetText("directory", ""));
	Trim(this->sApplication);
	Trim(this->sFile);
	OnItsDisk(this->sApplication, sPath);
	OnItsDisk(this->sFile, sPath);
	OnItsDisk(this->sDirectory, sPath);
	if(!this->sApplication[0] && !this->sFile[0])
	{
		snprintf(sError, uErrorSize, "%s does not say what to open: it needs \"application:\" or \"file:\".", sPath);
		return false;
	}
	return true;
}

//In double quotes, for YAML.
static void Quote(char *sOut, uint uSize, const char *sText)
{
	uint uAt = 0;
	sOut[uAt++] = '"';
	for(; *sText && uAt + 3 < uSize; sText++)
	{
		if(*sText == '"' || *sText == '\\')
		{
			sOut[uAt++] = '\\';
		}
		sOut[uAt++] = *sText;
	}
	sOut[uAt++] = '"';
	sOut[uAt] = '\0';
}

bool Shortcut::Create(const char *sTarget, const char *sDirectory, char *sName)
{
	//Named after the target: "Notes.txt.lnk", but an application without its extension.
	char sBase[FILE_MAX_NAME];
	char sPath[APPLICATION_MAX_PATH];
	const bool bApplication = FilePaths::IsApplication(sTarget);
	const bool bShortcut = FilePaths::IsShortcut(sTarget);
	CopyText(sBase, FILE_MAX_NAME - 10, FilePaths::NameOf(sTarget));	//Room for the number and the extension.
	if(!sBase[0])
	{
		snprintf(sBase, sizeof(sBase), "Disk %c", sTarget[0]);
	}
	const int iDot = LastIndexOf(sBase, '.');
	if((bApplication || bShortcut) && iDot > 0)
	{
		sBase[iDot] = '\0';
	}
	snprintf(sName, FILE_MAX_NAME, "%s" SHORTCUT_EXTENSION, sBase);
	FilePaths::Join(sPath, sDirectory, sName);
	for(int iNumber = 2; FilePaths::Exists(sPath) && iNumber < 100; iNumber++)
	{
		snprintf(sName, FILE_MAX_NAME, "%s (%d)" SHORTCUT_EXTENSION, sBase, iNumber);
		FilePaths::Join(sPath, sDirectory, sName);
	}
	if(bShortcut)
	{
		return FileSystem::CopyFile(sTarget, sPath);
	}

	const uint uSize = 2 * APPLICATION_MAX_PATH + 32;
	char *sText = (char *)malloc(uSize);
	if(!sText)
	{
		return false;
	}
	strcpy(sText, bApplication ? "application: " : "file: ");
	Quote(sText + strlen(sText), uSize - 32, sTarget);
	strcat(sText, "\r\n");
	File Output;
	const uint uLength = strlen(sText);
	const bool bSaved = Output.Open(sPath, FILE_WRITE | FILE_CREATE) && Output.Write(sText, uLength) == uLength;
	free(sText);
	return bSaved;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool Refuse(Form *pOwner, const char *sText)
{
	MessageBox::Show(pOwner, sText, "Open", MB_OK, ICON_ERROR);
	return false;
}

uint FileOpener::StartOnDesktop(const char *sPath, const char *sArguments, uint *pId, const char *sDirectory)
{
	if(IsFormApplication(sPath))
	{
		return StartApplication(sPath, sArguments, pId, sDirectory);
	}
	char sConsole[APPLICATION_MAX_PATH];
	if(!FindInstalledApplication(CONSOLE_APPLICATION, sConsole))
	{
		return PROCESS_FILE_ERROR;
	}
	//A batch file needs the shell, which Cmd starts without the option.
	const uint uSize = sizeof(CONSOLE_RUN) + strlen(sPath) + strlen(sArguments) + 4;
	char *sCommand = (char *)malloc(uSize);
	if(!sCommand)
	{
		return PROCESS_NO_MEMORY;
	}
	snprintf(sCommand, uSize, "%s\"%s\" %s", FilePaths::HasExtension(sPath, BATCH_EXTENSION) ? "" : CONSOLE_RUN, sPath, sArguments);
	const uint uResult = StartApplication(sConsole, sCommand, pId, sDirectory);
	free(sCommand);
	return uResult;
}

//Starting on a second thread, see FileOpener::StartAside().

#define SHOW_WORKING_AFTER		100		//Milliseconds. What starts faster changes nothing.

typedef struct _tag_Aside_Start {
	char sPath[APPLICATION_MAX_PATH];
	char sDirectory[APPLICATION_MAX_PATH];	//"" for the current one.
	char *sArguments;
	bool bAsItIs;
	uint uResult;
	uint uId;
	Event Done;
	struct _tag_Aside_Start *pNext;			//Of those that are starting. Only the thread of the forms has the list.
} ASIDESTART;

static ASIDESTART *gpStarting;

static int AsideThread(void *pArgument)
{
	ASIDESTART *pStart = (ASIDESTART *)pArgument;
	const char *sDirectory = pStart->sDirectory[0] ? pStart->sDirectory : NULL;
	pStart->uResult = pStart->bAsItIs ? StartApplication(pStart->sPath, pStart->sArguments, &pStart->uId, sDirectory)
		: FileOpener::StartOnDesktop(pStart->sPath, pStart->sArguments, &pStart->uId, sDirectory);
	pStart->Done.Set();	//The last use of it: StartAside() frees it.
	return 0;
}

uint FileOpener::StartAside(const char *sPath, const char *sArguments, uint *pId, const char *sDirectory, bool bAsItIs)
{
	*pId = 0;
	for(const ASIDESTART *pOther = gpStarting; pOther; pOther = pOther->pNext)
	{
		if(strcmpi(pOther->sPath, sPath) == 0 && strcmp(pOther->sArguments, sArguments) == 0)
		{
			return PROCESS_EXITED;	//A second click on it.
		}
	}
	ASIDESTART *pStart = new ASIDESTART;
	memset(pStart, 0, sizeof(ASIDESTART));
	CopyText(pStart->sPath, sizeof(pStart->sPath), sPath);
	CopyText(pStart->sDirectory, sizeof(pStart->sDirectory), sDirectory ? sDirectory : "");
	pStart->sArguments = DuplicateText(sArguments);
	pStart->bAsItIs = bAsItIs;
	if(!pStart->sArguments)
	{
		delete pStart;
		return PROCESS_NO_MEMORY;
	}
	pStart->pNext = gpStarting;
	gpStarting = pStart;

	uint uThread;
	if(!CreateThread(AsideThread, pStart, &uThread))
	{
		(void)AsideThread(pStart);	//Without a thread, nothing else goes on meanwhile.
	}
	if(!pStart->Done.Wait(SHOW_WORKING_AFTER) && !pStart->Done.IsSet())
	{
		Application::SetWorking(true);
		Timer Clock;	//Wakes HandleOne() to look whether it has started.
		Clock.SetInterval(50);
		Clock.Start();
		while(!pStart->Done.IsSet() && !ApplicationLoop::IsExiting() && ApplicationLoop::HandleOne())
		{
		}
		Application::SetWorking(false);
	}
	while(!pStart->Done.IsSet())	//The application exits, or CTRL+C.
	{
		if(!pStart->Done.Wait(100))
		{
			Sleep(10);
		}
	}

	for(ASIDESTART **ppLink = &gpStarting; *ppLink; ppLink = &(*ppLink)->pNext)
	{
		if(*ppLink == pStart)
		{
			*ppLink = pStart->pNext;
			break;
		}
	}
	const uint uResult = pStart->uResult;
	*pId = pStart->uId;
	free(pStart->sArguments);
	delete pStart;
	return uResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Starts what is at a path, next to this process and in a directory. False with a message.
static bool StartPath(const char *sGivenPath, const char *sArguments, const char *sGivenDirectory, Form *pOwner, uint *pId)
{
	char sText[APPLICATION_MAX_PATH + 96];
	*pId = 0;
	//Copies: the forms go on while it starts, so what these were in can change.
	char sPath[APPLICATION_MAX_PATH];
	char sDirectory[APPLICATION_MAX_PATH];
	CopyText(sPath, sizeof(sPath), sGivenPath);
	CopyText(sDirectory, sizeof(sDirectory), sGivenDirectory ? sGivenDirectory : "");
	const uint uResult = FileOpener::StartAside(sPath, sArguments, pId, sDirectory[0] ? sDirectory : NULL);
	if(uResult == PROCESS_NO_DIRECTORY)
	{
		snprintf(sText, sizeof(sText), "The directory %s is not there.", sDirectory);
		return Refuse(pOwner, sText);
	}
	if(uResult != PROCESS_EXITED)
	{
		snprintf(sText, sizeof(sText), "%s %s.", sPath, StartErrorText(uResult));
		return Refuse(pOwner, sText);
	}
	return true;
}

//The same for an application by its name, or its path.
static bool Start(const char *sApplication, const char *sArguments, const char *sDirectory, Form *pOwner, uint *pId)
{
	char sPath[APPLICATION_MAX_PATH];
	*pId = 0;
	if(!FindInstalledApplication(sApplication, sPath))
	{
		char sText[APPLICATION_MAX_PATH + 32];
		snprintf(sText, sizeof(sText), "There is no application \"%s\".", sApplication);
		return Refuse(pOwner, sText);
	}
	return StartPath(sPath, sArguments, sDirectory, pOwner, pId);
}

bool FileOpener::StartWith(const char *sApplication, const char *sArguments, const char *sDirectory, Form *pOwner, uint *pId)
{
	return Start(sApplication, sArguments, sDirectory, pOwner, pId);
}

//uLinks is how many shortcuts led to it.
static bool OpenPath(const char *sPath, const char *sDirectory, Form *pOwner, uint *pId, uint uLinks)
{
	char sText[APPLICATION_MAX_PATH + 96];
	SYSFILEINFO Info;
	*pId = 0;
	if(!FileSystem::GetFileInfo(sPath, &Info))
	{
		snprintf(sText, sizeof(sText), "Could not find %s:\n%s.", sPath, FileSystem::LastErrorText());
		return Refuse(pOwner, sText);
	}
	if(Info.uAttributes & FILEATTRIB_DIRECTORY)
	{
		return FileOpener::OpenWith("Explore", sPath, sDirectory, pOwner, pId);
	}
	if(FilePaths::IsApplication(sPath))
	{
		return Start(sPath, "", sDirectory, pOwner, pId);
	}
	if(FilePaths::IsShortcut(sPath))
	{
		if(uLinks >= MAX_LINKS)
		{
			snprintf(sText, sizeof(sText), "%s opens itself.", sPath);
			return Refuse(pOwner, sText);
		}
		Shortcut *pShortcut = new Shortcut();
		bool bStarted = false;
		if(!pShortcut->Load(sPath, sText, sizeof(sText)))
		{
			(void)Refuse(pOwner, sText);
		}
		else if(pShortcut->sApplication[0])
		{
			bStarted = Start(pShortcut->sApplication, pShortcut->sArguments, pShortcut->sDirectory[0] ? pShortcut->sDirectory : sDirectory,
				pOwner, pId);
		}
		else{
			bStarted = OpenPath(pShortcut->sFile, sDirectory, pOwner, pId, uLinks + 1);
		}
		delete pShortcut;
		return bStarted;
	}
	char sApplication[APPLICATION_MAX_PATH];
	return OpenWithDialog::Find(pOwner, sPath, sApplication) && FileOpener::OpenWith(sApplication, sPath, sDirectory, pOwner, pId);
}

bool FileOpener::Open(const char *sPath, const char *sDirectory, Form *pOwner, uint *pId)
{
	return OpenPath(sPath, sDirectory, pOwner, pId, 0);
}

//An application is found like when the shortcut is opened.
bool FileOpener::Target(const char *sPath, char *sTarget, Form *pOwner)
{
	char sText[APPLICATION_MAX_PATH + 96];
	Shortcut *pShortcut = new Shortcut();
	bool bFound = false;
	if(!pShortcut->Load(sPath, sText, sizeof(sText)))
	{
		(void)Refuse(pOwner, sText);
	}
	else if(pShortcut->sApplication[0])
	{
		bFound = FindInstalledApplication(pShortcut->sApplication, sTarget);
		if(!bFound)
		{
			snprintf(sText, sizeof(sText), "There is no application \"%s\".", pShortcut->sApplication);
			(void)Refuse(pOwner, sText);
		}
	}
	else{
		bFound = FilePaths::Exists(pShortcut->sFile);
		if(bFound)
		{
			CopyText(sTarget, APPLICATION_MAX_PATH, pShortcut->sFile);
		}
		else{
			snprintf(sText, sizeof(sText), "Could not find %s.", pShortcut->sFile);
			(void)Refuse(pOwner, sText);
		}
	}
	delete pShortcut;
	return bFound;
}

bool FileOpener::OpenLocation(const char *sPath, Form *pOwner, uint *pId)
{
	char sTarget[APPLICATION_MAX_PATH];
	*pId = 0;
	if(!FileOpener::Target(sPath, sTarget, pOwner))
	{
		return false;
	}
	char sArguments[APPLICATION_MAX_PATH + 16];
	snprintf(sArguments, sizeof(sArguments), "/select \"%s\"", sTarget);
	return Start("Explore", sArguments, NULL, pOwner, pId);
}

bool FileOpener::RunBatchFile(const char *sPath, const char *sDirectory, Form *pOwner, uint *pId)
{
	return StartPath(sPath, "", sDirectory, pOwner, pId);
}

bool FileOpener::OpenWith(const char *sApplication, const char *sFile, const char *sDirectory, Form *pOwner, uint *pId)
{
	char sArguments[PATH_ARGUMENT_SIZE] = "";
	(void)AddArgument(sArguments, sizeof(sArguments), sFile);
	char sWith[APPLICATION_MAX_PATH];	//Copies, like in StartPath().
	char sOpened[APPLICATION_MAX_PATH];
	CopyText(sWith, sizeof(sWith), sApplication);
	CopyText(sOpened, sizeof(sOpened), sFile);
	const bool bStarted = Start(sWith, sArguments, sDirectory, pOwner, pId);
	if(bStarted)
	{
		RecentItems::AddFile(sWith, sOpened);
	}
	return bStarted;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
