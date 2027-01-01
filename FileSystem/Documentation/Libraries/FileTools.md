# FileTools: what a user does with files

`Source/Common/FileTools`. The menu for files with its commands, dragging them, shortcuts, and the form with the properties of a disk. [Explore](../Guide/Applications.md#explore) and
[Desktop](../Guide/Desktop.md) share it. Name `Forms Imaging Text Associations FileTools` in the [project](../Guide/Building.md#the-project-of-an-application).

| File | What it has |
|---|---|
| `FileCommands.h` | The menu, its shortcuts, drag and drop |
| `Shortcut.h` | `.lnk` files, and opening any file like a double click does |
| `DiskPropertiesForm.h` | How full a disk is, and what there is to know about it |
| `FilePropertiesForm.h` | The same for files and directories |
| `FileJob.h` | Work on files in a thread, with a form that displays how far it is |
| `FilePaths.h` | Parts of paths, and lists of them |
| `ViewSettings.h` | How the user wants files to be displayed and handled |
| `DesktopSettings.h` | The color and the size of the desktop, and opening *Preferences* |
| `Wallpaper.h` | [The picture on the desktop](#the-wallpaper) |
| `TaskMenuSettings.h` | What the user chose about the Task menu |
| `TaskSearch.h` | What the search of the Task menu knows |
| `TrashView.h` | The list with what is in the Trash Bin |
| `TaskPins.h` | What is pinned to the Task menu |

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
| `void AddTo(ContextMenu *pMenu, uint uCommands, bool bShortcuts)` | Adds the `FILECOMMAND_*` to a menu, always in the same order. Commands that can not be used are gray when it opens. With `bShortcuts` the items have their keys, for a menu bar |
| `void Run(uint uCommand)` | As if it was chosen |
| `void Drag(Control *pSource)` | For `ItemDrag`: the selected files, to any form |
| `void DragOver(Control *pTarget, const char *sDirectory, const char *sName)` | For `DragOver`: what a drop there does, and the text for it. `sName` is how the directory is displayed |
| `void Drop(Control *pTarget, const char *sDirectory)` | For `DragDrop`: moves, with Ctrl copies, and with the right button a menu asks |

| To override in a `FileView` | What it does |
|---|---|
| `Form *OwnerForm()` | The form for messages |
| `void SelectedFiles(PathList *pOut)` | Adds the complete paths of what is selected |
| `void CurrentDirectory(char *sOut)` | Where new and pasted files go. `sOut` has room for `APPLICATION_MAX_PATH` |
| `void OpenSelected()` | The user has chosen *Open* |
| `bool CanOpen(uint uSelected)` | Optional: is *Open* there for so many files? By itself, only for one |
| `void FilesChanged(const char *sSelect)` | Display them again. `sSelect` is the name of the new one in the directory, or `NULL` |
| `void FileMoved(const char *sFrom, const char *sTo)` | Optional: a file has another path now. `sTo` is `NULL` when it was deleted |
| `void ShowStatus(const char *sText)` | Optional: something was done, for a status bar |
| `void ProcessStarted(uint uId)` | Optional: a command has started an application |
| `bool ShowFile(const char *sPath)` | Optional: goes to a file or directory and selects it. By itself `false`: then Explore is started |
| `bool CanArrange()`<br>`void Arrange(const char *const *sPaths, uint uCount)` | Optional, for a view where each file has its place: the dragged files are in its directory already, and are dropped there |

`void FileCommands::SetView(FileView *pView)` says which one it is. `void Run(uint uCommand)` does a command, if it can be used now, and `uint Usable()` says which ones can,
for the buttons of a [tool bar](../Controls/ToolBar.md).

| Command | What it does |
|---|---|
| `FILECOMMAND_OPEN`, `FILECOMMAND_OPEN_WITH` | Opens it, or asks for the application first |
| `FILECOMMAND_RUN` | Runs a batch file, which `FILECOMMAND_OPEN` displays in an editor |
| `FILECOMMAND_OPEN_LOCATION` | For a shortcut: goes to what it opens, in the view or else in Explore. It is not in the menu for anything else |
| `FILECOMMAND_CUT`, `FILECOMMAND_COPY`, `FILECOMMAND_PASTE` | With the clipboard |
| `FILECOMMAND_COPY_NAME`, `FILECOMMAND_COPY_PATH` | Copies the name, or the complete path, as text |
| `FILECOMMAND_RENAME` | Asks for another name |
| `FILECOMMAND_PIN` | [Pins](#what-is-pinned-to-the-task-menu) all that is selected to the Task menu. When the first one is pinned it reads *Unpin from Task menu*, and unpins them |
| `FILECOMMAND_DELETE`, `FILECOMMAND_DELETE_FOREVER` | See [below](#the-trash-bin) |
| `FILECOMMAND_NEW_DIRECTORY` | Makes a directory |
| `FILECOMMAND_DISK_PROPERTIES`, `FILECOMMAND_PROPERTIES` | Of a disk. Of what is selected, or else of the directory |
| `FILECOMMAND_RESTORE`, `FILECOMMAND_EMPTY_TRASH` | See [below](#the-trash-bin) |
| `FILECOMMANDS_ITEM` | All for a file or a directory |
| `FILECOMMANDS_EMPTY` | All for an empty place between them |

One `FileCommands` can have `FILECOMMANDS_MAX_MENUS` (8) menus, with `FILECOMMANDS_MAX_ITEMS` (64) items in all.

Questions like *Replace it?* all come before the work starts.

## Items of applications

`Common\FileTools\AppMenus.h` has the items that [applications put into the menus](../Guide/ContextMenus.md). `FileCommands` displays them in
a menu that it was asked to with `FILECOMMAND_APPLICATIONS`, which is part of `FILECOMMANDS_ITEM` and `FILECOMMANDS_EMPTY`.

| Function | What it does |
|---|---|
| `bool AppMenus::Register(const char *sApplication, const AppMenuItem *pItems, uint uCount)` | Puts these items in `ContextMenu.yaml`, in place of the ones that the application had. False if the file has a mistake or can not be written |
| `bool AppMenus::Unregister(const char *sApplication)` | Takes all items of the application out |

Both write the file again, without comments that were added. An `AppMenuItem` has `sText`, `uFor` (`APPMENU_FILE`, `APPMENU_DIRECTORY`,
`APPMENU_EMPTY`), `sExtensions` (like `"zip, 7z"`, or `NULL`), `bSingle`, `sArguments` and `sMenu`, which can both be `NULL`, and `bDrag`: the item is in the menu after a right button drag.

```cpp
const AppMenuItem Items[] = { { "Edit with &Paint", APPMENU_FILE, "png, bmp", true, "{file}", NULL } };
AppMenus::Register("Paint", Items, 1);
```

`ApplicationMenu` is the part of one menu, for a menu without `FileCommands`:

| Member | What it does |
|---|---|
| `void AddTo(ContextMenu *pMenu)` | The items go after what is in the menu now |
| `ContextMenu *Menu(void)` | That menu |
| `void Fill(const PathList *pSelected, const char *sDirectory)` | In the `Opening` event of the menu: puts in the items that fit. With no paths it is an empty place in `sDirectory` |
| `void Empty(void)` | Takes them out |
| `EventHandler Chosen` | One was chosen |
| `bool Start(const PathList *pSelected, const char *sDirectory, Form *pOwner, uint *pId)` | In the handler of `Chosen`: starts what it says |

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

| Member | What it does |
|---|---|
| `bool Load()` | Reads what is in the trash. What was selected stays selected. `false` if it can not be read |
| `bool Check()` | Reads it again if something was added or taken away, and is `true` then |
| `void SelectedFiles(PathList *pOut)` | Adds the paths that the selected ones have in the trash |
| `const TRASHITEM *Item(int iRow)` | What is in a row, see [TRASHITEM](../API/Trash.md). `NULL` if there is no such row |

## Opening files and shortcuts

```cpp
uint uId;
FileOpener::Open("C:\\Files\\Notes.txt", "C:\\Files", this, &uId);		//The second is the current directory of the application.
```

An application starts, a shortcut does what it says, a directory opens in Explore, and any other file in the application of
[Associations](Associations.md). A message says why it failed.

`Shortcut::Load()` reads a [`.lnk` file](../Guide/Desktop.md#shortcuts), and `Shortcut::Create()` makes one.

| Function | What it does |
|---|---|
| `bool Open(const char *sPath, const char *sDirectory, Form *pOwner, uint *pId)` | Like a double click. `pId` gets the id of the process. `false` after displaying why not |
| `bool OpenWith(const char *sApplication, const char *sFile, const char *sDirectory, Form *pOwner, uint *pId)` | Opens a file with this application, a name or a path. A shortcut is a file too: this opens the shortcut itself. The file is recorded as a [recent file](../Forms/Dialogs.md#recent-files) |
| `bool StartWith(const char *sApplication, const char *sArguments, const char *sDirectory, Form *pOwner, uint *pId)` | Starts an application, a name or a path, with these arguments in that directory. A message if it did not start |
| `bool OpenLocation(const char *sPath, Form *pOwner, uint *pId)` | Starts Explore in the directory of what the shortcut `sPath` opens, with that selected |
| `bool Target(const char *sPath, char *sTarget, Form *pOwner)` | The complete path of what the shortcut opens, room for `APPLICATION_MAX_PATH`. `false` after displaying why not |
| `bool RunBatchFile(const char *sPath, const char *sDirectory, Form *pOwner, uint *pId)` | Runs a batch file, which `Open()` displays in an editor |
| `uint StartOnDesktop(const char *sPath, const char *sArguments, uint *pId, const char *sDirectory = NULL)` | For everything on the desktop that starts an application. One with forms just starts. One without forms, or a batch file, gets a form of [Cmd](../Guide/Applications.md#cmd), and `pId` the process of that. Displays no message: `PROCESS_EXITED` means that it started, see [Applications](../API/Applications.md) |
| `uint StartAside(const char *sPath, const char *sArguments, uint *pId, const char *sDirectory = NULL, bool bAsItIs = false)` | The same from a form, on a second thread: the forms go on being drawn and can be used while it loads, with the working pointer. Events are handled inside the call, so take a copy of what can change. A second start of the same one meanwhile does nothing: `PROCESS_EXITED` with `pId` 0. With `bAsItIs`, it starts like with `StartApplication()` |

| Member | What it does |
|---|---|
| `bool Load(const char *sPath, char *sError, uint uErrorSize)` | `false` with the reason in `sError` when it can not be read, or names nothing to open |
| `static bool Create(const char *sTarget, const char *sDirectory, char *sName)` | Makes a shortcut in `sDirectory` that opens `sTarget`. `sName` gets the name of the new file, room for `FILE_MAX_NAME`. `false` with `FileSystem::LastErrorText()`. A shortcut to a shortcut is a copy of it |
| `char sName[FILE_MAX_NAME]` | What is displayed, empty for the name of the file |
| `char sFile[APPLICATION_MAX_PATH]` | The file or directory that it opens, or empty |
| `char sApplication[APPLICATION_MAX_PATH]` | A name found like the shell finds it, or a path |
| `char *sArguments` | For the application |
| `char sDirectory[APPLICATION_MAX_PATH]` | Its current directory, empty for that of who starts it |

The icon of a shortcut is that of [FileIcons::Get()](../Forms/FileIcons.md), like for every other file.

`SHORTCUT_EXTENSION` is `.lnk`.

## What is pinned to the Task menu

```cpp
#include "Common/FileTools/TaskPins.h"

TaskPins::Pin("C:\\Files\\Notes.txt");		//Reads TaskMenu.yaml, adds it and writes it.

TaskPins *pPins = new TaskPins;			//For more than one change. It is large for the stack.
pPins->Load();
pPins->Move(2, 0);
pPins->Save();
delete pPins;
```

The list is `Apps\Explore\TaskMenu.yaml`, which the [Task menu](../Guide/Desktop.md#pinned-items) reads again when it changes. A `TaskPin` has `char sPath[APPLICATION_MAX_PATH]`,
the complete path, and `char sName[FILE_MAX_NAME]`, what is displayed instead of the name of the file, or empty.

| Member of `TaskPins` | What it does |
|---|---|
| `TaskPins()` | Empty |
| `void Load()` | Reads the list. It is empty if there is no file |
| `bool Save() const` | Writes it. `false` with `FileSystem::LastErrorText()` |
| `uint Count() const`<br>`const TaskPin *Get(uint uIndex) const` | How many, and one of them, from 0 |
| `int Find(const char *sPath) const` | Its index, or -1 |
| `bool Add(const char *sPath)` | At the end. `true` if it is pinned now, `false` if there is no room for more than `TASKPINS_MAX` (32) |
| `void Remove(uint uIndex)` | Takes one off |
| `void Move(uint uFrom, uint uTo)` | It is at `uTo` afterwards |
| `void Rename(uint uIndex, const char *sName)` | What is displayed, empty for the name of the file |
| `uint Signature() const` | Changes with what is pinned |
| `static bool IsPinned(const char *sPath)` | Reads the list to say so |
| `static bool Pin(const char *sPath)`<br>`static bool Unpin(const char *sPath)` | Reads the list, changes it and writes it. `false` if that could not be done |

`TASKPINS_FILE` is `TaskMenu.yaml`.

## Paths

| Function | What it does |
|---|---|
| `void Join(char *sOut, const char *sDirectory, const char *sName)` | A directory and a name. All results have room for `APPLICATION_MAX_PATH` characters |
| `const char *NameOf(const char *sPath)` | The last part, empty for `C:\` |
| `void ParentOf(const char *sPath, char *sOut)` | The directory that it is in, `C:\` for something in the root directory |
| `bool IsRoot(const char *sPath)` | It is like `C:\` |
| `bool IsInside(const char *sPath, const char *sDirectory)` | It is somewhere in the directory, or the directory itself |
| `bool HasExtension(const char *sName, const char *sExtension)` | The extension with its dot, like `.txt` |
| `bool IsShortcut(const char *sName)`<br>`bool IsApplication(const char *sName)` | By the extension |
| `bool Exists(const char *sPath)`<br>`bool IsDirectory(const char *sPath)` | It is there, and it is a directory |
| `bool GetDisk(const char *sPath, SYSDISKINFO *pOut)`<br>`bool IsReadOnly(const char *sPath)` | The disk of a path. The second is `true` when it can not be written, or is not there |
| `uint KnownExtension(const char *sName)` | The bytes at the end that are the extension of a known type, with the dot: `.lnk`, `.bxe`, and those of `System\Associations.yaml`. 0 for any other |
| `void DisplayName(const char *sName, char *sOut)` | The name of a file as it is displayed: without that extension, unless the user wants to see it |
| `void TypeText(const SYSFILEINFO *pInfo, char *sOut, uint uSize)` | `Directory`, `Shortcut` or `TXT file` |

| Member of `PathList`: some paths | What it does |
|---|---|
| `bool Add(const char *sPath)`<br>`bool AddAll(const char *const *sPaths, uint uCount)` | `false` without memory |
| `uint Count() const`<br>`const char *Get(uint uIndex) const` | How many, and one of them, from 0 |
| `const char *const *All() const` | All of them, like `FileSystem` and `Clipboard` take them |
| `void Clear()` | Makes it empty |
| `void Describe(char *sOut, uint uSize) const` | For a message: `Notes.txt`, or `3 items` |

## What the user wants to see

The tab *Files* of [Preferences](../Guide/Desktop.md#files). `FilePaths::DisplayName()` already follows the setting for extensions, and `FileCommands` asks before moving to the
Trash Bin when the user wants that. `ViewSettings::IsDisplayed(&Info)` is `false` for a hidden file, unless those are shown: then display it in gray, like with
`ListView::SetRowDim()`.

| Function | What it does |
|---|---|
| `bool Get(uint uSetting)`<br>`bool Set(uint uSetting, bool bValue)` | One of the settings below. `Set()` writes it to the file: `false` with `FileSystem::LastErrorText()` |
| `bool ShowExtensions(void)`<br>`bool ShowHidden(void)` | Are extensions of known types, and files with `FILEATTRIB_HIDDEN`, displayed? |
| `bool IsHidden(const SYSFILEINFO *pInfo)`<br>`bool IsDisplayed(const SYSFILEINFO *pInfo)` | One file: is it hidden, and is it displayed all the same? |
| `bool Check(void)` | For a timer: reads the settings again if the file has changed. `true` if one of them is another one now |
| `bool ClearTypedPaths(void)` | Forgets what was typed in the path bar of Explore |

| Setting | In `Settings.yaml` of Desktop | Without the line |
|---|---|---|
| `VIEW_HIDE_EXTENSIONS` | `hideExtensions` | `true` |
| `VIEW_SHOW_HIDDEN` | `showHiddenFiles` | `false` |
| `VIEW_SINGLE_CLICK` | `singleClick` | `false` |
| `VIEW_CONFIRM_TRASH` | `confirmTrash` | `false` |
| `VIEW_NEW_FORM` | `newFormPerDirectory` | `false` |
| `VIEW_START_IN_LAST` | `startInLastDirectory` | `false` |
| `VIEW_SHOW_TREE` | `showDirectoryTree` | `true` |
| `VIEW_SHOW_STATUS` | `showStatusBar` | `true` |
| `VIEW_REMEMBER_PATHS` | `rememberTypedPaths` | `true` |

Setting `VIEW_REMEMBER_PATHS` to `false` also deletes the typed paths.

`VIEW_SETTINGS` is how many there are. `TYPED_PATHS_FILE` is the file with the typed paths, in the directory of Explore.

## Settings of the desktop and Preferences

`DesktopSettings` is for Desktop and Preferences, and for any application with a *Preferences...* of its own:

```cpp
#include "Common/FileTools/DesktopSettings.h"

uint uId;
DesktopSettings::OpenPreferences(PREFERENCES_PAGE_FILES, &uId);
```

| Function | What it does |
|---|---|
| `uint Color(void)`<br>`bool SaveColor(uint uColor)` | The color of the desktop |
| `void Resolution(uint *pWidth, uint *pHeight)`<br>`bool SaveResolution(uint uWidth, uint uHeight)` | Its size |
| `bool Save(const char *sName, const char *sValue)` | One line of `Settings.yaml` of Desktop, the rest stays |
| `const char *PageName(int iPage)`<br>`int PageOf(const char *sName)` | The name of a tab of *Preferences*, and the tab with a name. `""` and -1 for none |
| `uint OpenPreferences(int iPage, uint *pId)` | Starts *Preferences* on a tab, -1 for any. One that runs comes to the front with that tab. `PROCESS_EXITED` if it started |

The tabs are `PREFERENCES_PAGE_APPEARANCE`, `PREFERENCES_PAGE_DISPLAY`, `PREFERENCES_PAGE_MOUSE`, `PREFERENCES_PAGE_CLOCK`, `PREFERENCES_PAGE_TASKMENU` and
`PREFERENCES_PAGE_FILES` and `PREFERENCES_PAGE_WALLPAPER`, `PREFERENCES_PAGES` of them. `PREFERENCES_REQUEST_FILE` is how the second start of *Preferences* tells the first one which tab.

`TaskMenuSettings` in `TaskMenuSettings.h` is what the tab *Task menu* chooses: `Load(void)`, `Save(void) const`, `static const char *Text(uint uCommand)` and its members, one
for each setting in [the Task menu](../Guide/Desktop.md). `TaskSearch.h` has what its search uses: `TaskScore()`, `IsCommandLine()`, `IsTypedPath()`, `TaskFolderPath()`,
`TaskHabits` and `TaskIndex`.

## The wallpaper

`Wallpaper.h` is what Desktop draws the [wallpaper](../Guide/Desktop.md#wallpaper) with, and the preview in *Preferences*:

```cpp
#include "Common/FileTools/Wallpaper.h"

WALLPAPER Chosen;
Wallpaper::Load(&Chosen);
Image Screen;
if(Wallpaper::Render(&Screen, iWidth, iHeight, &Chosen, uColor, iWidth))
{
	pPainter->DrawPixels(Rect(0, 0, iWidth, iHeight), Screen.Pixels(), iWidth, iHeight);
}
```

`WALLPAPER` has `char sPath[APPLICATION_MAX_PATH]` (`""` for none), `uint uMode` and `uint uOpacity` (1 to 100). The modes are `WALLPAPER_FILL`, `WALLPAPER_FIT`,
`WALLPAPER_STRETCH`, `WALLPAPER_CENTER`, `WALLPAPER_TILE` and `WALLPAPER_BOTTOMRIGHT`, `WALLPAPER_MODES` of them.

| Function | What it does |
|---|---|
| `void Load(WALLPAPER *pOut)`<br>`bool Save(const WALLPAPER *pWallpaper)` | From and to `Settings.yaml` of Desktop |
| `const char *ModeName(uint uMode)` | What the user reads, like `Bottom right`. `""` for a number that is none |
| `bool Render(Image *pOut, int iWidth, int iHeight, const WALLPAPER *pWallpaper, uint uColor, int iScreenWidth)` | The color with the wallpaper, as `0x00RRGGBB` for `Painter::DrawPixels()`. For a preview, `iScreenWidth` is the width of the real screen and `iWidth` is smaller. `false` without a wallpaper, or if it can not be read |
| `bool Render(Image *pOut, int iWidth, int iHeight, const Image *pPicture, uint uMode, uint uOpacity, uint uColor, int iScreenWidth)` | The same with a picture that is read already |

## Work that takes long

`FileJob::Run()` calls a function in a thread, and returns when it is done. After 0.4 seconds a form displays how far it is, with a button to cancel it. Meanwhile the
other forms of the application go on. The function calls `Progress()`, and stops when that returns `false`. It must not use controls.

The function is a `FILEWORK`: `void Work(FileJob *pJob, void *pArgument)`.

| Member | What it does |
|---|---|
| `static bool Run(Form *pOwner, const char *sCaption, FILEWORK pWork, void *pArgument, bool *pCanceled = NULL)` | Does the work, and displays its error. `false` if it failed or was canceled |
| `void SetWhat(const char *sWhat)` | For the work: what the form displays, like `Copying` |
| `bool Progress(const char *sName, ui64 uDone, ui64 uTotal)` | For the work: the file, and how much of all is done. `false` when the user canceled it |
| `bool Canceled()` | The user has canceled it |
| `void Fail(const char *sText)`<br>`void Fail(const FILEOPERATION *pOperation)` | For the work: why it failed. Only the first one counts. With a `FILEOPERATION` it is the error of that, and nothing if it was canceled |
| `static bool OnFile(FILEOPERATION *pOperation)` | For `OnProgress` of a [FILEOPERATION](../API/Files.md), with the job as `pUserData` |

## Properties of a disk

```cpp
DiskPropertiesForm::Show(this, 'C');
```

| Member | What it does |
|---|---|
| `static void Show(Form *pOwner, char cLetter)` | Returns when the user closes it |

Its circle is a control of its own, a `UsageChart`:

| Member | What it does |
|---|---|
| `void SetUsage(ui64 uUsed, ui64 uCapacity)` | How much is used, and how much there is |

## Properties of files

```cpp
PathList Paths;
Paths.Add("C:\\Files\\Notes.txt");
FilePropertiesForm::Show(this, &Paths);
```

| Member | What it does |
|---|---|
| `static bool Show(Form *pOwner, const PathList *pPaths)` | Returns when the user closes it. `true` if the user has changed something |

It has the tabs *General*, *Version* and *Attributes*. *Version* is only there for a file with a [version](../Guide/Resources.md#the-version), and has its link, which opens in the Browser. The check box *Hidden* of *Attributes* changes that attribute at once, and `Show()` is `true` then. With several paths, or a directory, a thread counts what is in them while the form is open. `FILECOMMAND_PROPERTIES` of the menu does this for what is selected.
