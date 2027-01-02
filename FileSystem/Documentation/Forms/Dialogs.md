# Dialogs

A dialog is a form that is displayed over another one, its owner. The owner takes no input until the dialog is closed.

| What | Header | For |
|---|---|---|
| [MessageBox](#messagebox) | `Forms/MessageBox.h` | A text with buttons |
| [InputBox](#inputbox) | `Forms/MessageBox.h` | A line of text |
| [OpenFileDialog](#openfiledialog-and-savefiledialog) | `Forms/FileDialog.h` | Choosing a file that exists |
| [DirectoryDialog](#directorydialog) | `Forms/FileDialog.h` | Choosing a directory |
| [SaveFileDialog](#openfiledialog-and-savefiledialog) | `Forms/FileDialog.h` | Choosing where to save a file |
| [FontDialog](#fontdialog) | `Forms/FontDialog.h` | Choosing a font |
| [Your own](#a-dialog-of-your-own) | `Forms/Form.h` | Anything else |
| `OpenWithDialog` | `Associations/OpenWith.h` | Choosing the application for a file, see [Associations](../Libraries/Associations.md) |

## Results

`Form::ShowDialog()` and `MessageBox::Show()` return how the dialog was closed:

| Result | Value | Meaning |
|---|---|---|
| `DIALOG_NONE` | 0 | Not a result: the button does not close the form |
| `DIALOG_OK` | 1 | OK |
| `DIALOG_CANCEL` | 2 | Cancel. Also when it was closed by its title bar, Alt+F4 or Escape |
| `DIALOG_YES` | 3 | Yes |
| `DIALOG_NO` | 4 | No |

## MessageBox

```cpp
if(MessageBox::Show(this, "Save the changes?", "Notes", MB_YESNOCANCEL, ICON_QUESTION) == DIALOG_YES)
{
	this->Save();
}
```

`static int MessageBox::Show(Form *pOwner, const char *sText, const char *sCaption = "", uint uButtons = MB_OK, uint uIcon = ICON_NONE)`

| Parameter | Meaning |
|---|---|
| `pOwner` | The form that waits. `NULL` puts the box in the middle of the screen |
| `sText` | The text. `\n` starts a new line, and long lines are wrapped |
| `sCaption` | The title |
| `uButtons` | Which buttons, see below |
| `uIcon` | `ICON_INFORMATION`, `ICON_WARNING`, `ICON_ERROR`, `ICON_QUESTION` or `ICON_NONE` |

| Buttons | Value | What it displays | Enter | Escape |
|---|---|---|---|---|
| `MB_OK` | 0 | OK | OK | OK |
| `MB_OKCANCEL` | 1 | OK, Cancel | OK | Cancel |
| `MB_YESNO` | 2 | Yes, No | Yes | No |
| `MB_YESNOCANCEL` | 3 | Yes, No, Cancel | Yes | Cancel |

`| MB_DEFBUTTON2` makes the second button the one that Enter clicks, for a question where that is the safe answer:
`MB_YESNO | MB_DEFBUTTON2` starts at No.

Y and N also click Yes and No. With `MB_OK` the result does not matter. With `MB_YESNO`, the button in the title bar gives
`DIALOG_CANCEL`: compare with `DIALOG_YES`, not with `DIALOG_NO`.

## InputBox

```cpp
char sName[64] = "New directory";
if(InputBox::Show(this, "New directory", "The name of the directory:", sName, sizeof(sName)))
{
	this->CreateDirectory(sName);
}
```

`static bool InputBox::Show(Form *pOwner, const char *sCaption, const char *sPrompt, char *sValue, uint uMaxSize)`

`sValue` is what the box starts with, all selected. If OK was clicked it returns `true` and `sValue` has what was typed, at most
`uMaxSize - 1` characters. Otherwise `sValue` stays as it was. The text can be empty.

## Recent files

The Task menu displays for each application the [files that it used last](../Guide/Desktop.md#recent-applications-and-files). The Open and Save forms,
files that are dropped on a form and [`FileOpener::OpenWith()`](../Libraries/FileTools.md#opening-files-and-shortcuts) record them, so an application
only calls `AddFile()` or `AddOwnFile()` when it opens files in another way.

```cpp
#include "Common/Forms/RecentItems.h"

RecentItems::AddOwnFile("C:\\Files\\Notes.txt");
```

| Function of `RecentItems` | What it does |
|---|---|
| `void AddFile(const char *sApplication, const char *sFile)` | Records a file of an application, a name or a path. Directories, applications and shortcuts are not recorded. The file does not have to be there yet |
| `void AddOwnFile(const char *sFile)` | The same for the application that calls it |
| `void AddApplication(const char *sPath)` | Records an application as the newest, by the complete path of its file. The taskbar does this |
| `void RemoveApplication(const char *sPath)` | Takes it out of the list |
| `void Clear(void)` | Forgets all applications and files |
| `uint Applications(RecentPath *pOut, uint uMax)` | The recent applications, the newest first. Returns how many |
| `uint Files(const char *sApplication, RecentPath *pOut, uint uMax)` | The recent files of an application, the newest first. Returns how many |
| `uint WithFiles(RecentPath *pOut, uint uMax)` | The names of the applications that have files, in `sPath`. Returns how many |
| `uint Limit(void)` | The applications that the Task menu displays. 0: the user has turned recording off, and nothing is recorded |
| `void NameOf(const char *sApplication, char *sOut)` | The name by which an application is known: `notepad` for `C:\Apps\Notepad\Notepad.bxe`. `sOut` has room for `FILE_MAX_NAME` |

| What | Value |
|---|---|
| `struct RecentPath` | `char sPath[APPLICATION_MAX_PATH]` |
| `RECENT_MAX_APPLICATIONS` | 20, the applications that are kept |
| `RECENT_MAX_FILES` | 10, the files of one application |
| `RECENT_DEFAULT` | 5, the applications that the Task menu displays |
| `RECENT_FILE` | `"Recent.yaml"`, in the directory of Desktop |
| `RECENT_SETTING` | `"taskMenuRecent"`, in `Settings.yaml` of Desktop |

## DirectoryDialog

```cpp
#include "Common/Forms/FileDialog.h"

DirectoryDialog Dialog;
Dialog.SetDirectory("C:\\Files");
if(Dialog.ShowDialog(this) == DIALOG_OK)
{
	this->Use(Dialog.FileName());		//The complete path of the directory.
}
```

It derives from `FileDialog`, like [the dialogs for files](#openfiledialog-and-savefiledialog), and only displays directories. A click chooses one, a
double click opens it, and *Select* without a choice takes the one that is displayed. A directory can also be typed. It has `SetDirectory()`,
`Directory()`, `FileName()`, `SetText()` and `TypeName()` (`"DirectoryDialog"`). The extensions and the file name mean nothing to it, and it records
no [recent file](#recent-files).

## OpenFileDialog and SaveFileDialog

The path at the top is a [PathBar](../Controls/PathBar.md): click a directory in it to go there, or click at its right, or press Ctrl+L, to type
one, with completion. It can be relative to the directory that is displayed. The path of a file goes to its directory and puts its name in
*File name*. Typed paths are not kept. *DirectoryDialog* has the same.

```cpp
OpenFileDialog Dialog;
Dialog.SetDirectory("C:\\Docs");
if(Dialog.ShowDialog(this) == DIALOG_OK)
{
	this->Load(Dialog.FileName());
}
```

```cpp
SaveFileDialog Dialog;
Dialog.SetFileName("Notes.txt");
if(Dialog.ShowDialog(this) == DIALOG_OK)
{
	this->SaveTo(Dialog.FileName());
}
```

`OpenFileDialog` can take several files at once, chosen with Ctrl and Shift like in a [ListBox](../Controls/ListBox.md), or Ctrl+A for all of
them. Directories are left out, and *File name* says how many there are.

```cpp
OpenFileDialog Dialog;
Dialog.SetMultiSelect(true);
if(Dialog.ShowDialog(this) == DIALOG_OK)
{
	for(int iFile = 0; iFile < Dialog.FileCount(); iFile++)
	{
		this->Add(Dialog.FileName(iFile));
	}
}
```

| Member | Of | Meaning |
|---|---|---|
| `void SetMultiSelect(bool bMulti);` | `OpenFileDialog` | More than one file can be chosen. Before `ShowDialog()` |
| `int FileCount(void);` | `FileDialog` | After `DIALOG_OK`: how many were chosen |
| `const char *FileName(int iFile);` | `FileDialog` | One of them, from 0. `""` for any other number |
| `const char *FileName(void);` | `FileDialog` | The path, the first one if there are several |

Both derive from `FileDialog`:

| Member | What it does |
|---|---|
| `void SetDirectory(const char *sDirectory)`<br>`const char *Directory()` | Where it starts. A relative path is from the current directory, which is also the default |
| `void SetFileName(const char *sName)` | The name it suggests |
| `void SetExtensions(const char *sExtensions)` | The ends of the names that the application knows, with `;` between them: `".bmp;.png"`. `"*"` also offers all files: `".txt;*"`. `NULL`, the default, is all files only |
| `void SetDefaultExtension(const char *sExtension)` | Like `".txt"`: a name that is typed without an extension gets it, and Save starts with that file type. `NULL`, the default, adds none |
| `const char *FileName()` | After `DIALOG_OK`: the complete path of the file |
| `void SetText(const char *sText)` | Another title |
| `const char *TypeName()` | `"FileDialog"`, for the form [as text](FormDescription.md) |

- *Open* only accepts a file that exists.
- *Save* asks before it replaces a file.
- The user can type a name, a complete path or a directory. A double click on a directory opens it, and Backspace goes up.
- *Desktop* goes to the directory of the desktop. It is disabled when there is none.
- A right click on the list has *New directory...* and *Delete*, which Del does too. Delete moves the file or directory, with
  everything in it, to the [Trash Bin](../API/Trash.md) without a question. It only asks when that is not possible, and then deletes for good.
- *File type* has all extensions together, each one of them, and *All files* if `"*"` is one of them. Only those files are displayed.
  In *Save*, choosing another type changes the extension of the name.
- A name without an extension gets the one of the chosen file type, or the default one. *Open* only does that when there is no file
  with the name as it was typed.
- The dialog remembers its directory, as long as the object exists.

## FontDialog

```cpp
FontDialog Dialog;
Dialog.SetFixedWidthOnly(true);
Dialog.SetSelectedFont(this->Editor.TextFont());
if(Dialog.ShowDialog(this) == DIALOG_OK)
{
	this->Editor.SetFont(Dialog.SelectedFont());
}
```

The [fonts](../Libraries/Fonts.md) of `System\Fonts`, their sizes, bold, and an example of how it looks. *System* is `NULL`: the font of all forms,
or the one of the BIOS if only fonts with a fixed width are displayed and that is none.
Name `Fonts` in the [project](../Guide/Building.md#the-project-of-an-application) if the application also uses the font itself, like `Font::Get()` or `pFont->Name()`.

| Member | What it does |
|---|---|
| `void SetFixedWidthOnly(bool bFixedOnly)` | Only displays the fonts with a fixed width, like a `TextEditor` needs. `false` by default |
| `void SetSelectedFont(const Font *pFont)` | What it starts with |
| `const Font *SelectedFont()` | The font that was chosen, after `DIALOG_OK` |
| `const char *TypeName()` | `"FontDialog"` |

It displays `FONTDIALOG_MAX_FONTS` (64) fonts at most.

## A dialog of your own

```cpp
#include "Common/Forms/Forms.h"

class PersonDialog : public Form {
public:
	PersonDialog(void)
	{
		this->SetText("Person");
		this->SetBorderStyle(FORMBORDER_FIXED);
		this->SetCanMinimize(false);
		this->SetCanMaximize(false);
		this->SetShowInTaskbar(false);
		this->SetClientSize(280, 96);

		this->NameLabel.SetText("Name:");
		this->NameLabel.SetLocation(16, 20);
		this->Name.SetBounds(70, 16, 194, 24);

		this->Ok.SetText("OK");
		this->Ok.SetLocation(80, 56);
		this->Ok.Click.Add(this, &PersonDialog::OnOk);		//Checks first, so no SetDialogResult() here.
		this->Cancel.SetText("Cancel");
		this->Cancel.SetLocation(176, 56);
		this->Cancel.SetDialogResult(DIALOG_CANCEL);		//Closes the form by itself.

		this->Add(&this->NameLabel);
		this->Add(&this->Name);
		this->Add(&this->Ok);
		this->Add(&this->Cancel);
		this->SetAcceptButton(&this->Ok);
		this->SetCancelButton(&this->Cancel);
	}

	const char *PersonName(void) { return this->Name.Text(); }

private:
	void OnOk(Component *pSender)
	{
		if(!*this->Name.Text())
		{
			MessageBox::Show(this, "Type a name first.", "Person", MB_OK, ICON_WARNING);
			this->Name.Focus();
			return;											//Stays open.
		}
		this->SetDialogResult(DIALOG_OK);					//Closes it.
	}

	Label NameLabel;
	TextBox Name;
	Button Ok;
	Button Cancel;
};

class PeopleForm : public Form {
public:
	PeopleForm(void)
	{
		this->SetText("People");
		this->SetClientSize(260, 220);
		this->People.SetBounds(12, 12, 236, 160);
		this->AddButton.SetText("&Add...");
		this->AddButton.SetLocation(160, 182);
		this->AddButton.Click.Add(this, &PeopleForm::OnAdd);
		this->Add(&this->People);
		this->Add(&this->AddButton);
	}

private:
	void OnAdd(Component *pSender)
	{
		PersonDialog Dialog;
		if(Dialog.ShowDialog(this) == DIALOG_OK)
		{
			this->People.Add(Dialog.PersonName());		//The controls still have their values.
		}
	}

	ListBox People;
	Button AddButton;
};

extern "C" int ApplicationMain(void)
{
	PeopleForm Main;
	return Application::Run(&Main);
}
```

- `ShowDialog()` returns when the dialog is closed. Other forms and timers keep working meanwhile.
- It is placed over its owner, inside the work area.
- The object stays, so its controls can be read afterwards, and it can be displayed again.

## Constants

Private ones, in the `.cpp` files:

| Constant | Where | Value | Meaning |
|---|---|---|---|
| `MARGIN` | `MessageBox.cpp` | 16 | Pixels around the text and the buttons |
| `WRAP_CHARS` | `MessageBox.cpp` | 60 | Longer lines are wrapped, at a space |
| `BUTTON_WIDTH`, `BUTTON_HEIGHT` | `MessageBox.cpp` | 88, 26 | The size of a button |
| `BUTTON_GAP` | `MessageBox.cpp` | 8 | Pixels between two buttons |
| `ICON_GAP` | `MessageBox.cpp` | 14 | Pixels between the icon and the text |
| `TAG_DIRECTORY`, `TAG_FILE` | `FileDialog.cpp` | | The tags of the items in the list |
| `FILEDIALOG_MAX_DISKS` | `FileDialog.h` | 26 | The most disks in the list, one for each letter |
| `FILEDIALOG_MAX_TYPES` | `FileDialog.h` | 16 | The most lines in *File type* |
| `FILEDIALOG_TYPE_SIZE` | `FileDialog.h` | 128 | The room for all extensions, with the `;` between them |
