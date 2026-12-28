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
        the desktop. A right click has a menu to make a directory, and to move a file or directory to the Trash Bin (also Del).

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
#include "FileDialogDesign.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FILEDIALOG_MAX_DISKS	26
#define FILEDIALOG_MAX_TYPES	16		//Lines in "File type".
#define FILEDIALOG_TYPE_SIZE	128		//All extensions of one line, with ";" between them.

class FileDialog : public FileDialogDesign {
public:
	virtual const char *TypeName(void) { return "FileDialog"; }
	void SetDirectory(const char *sDirectory);	//Where it starts. A relative path is from the current directory.
	void SetFileName(const char *sName);	//The name it suggests, for Save.
	//The ends of the names that are displayed, like ".bxe" or ".bmp;.png;*". "*" is all files. NULL or "" for all files only.
	void SetExtensions(const char *sExtensions);
	void SetDefaultExtension(const char *sExtension);	//Like ".txt": a name that is typed without an extension gets it. NULL for none.
	const char *FileName(void) { return this->sResult; }	//After DIALOG_OK.
	const char *Directory(void) { return this->sDirectory; }

protected:
	FileDialog(bool bSave, bool bDirectories = false);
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
	char cDisks[FILEDIALOG_MAX_DISKS];
};

class OpenFileDialog : public FileDialog {
public:
	OpenFileDialog(void) : FileDialog(false) { }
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
