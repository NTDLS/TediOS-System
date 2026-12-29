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
#include "../Imaging/ApplicationIcon.h"
#include "../Imaging/Icons.h"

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
	this->sIcon[0] = '\0';
}

Shortcut::~Shortcut(void)
{
	free(this->sArguments);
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
	CopyText(this->sIcon, sizeof(this->sIcon), Document.GetText("icon", ""));
	Trim(this->sApplication);
	Trim(this->sFile);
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

//An icon of System\Icons. Not all have every size: then it is made from the large one.
static const Image *SystemIcon(const char *sName, int iSize)
{
	const Image *pIcon = Icons::Get(sName, iSize);
	const char *sDirectory = Icons::Directory();
	if(pIcon || !sDirectory || !Icons::Get(sName, ICONS_LARGE))
	{
		return pIcon;
	}
	char sPath[APPLICATION_MAX_PATH];
	snprintf(sPath, sizeof(sPath), "%s\\%s_%d.png", sDirectory, sName, ICONS_LARGE);
	return ApplicationIcon::Get(sPath, iSize);
}

const Image *Shortcut::Icon(const char *sPath, int iSize) const
{
	char sFound[APPLICATION_MAX_PATH];
	const Image *pIcon = NULL;
	if(FilePaths::HasExtension(this->sIcon, ".png"))
	{
		if(this->sIcon[1] == ':')
		{
			strcpy(sFound, this->sIcon);
		}
		else{
			char sParent[APPLICATION_MAX_PATH];
			FilePaths::ParentOf(sPath, sParent);
			FilePaths::Join(sFound, sParent, this->sIcon);
		}
		pIcon = ApplicationIcon::Get(sFound, iSize);
	}
	else if(this->sIcon[0])
	{
		pIcon = SystemIcon(this->sIcon, iSize);
	}
	if(pIcon)
	{
		return pIcon;
	}
	if(this->sFile[0])
	{
		return FilePaths::IsApplication(this->sFile) ? ApplicationIcon::Get(this->sFile, iSize) : NULL;
	}
	return FindInstalledApplication(this->sApplication, sFound) ? ApplicationIcon::Get(sFound, iSize) : NULL;
}

const Image *Shortcut::IconOf(const char *sPath, int iSize)
{
	Shortcut *pShortcut = new Shortcut();
	char sError[8];
	const Image *pIcon = pShortcut->Load(sPath, sError, sizeof(sError)) ? pShortcut->Icon(sPath, iSize) : NULL;
	delete pShortcut;
	return pIcon;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool Refuse(Form *pOwner, const char *sText)
{
	MessageBox::Show(pOwner, sText, "Open", MB_OK, ICON_ERROR);
	return false;
}

uint FileOpener::StartOnDesktop(const char *sPath, const char *sArguments, uint *pId)
{
	if(IsFormApplication(sPath))
	{
		return StartApplication(sPath, sArguments, pId);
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
	const uint uResult = StartApplication(sConsole, sCommand, pId);
	free(sCommand);
	return uResult;
}

//Starts what is at a path, next to this process and in a directory. False with a message.
static bool StartPath(const char *sPath, const char *sArguments, const char *sDirectory, Form *pOwner, uint *pId)
{
	char sText[APPLICATION_MAX_PATH + 96];
	*pId = 0;
	char sKept[APPLICATION_MAX_PATH];
	CopyText(sKept, sizeof(sKept), GetCurrentDirectory());
	const bool bDirectory = sDirectory && sDirectory[0];
	if(bDirectory && !SetCurrentDirectory(sDirectory))
	{
		snprintf(sText, sizeof(sText), "The directory %s is not there.", sDirectory);
		return Refuse(pOwner, sText);
	}
	const uint uResult = FileOpener::StartOnDesktop(sPath, sArguments, pId);
	if(bDirectory && sKept[0])
	{
		SetCurrentDirectory(sKept);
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
	const bool bStarted = Start(sApplication, sArguments, sDirectory, pOwner, pId);
	if(bStarted)
	{
		RecentItems::AddFile(sApplication, sFile);
	}
	return bStarted;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
