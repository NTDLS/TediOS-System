////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DESKTOP_APP_H_
#define _DESKTOP_APP_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Desktop: the desktop, with icons and a taskbar. The taskbar displays the forms of the applications that Desktop started,
        and those that they started, like from the command line of Cmd. The round button at its left, Task,
        opens a menu with the shortcuts of Menu, "Run..." to start an application by its name,
        "Preferences..." for the settings of the user, and "End Session" to exit, restart or shut down. CTRL+C does not end it.
        See Documentation/Guide/Desktop.md.

    Background  The whole screen above the taskbar, below every other form, with the icons of
                Contents: an IconView.
    IconView    The icons: a double click opens one, the right button displays the menu for files that Explore has too, and they can be
                dragged to another place of the grid, which is kept in Layout.yaml, or to and from other forms.
    Taskbar     The shortcuts of Taskbar are icons beside the clock.
                Always on top, and a click on it leaves the keys with the active form: a click on the button of a
                form activates it, minimizes it when it is active, and displays it again when it is minimized.
    VolumeButton  The loudspeaker beside the clock: a click opens VolumeForm, and the wheel changes the volume. See Volume.cpp.
    RunForm     Asks for the name of an application, and starts it.
    TaskMenuForm    The menu of the Task button, see TaskMenu.h.
    Session         Exits Desktop, or restarts or shuts down the system, after a question. See EndSession.cpp.
    PreferencesForm  The settings of the user, see PreferencesForm.h.
    SwitcherForm  Alt+Tab, see SwitcherForm.h. HotKeys.cpp has the other keys of the desktop, which work in every form.
    Shortcut.cpp  The files that Desktop displays, and its settings. Shortcuts (*.lnk) are in the FileTools library.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "RunFormDesign.h"
#include "TaskMenu.h"
#include "VolumeFormDesign.h"
#include "NetworkFormDesign.h"
#include "PowerFormDesign.h"
#include "NetworkPropertiesFormDesign.h"
#include "Common/Imaging/ApplicationIcon.h"
#include "Common/FileTools/FileCommands.h"
#include "Common/FileTools/Shortcut.h"
#include "PreferencesForm.h"
#include "SwitcherForm.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TASKBAR_HEIGHT		34
#define MAX_PROCESSES		32		//Started by Desktop and still running.
#define MAX_TASK_BUTTONS	32
#define MAX_FORMS			64		//That it looks at.
#define MAX_MENU_DEPTH		8		//Directories in directories of Menu.
#define MAX_SHORTCUTS		16		//Beside the clock.

#define EXPLORE			"Explore"

#define DESKTOP_CONTENTS	"Contents"
#define DESKTOP_MENU		"Menu"
#define DESKTOP_TASKBAR		"Taskbar"
#define DESKTOP_LAYOUT		"Layout.yaml"
#define DESKTOP_SETTINGS	"Settings.yaml"

class Taskbar;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  Shortcut.cpp
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ENTRY_SHORTCUT		0
#define ENTRY_DIRECTORY		1
#define ENTRY_APPLICATION	2	//A .bxe
#define ENTRY_FILE			3	//Anything else: System\Associations.yaml says what opens it.
#define ENTRY_TRASH			4	//The Trash Bin: it is not a file of Contents, but always on the desktop.

//A file or a directory of Contents, Menu or Taskbar, as Desktop displays it.
struct DesktopEntry {
	char sPath[APPLICATION_MAX_PATH];
	char sFile[FILE_MAX_NAME];		//The name of the file, which Layout.yaml uses.
	char sLabel[FILE_MAX_NAME];		//What is displayed.
	uint uKind;						//ENTRY_*
	char sProgram[FILE_MAX_NAME];	//The application that it starts, see RecentItems::NameOf(). "" for none.
	const Image *pIcon;				//NULL if there is none.
	bool bHidden;					//It is only displayed because the user wants to see hidden files.
	int iColumn;					//The place on the desktop, -1 when it has none yet.
	int iRow;
	bool bSelected;					//On the desktop.
	bool bBefore;					//It was selected when the button was pressed, for the box around icons.
};

namespace DesktopFiles {
	//A directory next to Desktop.bxe, like "C:\Apps\Desktop\Menu". sSub NULL for the one that they are all in.
	void Directory(const char *sSub, char *sOut);

	//The color of the desktop in Settings.yaml, COLOR_DESKTOP if there is none.
	uint Color(void);
	//Writes it there, like SaveResolution().
	bool SaveColor(uint uColor);
	//Its size in Settings.yaml. DESKTOP_WIDTH and DESKTOP_HEIGHT if there is none, or if it can not be read.
	void Resolution(uint *pWidth, uint *pHeight);
	//Writes it there. The rest of the file stays as it is. False with FileSystem::LastErrorText() when it failed.
	bool SaveResolution(uint uWidth, uint uHeight);

	//The volume in Settings.yaml. What it does not say stays as it is.
	void Volume(uint *pVolume, bool *pMuted);
	bool SaveVolume(uint uVolume, bool bMuted);

	//The files and directories in sDirectory, directories first, each in the order of its label. Icons of iIconSize pixels.
	//With bExtensions, the label of a shortcut is the whole name of its file. NULL and 0 when there are none. FreeEntries() frees them.
	DesktopEntry *ReadEntries(const char *sDirectory, int iIconSize, uint *pCount, bool bExtensions = false);
	void FreeEntries(DesktopEntry *pEntries);
	//One file or directory, anywhere, like those of ReadEntries(). False if it is not there.
	bool ReadEntry(const char *sPath, int iIconSize, DesktopEntry *pEntry);
	//Adds the Trash Bin at the end. NULL without memory, then nothing has changed.
	DesktopEntry *AddTrash(DesktopEntry *pEntries, uint *pCount);
	const Image *TrashIcon(bool bEmpty);
	//Changes when the files in a directory of Desktop change, and with bSubDirectories those in its directories. To see that
	//without reading all of them again.
	uint Signature(const char *sSub, bool bSubDirectories = false);

	//Opens it like FileOpener::Open(). An application that starts gets a button on the taskbar.
	bool Open(const DesktopEntry *pEntry, Form *pOwner, Taskbar *pTaskbar);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class RunForm : public RunFormDesign {
public:
	RunForm(Taskbar *pTaskbar);
	void Open(void);			//Empty, in the middle of the screen.

private:
	void OnOk(Component *pSender);
	void OnCancel(Component *pSender);

	Taskbar *pTaskbar;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Each asks first. See EndSession.cpp.
namespace Session {
	void Exit(void);		//Ends Desktop.
	void Restart(void);
	void ShutDown(void);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A button of the taskbar that is an icon without a frame: Task, and the shortcuts. With its text if there is no icon.
class IconButton : public Button {
public:
	IconButton(void);
	bool IsHeld(void) { return this->IsPressed(); }	//In the middle of a click.
	EventHandler Press;					//When the button of the mouse goes down. Click comes when it is released.
	EventHandler MenuWanted;			//Before the menu of the right button is displayed.
	void SetIcon(const Image *pIcon);	//It does not own the icon. Another size is made TASKBAR_ICON_SIZE.
	//That much of the button, at its left and below, can be clicked but looks like the taskbar. Its size includes it.
	void SetHitMargin(int iLeft, int iBottom);

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);
	virtual ContextMenu *ClickMenu(void);
	void PaintBack(Painter *pPainter);

private:
	const Image *pIcon;
	int iMarginLeft;
	int iMarginBottom;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Opens above the taskbar, and closes when another form is activated.
class VolumeForm : public VolumeFormDesign {
public:
	VolumeForm(void);
	void Open(int iRight, int iBottom);
	void Update(void);

	EventHandler Changed;		//The volume, by the user.

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual bool OnKeyDown(const KEYPRESS *pKey);

private:
	void OnLevel(Component *pSender);
	void OnMute(Component *pSender);
	void OnDeactivated(Component *pSender);
};

//The volume of the system. It is kept in Settings.yaml.
class VolumeButton : public IconButton {
public:
	VolumeButton(void);
	void Restore(void);
	bool Update(void);			//True if it has changed since the last time.
	void Check(void);			//Every second: another application can change it. Saves it when it has changed.
	void Save(void);

	EventHandler Changed;		//By the wheel.

protected:
	virtual bool OnMouseWheel(const MOUSEEVENT *pMouse);

private:
	const Image *StateIcon(void);	//Of the volume.

	uint uVolume;
	bool bMuted;
	uint uSavedVolume;
	bool bSavedMuted;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The battery and the brightness of a laptop. A click opens PowerForm, and the wheel changes the brightness. See Power.cpp.
class PowerForm : public PowerFormDesign {
public:
	PowerForm(void);
	void Open(int iRight, int iBottom);
	void Update(void);

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual bool OnKeyDown(const KEYPRESS *pKey);
	virtual void OnPowerChanged(void);

private:
	void OnBrightness(Component *pSender);
	void OnDeactivated(Component *pSender);
};

class PowerButton : public IconButton {
public:
	PowerButton(void);
	bool Update(void);			//True if it appeared or went away: the taskbar places the icons again.

	SYSPOWERINFO Info;

protected:
	virtual bool OnMouseWheel(const MOUSEEVENT *pMouse);

private:
	const Image *StateIcon(void);	//Of Info.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//What the network is doing, for its icon and popup.
struct NetworkState {
	void Read(void);

	SYSNETINFO Info;
	WIFISTATUS Status;
	bool bCard;			//There is one that is used.
	bool bAdapter;		//There is an adapter for Wi-Fi, used or not.
	bool bWireless;		//It is the one that is used.
	bool bConnected;
};

//The network beside the clock. A click opens NetworkForm.
class NetworkButton : public IconButton {
public:
	NetworkButton(void);
	void Check(void);			//Every second.

	NetworkState State;

private:
	int Bars(const NetworkState *pState);
	const Image *StateIcon(void);	//Of State.
};

//Opens above the taskbar, and closes when another form is activated.
class NetworkForm : public NetworkFormDesign {
public:
	NetworkForm(Taskbar *pTaskbar);
	void Open(int iRight, int iBottom);
	void Update(void);

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual bool OnKeyDown(const KEYPRESS *pKey);

private:
	void OnCopy(Component *pSender);
	void OnWireless(Component *pSender);
	void OnProperties(Component *pSender);
	void OnDeactivated(Component *pSender);

	Taskbar *pTaskbar;
	NetworkState State;
};

//DHCP or an own address, which System\Network.yaml keeps.
class NetworkPropertiesForm : public NetworkPropertiesFormDesign {
public:
	NetworkPropertiesForm(void);
	void Open(void);

private:
	void OnChoice(Component *pSender);
	void OnRenew(Component *pSender);
	void OnOk(Component *pSender);
	void OnCancel(Component *pSender);

	uint uThirdDns;		//Of the file, which the form does not show and keeps.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The button of one form on the taskbar.
class TaskButton : public Button {
public:
	TaskButton(void);
	void Update(const SYSFORMINFO *pInfo);
	int NeededWidth(void);	//For the whole title.

	uint uForm;
	uint uState;
	bool bActive;		//The form has the keys.
	EventHandler MenuWanted;	//Before the menu of the right button is displayed.

protected:
	virtual ContextMenu *ClickMenu(void);
	virtual void OnPaint(Painter *pPainter);

private:
	Image Icon;			//Of the form, empty if it has none.
	uint uIcon;			//See SYSFORMINFO.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Taskbar : public Form {
public:
	Taskbar(void);
	virtual ~Taskbar(void);

	void OpenPreferences(int iPage = -1);	//PREFERENCES_PAGE_*, -1 for the tab that it had.
	EventHandler SettingsSaved;		//By the form of the preferences: Settings.yaml may have changed.
	void ReadAgain(void);			//The shortcuts and the menu, also when their directories are the same.
	void OpenNetworkProperties(void);
	void OpenWireless(void);		//The application that joins networks.
	void Started(uint uProcessId);	//An application that Desktop started: its forms get buttons.

protected:
	virtual void OnPowerChanged(void);
	virtual void OnPaint(Painter *pPainter);
	virtual void OnDesktopChanged(uint uForm);
	virtual void OnSystemKey(const KEYPRESS *pKey);	//Alt+Tab, Print Screen, and the ones with the Windows key.
	virtual void OnScreenSize(void);
	virtual void OnFontChanged(void);

private:
	void Refresh(void);				//The buttons, from the forms on the desktop.
	void PlaceButtons(void);

	void SetButtonCount(uint uCount);
	bool IsStarted(uint uProcessId);
	void UpdateClock(void);
	void PlaceRight(void);			//The clock, and the loudspeaker and the shortcuts at its left.

	//The shortcuts of the directory Taskbar.
	void LoadShortcuts(void);
	void FreeShortcuts(void);
	void CheckShortcuts(void);		//Loads them again when the directory has changed.
	void OnShortcut(Component *pSender);

	//The menu of the Task button. Reading its files takes a while, so it is done before the menu is needed, and again when they
	//have changed.
	void OnCheckMenu(Component *pSender);
	void OnMenuChosen(Component *pSender);
	void OpenPath(const char *sPath);	//Like a double click on it.
	void PinToTaskbar(const char *sPath);	//A shortcut in the directory Taskbar.
	void RenamePin(const char *sPath, const char *sName);
	void OnTaskOver(Component *pSender);	//Files are dragged onto Task,
	void OnTaskDrop(Component *pSender);	//and are pinned there.

	//The menus of the right button. See TaskbarMenus.cpp.
	void MakeMenus(void);
	bool FindForm(SYSFORMINFO *pOut);		//The one of uMenuForm. False if it is gone.
	void OnBarPreferences(Component *pSender);
	void OnBarTaskManager(Component *pSender);
	void OnBarShowDesktop(Component *pSender);
	void OnBarOpenMenuDirectory(Component *pSender);
	void OnFormMenu(Component *pSender);
	void OnFormRestore(Component *pSender);
	void OnFormMinimize(Component *pSender);
	void OnFormMaximize(Component *pSender);
	void OnFormClose(Component *pSender);
	void OnFormToTaskbar(Component *pSender);
	void OnShortcutMenu(Component *pSender);
	void OnShortcutOpen(Component *pSender);
	void OnShortcutUnpin(Component *pSender);

	//The keys of the desktop, see HotKeys.cpp.
	void ToggleMenu(void);
	void StartNamed(const char *sName);		//An application, like Run... does.
	void OpenTaskManager(void);
	void Screenshot(bool bActiveForm);		//To the clipboard.
	void PlaceActive(uint uState);			//FORMSTATE_* for the form that has the keys, if it can have another size.
	void LowerActive(void);					//One that is maximized or docked gets its own size back, any other one is minimized.
	uint MinimizeAll(uint *pForms);			//How many, the highest one first. Room for MAX_FORMS.
	void ShowDesktop(void);					//Minimizes all, or displays those again.

	void OpenMenu(bool bSelectFirst);
	void OnTask(Component *pSender);
	void OnSettingsSaved(Component *pSender);
	void OnAbout(Component *pSender);
	void OnFormButton(Component *pSender);
	void OnTick(Component *pSender);
	void OnVolume(Component *pSender);
	void OnVolumeChanged(Component *pSender);
	void OnPower(Component *pSender);

	//The network, see Network.cpp.
	void OnNetwork(Component *pSender);
	void OnNetworkMenu(Component *pSender);
	void OnNetworkProperties(Component *pSender);
	void OnNetworkWireless(Component *pSender);
	void OnNetworkCopy(Component *pSender);
	void OnNetworkRenew(Component *pSender);

	IconButton Task;
	ContextMenu BarMenu;			//Of an empty place on the taskbar.
	ContextMenu TaskButtonMenu;		//Of Task.
	ContextMenu FormMenu;			//Of the button of a form, uMenuForm.
	MenuItem *pRestoreItem;
	MenuItem *pMinimizeItem;
	MenuItem *pMaximizeItem;
	uint uMenuForm;
	ContextMenu ShortcutMenu;		//Of a shortcut, the file sMenuShortcut.
	char sMenuShortcut[APPLICATION_MAX_PATH];
	TaskMenuForm TaskMenu;
	void RunCommand(const char *sText);		//A command line from the search of the Task menu.
	void RecordStarted(uint uProcessId);	//For the recent applications of the menu.
	uint uRecorded[MAX_PROCESSES];
	uint uRecordedCount;
	VolumeButton Speaker;
	VolumeForm Volume;
	PowerButton Battery;			//Only on a PC with a battery or a brightness that can be set.
	PowerForm PowerPopup;
	NetworkButton Net;
	NetworkForm NetworkPopup;
	NetworkPropertiesForm NetworkProperties;
	ContextMenu NetworkMenu;		//Of Net.
	MenuItem *pNetworkWireless;
	MenuItem *pNetworkCopy;
	MenuItem *pNetworkRenew;
	Label Clock;
	int iClockWidth;
	Timer Ticker;
	RunForm Run;
	PreferencesForm Prefs;
	SwitcherForm Switcher;
	uint uHidden[MAX_FORMS];				//What ShowDesktop() has minimized.
	uint uHiddenCount;

	TaskButton *pButtons[MAX_TASK_BUTTONS];
	uint uButtonCount;
	IconButton *pShortcuts[MAX_SHORTCUTS];	//Each has its entry as its Tag().
	uint uShortcutCount;
	DesktopEntry *pShortcutEntries;
	uint uShortcutEntries;
	uint uShortcutSignature;
	bool bOpening;							//One of them or of the menu, which can display a message: they have to stay.
	uint uProcesses[MAX_PROCESSES];
	uint uProcessCount;

	Timer MenuChecker;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The icons of the desktop, on a grid of cells. Drawn on the color of the desktop. Several can be selected: with Ctrl or Shift, or with a box that is
//	dragged around them, and then they are moved, copied or deleted together.
class IconView : public Control, private FileView {
public:
	IconView(Taskbar *pTaskbar);
	virtual ~IconView(void);

	//From Contents and Layout.yaml. An icon without a place gets one, which bSave writes to Layout.yaml.
	void Reload(bool bSave = true);

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);
	virtual void OnMouseMove(const MOUSEEVENT *pMouse);
	virtual void OnMouseUp(const MOUSEEVENT *pMouse);
	virtual void OnDoubleClick(void);
	virtual void OnDragOver(int iX, int iY);
	virtual void OnDragLeave(void);
	virtual ContextMenu *ClickMenu(void);
	virtual bool OnKeyDown(const KEYPRESS *pKey);

private:
	//For FileCommands:
	virtual Form *OwnerForm(void) { return this->FindForm(); }
	virtual void SelectedFiles(PathList *pOut);
	virtual void CurrentDirectory(char *sOut);
	virtual void OpenSelected(void);
	virtual void FileMoved(const char *sFrom, const char *sTo);
	virtual void FilesChanged(const char *sSelect);
	virtual void ProcessStarted(uint uId);
	virtual bool CanArrange(void) { return true; }
	virtual void Arrange(const char *const *sPaths, uint uCount);

	int Columns(void);
	int Rows(void);
	Rect CellRect(int iColumn, int iRow);
	int EntryAt(int iX, int iY);				//-1 if there is none.
	Rect EntryRect(const DesktopEntry *pEntry);	//The icon and its label.
	void SelectOnly(int iEntry);				//-1 for none.
	void SelectBetween(int iFrom, int iTo);		//All in the rectangle with these two in its corners.
	void SelectAll(void);
	uint SelectedCount(void);
	int EntryInCell(int iColumn, int iRow);		//-1 if the cell is free.
	int EntryOf(const char *sFile);				//-1 if there is none.
	int EntryOfPath(const char *sPath);
	void CheckTrash(void);						//Displays whether it is empty.
	bool IsOwnDrag(void);						//Icons of it are dragged, to any form.
	bool IsInGrid(int iColumn, int iRow);
	void DropCell(int iX, int iY, int *pColumn, int *pRow);	//Where something goes that is dropped there.
	bool DropDirectory(char *sOut);				//The directory that a drop goes into. False if it is the one of the desktop.
	void Place(void);							//Gives the entries without a place the first free cells.
	void LoadLayout(void);
	bool SaveLayout(void);
	void CheckSettings(void);					//Reads Settings.yaml if it has changed.
	void DrawEntry(Painter *pPainter, const DesktopEntry *pEntry, int iX, int iY, bool bSelected, uint uOpacity);
	void OnCheck(Component *pSender);
	void OnRefresh(Component *pSender);
	void OnIconDrag(Component *pSender);
	void OnIconOver(Component *pSender);
	void OnIconDrop(Component *pSender);
	void OnPreferences(Component *pSender);
	void OnSettingsSaved(Component *pSender);

	Taskbar *pTaskbar;
	DesktopEntry *pEntries;
	uint uCount;
	int iCurrent;			//The one that was clicked last, -1 for none.
	uint uSignature;
	uint uChanges;			//Of the disk when Contents was read, 0 if it does not tell.
	uint uTrashChanges;		//Of its disk when CheckTrash() looked.
	bool bTrashEmpty;
	ui64 uSettingsSize;		//Of Settings.yaml when it was read, 0 without the file.
	SYSFILETIME SettingsTime;
	Timer Checker;			//Looks for new files in Contents, and at Settings.yaml.
	ContextMenu Menu;		//Of the icons that are selected.
	ContextMenu EmptyMenu;	//Where there is no icon.
	ContextMenu TrashMenu;	//Of the Trash Bin.
	FileCommands Files;

	//Dragging, with the mouse in the control.
	bool bPressed;			//A button is down on it.
	bool bDropping;			//Something is dragged over it, here:
	int iDropX;
	int iDropY;
	int iGrabX;				//Where the icon was taken, in its cell.
	int iGrabY;
	int iGrabbed;			//That icon. The other selected ones move with it.
	bool bMovesGroup;		//Icons of the desktop were dropped on it, for Arrange().
	SelectionBox Box;
	bool bClickPending;		//A selected icon was pressed: when it is released only it is selected, if it was not dragged.
	bool bClickDeselects;	//Ctrl was down with it.
	int iPressedEntry;		//Of the last press, for the double click.
	int iNewColumn;			//Where new icons go, -1 for the first free cell.
	int iNewRow;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Background : public Form {
public:
	Background(Taskbar *pTaskbar);

	IconView View;

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual void OnResize(void);
	virtual void OnScreenSize(void);
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
