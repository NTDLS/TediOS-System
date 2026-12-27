# FileTools: what a user does with files

`Source/Common/FileTools`. The menu for files with its commands, dragging them, shortcuts, and the form with the properties of a disk. [Explore](../Guide/Applications.md#explore) and
[Desktop](../Guide/Desktop.md) share it. Name `Forms Imaging Text Associations FileTools` in the `Build.bat`.

| File | What it has |
|---|---|
| `FileCommands.h` | The menu, its shortcuts, drag and drop |
| `Shortcut.h` | `.lnk` files, and opening any file like a double click does |
| `DiskPropertiesForm.h` | How full a disk is, and what there is to know about it |
| `FilePropertiesForm.h` | The same for files and directories |
| `FileJob.h` | Work on files in a thread, with a form that displays how far it is |
| `FilePaths.h` | Parts of paths, and lists of them |
| `ViewSettings.h` | Whether the user wants to see hidden files, and the extensions of shortcuts |
| `TrashView.h` | The list with what is in the Trash Bin |

## The menu for files

A form or control that displays files is a `FileView`: it says what is selected, and is told what has changed.

```cpp
#include "Common/FileTools/FileCommands.h"

class FilesForm : public Form, private FileView {
public:
	FilesForm(void)
	{
		this->Files.SetView(this);
		this->Files.AddTo(&this->ItemMenu, FILECOMMANDS_ITEM, false);	//All commands. FILECOMMAND_COPY | FILECOMMAND_PASTE has two.
		this->List.SetContextMenu(&this->ItemMenu);

		this->List.SetAllowDropFiles(true);
		this->List.ItemDrag.Add(this, &FilesForm::OnItemDrag);
		this->List.DragOver.Add(this, &FilesForm::OnDragOver);
		this->List.DragDrop.Add(this, &FilesForm::OnDragDrop);
		this->Add(&this->List);
	}

private:
	virtual Form *OwnerForm(void) { return this; }
	virtual void SelectedFiles(PathList *pOut) { ... pOut->Add("C:\\Files\\Notes.txt"); }
	virtual void CurrentDirectory(char *sOut) { strcpy(sOut, "C:\\Files"); }
	virtual void OpenSelected(void) { ... }
	virtual void FilesChanged(const char *sSelect) { ... }		//Read the directory again.

	void OnItemDrag(Component *pSender) { this->Files.Drag(&this->List); }
	void OnDragOver(Component *pSender) { this->Files.DragOver(&this->List, "C:\\Files", "Files"); }
	void OnDragDrop(Component *pSender) { this->Files.Drop(&this->List, "C:\\Files"); }

	FileCommands Files;
	ContextMenu ItemMenu;
	ListBox List;
};
```

| Member of `FileCommands` | What it does |
|---|---|
| `AddTo(pMenu, uCommands, bShortcuts)` | Adds the `FILECOMMAND_*` to a menu, always in the same order. Commands that can not be used are gray when it opens. With `bShortcuts` the items have their keys, for a menu bar |
| `Run(uCommand)` | As if it was chosen |
| `Drag(pSource)` | For `ItemDrag`: the selected files, to any form |
| `DragOver(pTarget, sDirectory, sName)` | For `DragOver`: what a drop there does, and the text for it. `sName` is how the directory is displayed |
| `Drop(pTarget, sDirectory)` | For `DragDrop`: moves, with Ctrl copies, and with the right button a menu asks |

`FileMoved()`, `ShowStatus()`, `ProcessStarted()`, `CanArrange()` and `Arrange()` of `FileView` are optional, see the header. Questions like *Replace it?* all come before the work starts.

## The Trash Bin

`FILECOMMAND_DELETE` moves files to the [Trash Bin](../API/Trash.md), and only asks when they can not go there. `FILECOMMAND_DELETE_FOREVER` always asks. Dropping files on the
directory of the trash deletes them too. There are two more sets of commands:

| Set | For |
|---|---|
| `FILECOMMANDS_IN_TRASH` | What is in the trash: restore it, delete it for good, empty the trash. `SelectedFiles()` gives the paths that it has there |
| `FILECOMMANDS_TRASH` | The trash itself: its icon, or its directory |

```cpp
this->Trash.Load();					//A TrashView, which is a ListView.
this->Trash.SelectedFiles(&Paths);	//For FileView.
```

`TrashView::Check()` is for a timer: it reads the list again when another application has changed something.

## Opening files and shortcuts

```cpp
uint uId;
FileOpener::Open("C:\\Files\\Notes.txt", "C:\\Files", this, &uId);		//The second is the current directory of the application.
```

An application starts, a shortcut does what it says, a directory opens in Explore, and any other file in the application of
[Associations](Associations.md). A message says why it failed.

`Shortcut::Load()` reads a [`.lnk` file](../Guide/Desktop.md#shortcuts), and `Shortcut::Create()` makes one.

## What the user wants to see

`ViewSettings::ShowExtensions()` is the setting `showShortcutExtensions` of Desktop: `FilePaths::DisplayName()` gives the name of a file as it has to be displayed with it.
`ViewSettings::IsDisplayed(&Info)` is `false` for a hidden file, unless `showHiddenFiles` is on: then display it in gray, like with `ListView::SetRowDim()`.

## Work that takes long

`FileJob::Run()` calls a function in a thread, and returns when it is done. After 0.4 seconds a form displays how far it is, with a button to cancel it. Meanwhile the
other forms of the application go on. The function calls `Progress()`, and stops when that returns `false`. It must not use controls.

## Properties of a disk

```cpp
DiskPropertiesForm::Show(this, 'C');
```

## Properties of files

```cpp
PathList Paths;
Paths.Add("C:\\Files\\Notes.txt");
FilePropertiesForm::Show(this, &Paths);
```

The check box *Hidden* changes that attribute at once, and `Show()` is `true` then. With several paths, or a directory, a thread counts what is in them while the form is open. `FILECOMMAND_PROPERTIES` of the menu does this for what is selected.
