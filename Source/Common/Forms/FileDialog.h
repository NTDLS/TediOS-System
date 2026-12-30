////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_FILEDIALOG_H_
#define _FORMS_FILEDIALOG_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    OpenFileDialog and SaveFileDialog: choose a file, on any disk. ShowDialog() returns DIALOG_OK when one was chosen,
        then FileName() is its complete path:

            OpenFileDialog Dialog;
            Dialog.SetDirectory("C:\\Docs");
            if(Dialog.ShowDialog(this) == DIALOG_OK)
            {
                this->Load(Dialog.FileName());
            }

    Open only takes a file that exists. Save asks before it replaces one. A double click on a directory, or its name and
        Enter, opens it. The directory is the current directory of the application at first, and the button Desktop goes to that of
        the desktop. The path at the top is a PathBar: a directory in it can be clicked, and a click at its right, or Ctrl+L, types
        another one. A right click has a menu to make a directory, and to move a file or directory to the Trash Bin (also Del).

    Open can also take several files, chosen with Ctrl and Shift like in a ListBox, or Ctrl+A for all of them:

        Dialog.SetMultiSelect(true);
        if(Dialog.ShowDialog(this) == DIALOG_OK)
        {
            for(int iFile = 0; iFile < Dialog.FileCount(); iFile++)
            {
                this->Add(Dialog.FileName(iFile));
            }
        }

    The extensions that the application knows, and the one that a name without any gets:

        Dialog.SetExtensions(".txt;.md;*");     //"*": all files can be chosen too.
        Dialog.SetDefaultExtension(".txt");     //"Notes" is saved as "Notes.txt".

    The list "File type" has all of them together, each one of them, and "All files" if there is a "*".
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Form.h"
#include "Label.h"
#include "Button.h"
#include "TextBox.h"
#include "ListBox.h"
#include "ComboBox.h"
#include "Menu.h"
#include "PathBar.h"
#include "FileDialogDesign.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FILEDIALOG_MAX_DISKS	26
#define FILEDIALOG_MAX_TYPES	16		//Lines in "File type".
#define FILEDIALOG_TYPE_SIZE	128		//All extensions of one line, with ";" between them.

class FileDialog : public FileDialogDesign {
public:
	virtual const char *TypeName(void) { return "FileDialog"; }
	virtual ~FileDialog(void);
	void SetDirectory(const char *sDirectory);	//Where it starts. A relative path is from the current directory.
	void SetFileName(const char *sName);	//The name it suggests, for Save.
	//The ends of the names that are displayed, like ".bxe" or ".bmp;.png;*". "*" is all files. NULL or "" for all files only.
	void SetExtensions(const char *sExtensions);
	void SetDefaultExtension(const char *sExtension);	//Like ".txt": a name that is typed without an extension gets it. NULL for none.
	const char *FileName(void) { return this->sResult; }	//After DIALOG_OK. The first one, if there are several.
	int FileCount(void);					//After DIALOG_OK.
	const char *FileName(int iFile);		//From 0 to FileCount() - 1, "" for any other.
	const char *Directory(void) { return this->sDirectory; }

protected:
	FileDialog(bool bSave, bool bDirectories = false);
	void AllowSeveral(bool bSeveral) { this->Files.SetMultiSelect(bSeveral); }
	virtual bool OnKeyDown(const KEYPRESS *pKey);
	virtual void OnClosed(void);

private:
	void Load(const char *sDirectory);	//Displays what is in it.
	void LoadDisks(void);
	void Accept(void);
	void LoadTypes(void);	//The lines of "File type", from the extensions.
	void AddType(const char *sText, const char *sFilter);
	const char *Filter(void);	//The extensions of the chosen line, "" for all files.
	const char *AddedExtension(void);	//What a name without one gets, "" for nothing.
	bool Selected(char *sPath);		//The complete path of the selected item. False if none is.
	int MarkedFiles(void);			//The files that are selected, without the directories.
	bool AcceptMarked(void);		//Takes all of them. False if the name does not stand for them.
	void ForgetMany(void);
	void OnDisk(Component *pSender);
	void OnUp(Component *pSender);
	void OnSelected(Component *pSender);
	void OnActivated(Component *pSender);
	void OnOk(Component *pSender);
	void OnShown(Component *pSender);
	void OnDesktop(Component *pSender);
	void OnType(Component *pSender);
	void OnMenuOpening(Component *pSender);
	void OnNewDirectory(Component *pSender);
	void OnDelete(Component *pSender);
	void OnPathChosen(Component *pSender);
	void OnPathCancelled(Component *pSender);

	bool bSave;
	bool bDirectories;		//A directory is chosen, not a file.
	bool bLoading;
	bool bLoaded;			//Since it was displayed.
	char sExtensions[FILEDIALOG_TYPE_SIZE];
	char sDefault[FILE_MAX_NAME];
	char sFilters[FILEDIALOG_MAX_TYPES][FILEDIALOG_TYPE_SIZE];	//One for each line of "File type".
	int iFilters;
	ContextMenu Menu;
	MenuItem *pDelete;
	char sDirectory[APPLICATION_MAX_PATH];
	char sResult[APPLICATION_MAX_PATH];
	char *pMany;			//The paths of several files, APPLICATION_MAX_PATH each. NULL for one.
	int iMany;
	char sMarked[32];		//What "File name" says while several are selected, "" else.
	char cDisks[FILEDIALOG_MAX_DISKS];

protected:
	//Room for new virtual functions, see Documentation\Kernel\Compatibility.md.
	virtual void ReservedFileDialog1(void);
	virtual void ReservedFileDialog2(void);
	virtual void ReservedFileDialog3(void);
	virtual void ReservedFileDialog4(void);

private:
	void *pReserved[16];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

class OpenFileDialog : public FileDialog {
public:
	OpenFileDialog(void) : FileDialog(false) { }
	//More than one file can be chosen. Before ShowDialog().
	void SetMultiSelect(bool bMulti) { this->AllowSeveral(bMulti); }
};

class SaveFileDialog : public FileDialog {
public:
	SaveFileDialog(void) : FileDialog(true) { }
};

//Chooses a directory: FileName() is its complete path. With nothing selected it is the one that is displayed.
class DirectoryDialog : public FileDialog {
public:
	DirectoryDialog(void) : FileDialog(false, true) { }
	virtual const char *TypeName(void) { return "DirectoryDialog"; }
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
