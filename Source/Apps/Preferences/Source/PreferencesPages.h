////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PREFERENCES_PREFERENCESPAGES_H_
#define _PREFERENCES_PREFERENCESPAGES_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    PreferencesPage  What one tab displays. Load() fills it in, Check() says what is wrong, and Store() puts it in the Preferences.
    AppearancePage   The theme, the accent color, the color of the desktop, and the font.
    DisplayPage      The size of the screen. The old one comes back when nobody says to keep it.
    MousePage        The double click and the wheel.
    ClockPage        The formats of the time and the date, and the time zone.
    TaskMenuPage     The Task menu.
    WallpaperPage    The picture on the desktop, where it is and how strong, with a preview. See WallpaperPage.cpp.
    FilesPage        How Explore and the desktop display and handle files, see ViewSettings.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/FileTools/DesktopSettings.h"
#include "Common/FileTools/TaskMenuSettings.h"
#include "Common/FileTools/TaskPins.h"
#include "Common/FileTools/ViewSettings.h"
#include "Common/FileTools/Wallpaper.h"
#include "Common/STDLib.H"
#include "KeepFormDesign.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PREFERENCES_MAX_FILES	32		//Themes, and fonts.

//A ComboBox where each item has a value for the file.
class ChoiceBox : public ComboBox {
public:
	ChoiceBox(void);
	void AddChoice(const char *sText, const char *sValue) { this->Add(sText, (void *)sValue); }	//sValue is not copied.
	void Choose(const char *sValue);		//Adds an item for one that is not in the list: the user wrote it in the file.
	const char *Value(void);
	bool IsChanged(void) { return strcmp(this->Value(), this->sFirst) != 0; }	//Another one than Choose() said.

private:
	char sFirst[PREFERENCES_VALUE_SIZE];
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class PreferencesPage : public Panel {
public:
	PreferencesPage(void) { this->iNextRow = 0; }

	virtual void Load(Preferences *pPrefs) = 0;
	virtual const char *Check(void) { return NULL; }		//What the user has to change first, NULL if nothing.
	virtual void Store(Preferences *pPrefs) {}

protected:
	void AddLabel(Label *pLabel, const char *sText, int iX, int iY);
	void AddRow(Label *pLabel, const char *sText, Control *pControl, int iWidth);	//Below the last one, the label at the left.

	int iNextRow;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class AppearancePage : public PreferencesPage {
public:
	AppearancePage(void);
	virtual void Load(Preferences *pPrefs);
	virtual const char *Check(void);
	virtual void Store(Preferences *pPrefs);
	bool StoreDesktop(void);			//The color of the desktop. False with FileSystem::LastErrorText().

private:
	void OnAccent(Component *pSender);

	THEMEINFO Themes[PREFERENCES_MAX_FILES];
	FONTINFO Fonts[PREFERENCES_MAX_FILES];
	Label ThemeLabel;
	ChoiceBox ThemeBox;
	CheckBox OwnAccent;
	ColorPicker Accent;
	Label DesktopLabel;
	ColorPicker Desktop;
	uint uDesktopColor;					//As it is in the file.
	Label FontLabel;
	ChoiceBox FontBox;
	Label SizeLabel;
	ChoiceBox SizeBox;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//After a change of the size: ShowDialog() returns DIALOG_OK to keep it. Without a click in KEEP_SECONDS it is DIALOG_CANCEL.
class KeepForm : public KeepFormDesign {
public:
	KeepForm(void);
	int Ask(Form *pOwner);

private:
	void OnTick(Component *pSender);
	void ShowSeconds(void);

	uint uStarted;			//GetTickCount() of Ask().
};

class DisplayPage : public PreferencesPage {
public:
	DisplayPage(void);
	virtual void Load(Preferences *pPrefs);		//The sizes that the screen has now.
	bool Apply(Form *pOwner, char *sError, uint uErrorSize);	//Sets the size, and asks. False if that failed.

	EventHandler Activated;		//A double click on a size, or Enter.

private:
	void OnActivated(Component *pSender) { this->Activated.Raise(this); }

	Label Prompt;
	ListBox Sizes;				//The Tag() of an item is its size, see SIZE_TAG in Display.cpp.
	KeepForm Keep;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A place to try the double click.
class ClickTest : public Control {
public:
	ClickTest(ChoiceBox *pTime);

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);

private:
	ChoiceBox *pTime;			//The milliseconds that are chosen, also before they are saved.
	uint uLastClick;
	uint uDoubles;
};

class MousePage : public PreferencesPage {
public:
	MousePage(void);
	virtual void Load(Preferences *pPrefs);
	virtual const char *Check(void);
	virtual void Store(Preferences *pPrefs);

private:
	void OnBrowse(Component *pSender);
	void OnStandard(Component *pSender);

	Label ClickLabel;
	ChoiceBox ClickBox;
	Label WheelLabel;
	ChoiceBox WheelBox;
	Label TestLabel;
	ClickTest Test;
	Label PointerLabel;
	TextBox PointerBox;
	Label BrowseLabel;
	Button BrowseButton;
	Button StandardButton;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class ClockPage : public PreferencesPage {
public:
	ClockPage(void);
	virtual void Load(Preferences *pPrefs);
	virtual void Store(Preferences *pPrefs);

private:
	Label TimeLabel;
	ChoiceBox TimeBox;
	Label DateLabel;
	ChoiceBox DateBox;
	Label LongDateLabel;
	ChoiceBox LongDateBox;
	Label ZoneLabel;
	ChoiceBox ZoneBox;
	Label SummerLabel;
	ChoiceBox SummerBox;
	Label Hint;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The Task menu: what is pinned to it, and its options. See TaskMenuPage.cpp.
class TaskMenuPage : public PreferencesPage {
public:
	TaskMenuPage(void);
	virtual ~TaskMenuPage(void);
	virtual void Load(Preferences *pPrefs);
	virtual void Store(Preferences *pPrefs) { }	//It is not in Preferences.yaml.
	bool StoreDesktop(void);					//Writes them, what was changed here. False with FileSystem::LastErrorText().

private:
	void Fill(int iSelect);
	void Enable(void);
	void OnSelected(Component *pSender);
	void OnAdd(Component *pSender);
	void OnRemove(Component *pSender);
	void OnRename(Component *pSender);
	void OnUp(Component *pSender);
	void OnDown(Component *pSender);

	void LoadOptions(void);
	void ReadOptions(TaskMenuSettings *pOut);
	void OnPart(Component *pSender);			//Pinned items, or options.
	void OnClear(Component *pSender);
	void OnAddFolder(Component *pSender);
	void OnRemoveFolder(Component *pSender);
	void FillFolders(const char *sFolders);
	void ReadFolderList(char *sOut, uint uSize);	//With ";" between them.

	TaskPins *pPins;
	bool bChanged;
	TaskMenuSettings Loaded;
	TabStrip Parts;
	Label RecentLabel;
	ChoiceBox RecentBox;
	Button ClearButton;
	Label IconsLabel;
	ChoiceBox IconsBox;
	Label ShutdownLabel;
	ChoiceBox ShutdownBox;
	CheckBox MarkNew;
	Label PlacesLabel;
	CheckBox Places[TASKMENU_PLACES];
	Label SearchLabel;
	CheckBox SearchAll;
	CheckBox SearchRecent;
	CheckBox SearchPlaces;
	CheckBox SearchMore;
	Label FoldersLabel;
	ListBox Folders;
	Button AddFolderButton;
	Button RemoveFolderButton;
	Label Title;
	ListBox List;
	Button AddButton;
	Button RemoveButton;
	Button RenameButton;
	Button UpButton;
	Button DownButton;
	Label Hint;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The desktop as it would look, small.
class WallpaperPreview : public Control {
public:
	WallpaperPreview(void);
	void SetWallpaper(const WALLPAPER *pWallpaper, uint uColor);	//Reads the picture when it is another one.
	bool IsReadable(void) { return !this->Picture.IsEmpty(); }

protected:
	virtual void OnPaint(Painter *pPainter);

private:
	Image Picture;						//The file, as it is.
	Image Screen;						//The small desktop.
	char sLoaded[APPLICATION_MAX_PATH];
	uint uColor;
};

class WallpaperPage : public PreferencesPage {
public:
	WallpaperPage(void);
	virtual void Load(Preferences *pPrefs);
	virtual const char *Check(void);
	virtual void Store(Preferences *pPrefs) { }	//It is not in Preferences.yaml.
	bool StoreDesktop(void);					//Writes what was changed here. False with FileSystem::LastErrorText().

private:
	void Read(WALLPAPER *pOut);			//What the controls say.
	void OnChanged(Component *pSender);
	void OnBrowse(Component *pSender);
	void OnNone(Component *pSender);

	Label PictureLabel;
	TextBox PathBox;
	Button BrowseButton;
	Button NoneButton;
	Label ModeLabel;
	ChoiceBox ModeBox;
	Label OpacityLabel;
	ChoiceBox OpacityBox;
	WallpaperPreview Preview;
	Label Hint;
	WALLPAPER Loaded;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////

//The check boxes are those of VIEW_* in ViewSettings.h. See FilesPage.cpp.
class FilesPage : public PreferencesPage {
public:
	FilesPage(void);
	virtual void Load(Preferences *pPrefs);
	virtual void Store(Preferences *pPrefs) { }	//It is not in Preferences.yaml.
	bool StoreDesktop(void);					//Writes what was changed here. False with FileSystem::LastErrorText().

private:
	void OnClear(Component *pSender);

	Label FilesLabel;
	Label ExploreLabel;
	CheckBox Boxes[VIEW_SETTINGS];				//By their VIEW_* number.
	bool bLoaded[VIEW_SETTINGS];
	Button ClearButton;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
