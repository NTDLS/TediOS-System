////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETOOLS_SHORTCUT_H_
#define _FILETOOLS_SHORTCUT_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Shortcuts, *.lnk files, and opening files like a double click does. A shortcut is YAML:

        name: Computer
        application: explore
        arguments: C:\Files
        directory: C:\Files
        icon: [\System\Icons\Computer_16.png, \System\Icons\Computer_32.png]

    "icon" is one PNG file or one for each size. FileIcons::Get() reads it and says which icon a shortcut has, see Forms/FileIcons.h.
    Or, for a file or directory that opens like it was double-clicked itself:

        file: C:\Files\Notes.txt

    A path of "file", "application" or "directory" that starts with "\" is on the disk of the shortcut.

    Opening a file:

        uint uId;
        if(FileOpener::Open("C:\\Files\\Notes.txt", "C:\\Files", this, &uId)) ...
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Forms/Forms.h"
#include "FilePaths.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Shortcut {
public:
	Shortcut(void);
	~Shortcut(void);

	//False with the reason in sError when it can not be read, or names nothing to open.
	bool Load(const char *sPath, char *sError, uint uErrorSize);
	//Makes a shortcut in sDirectory that opens sTarget. sName gets the name of the new file, room for FILE_MAX_NAME. False with
	//	FileSystem::LastErrorText(). A shortcut to a shortcut is a copy of it.
	static bool Create(const char *sTarget, const char *sDirectory, char *sName);

	char sName[FILE_MAX_NAME];				//What is displayed, "" for the name of the file.
	char sFile[APPLICATION_MAX_PATH];		//The file or directory that it opens, or "":
	char sApplication[APPLICATION_MAX_PATH];	//A name found like the shell finds it, or a path.
	char *sArguments;						//Allocated.
	char sDirectory[APPLICATION_MAX_PATH];	//The current directory of the application, "" for that of who starts it.

private:
	Shortcut(const Shortcut &);
	Shortcut &operator=(const Shortcut &);

private:
	void *pReserved[4];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//They display a message on pOwner when they fail. sDirectory is the current directory for the application, NULL for the one of this process.
//	*pId is the process that was started.
namespace FileOpener {
	//An application starts, a shortcut does what it says, a directory opens in Explore, and any other file in the application for it.
	bool Open(const char *sPath, const char *sDirectory, Form *pOwner, uint *pId);
	//sApplication is a name or a path. A shortcut is a file too: that opens the shortcut itself.
	bool OpenWith(const char *sApplication, const char *sFile, const char *sDirectory, Form *pOwner, uint *pId);
	//Displays the directory of what the shortcut sPath opens in Explore, with that selected.
	bool OpenLocation(const char *sPath, Form *pOwner, uint *pId);
	//The complete path of what the shortcut sPath opens. False with a message. Room for APPLICATION_MAX_PATH.
	bool Target(const char *sPath, char *sTarget, Form *pOwner);
	//Starts an application, a name or a path, with these arguments in that directory. Displays a message if it did not start.
	bool StartWith(const char *sApplication, const char *sArguments, const char *sDirectory, Form *pOwner, uint *pId);
	//Runs a batch file, which Open() displays in an editor.
	bool RunBatchFile(const char *sPath, const char *sDirectory, Form *pOwner, uint *pId);

	//What every application of the desktop that starts another one should use: one with forms just starts. One without forms, or a batch file, gets a
	//	form of Cmd, where the user sees its text and can end it. With StartApplication() it has a console that nobody sees on the desktop. *pId is
	//	then the process of Cmd. Displays no message: returns a PROCESSRESULT, PROCESS_EXITED if it started.
	uint StartOnDesktop(const char *sPath, const char *sArguments, uint *pId, const char *sDirectory = NULL);
	//The same from a form, on a second thread: loading an application can take long, from a shared drive for example, and the forms go on being drawn
	//	meanwhile and can be used, with the working pointer until it has started. With the same one still starting, it returns PROCESS_EXITED and *pId is 0.
	//	With bAsItIs, it is started like with StartApplication(), also one without forms.
	uint StartAside(const char *sPath, const char *sArguments, uint *pId, const char *sDirectory = NULL, bool bAsItIs = false);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
