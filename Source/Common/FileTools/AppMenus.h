////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETOOLS_APPMENUS_H_
#define _FILETOOLS_APPMENUS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The items that applications have in the menus for files, from Apps\Explore\ContextMenu.yaml, see Documentation/Guide/ContextMenus.md.
        The file is read each time a menu opens. FileCommands puts the items into its menus, so Explore and the desktop have them.

    An application adds and removes its own:

            const AppMenuItem Items[] = { { "Edit with &Paint", APPMENU_FILE, "png, bmp", true, "{file}", NULL } };
            AppMenus::Register("Paint", Items, 1);
            AppMenus::Unregister("Paint");
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Forms/Forms.h"
#include "FilePaths.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//What an item is for.
#define APPMENU_FILE		0x0001
#define APPMENU_DIRECTORY	0x0002
#define APPMENU_EMPTY		0x0004	//An empty place in a directory, or on the desktop.

typedef struct _tag_App_Menu_Item {
	const char *sText;			//"&" marks its letter.
	uint uFor;					//APPMENU_*
	const char *sExtensions;	//Only files with one of these, like "zip, 7z". NULL for all.
	bool bSingle;				//Only when exactly one thing is selected.
	const char *sArguments;		//With {file}, {files} and {directory}. NULL for none.
	const char *sMenu;			//The submenu that it is in. NULL for none.
	bool bDrag;					//In the menu after a drag with the right button, not in that of a click.
} AppMenuItem;

namespace AppMenus {
	//Puts these items in the file, in place of the ones that the application had. sApplication is a name or a complete path. False if the file
	//	has a mistake or can not be written. It is written again without its comments.
	bool Register(const char *sApplication, const AppMenuItem *pItems, uint uCount);
	bool Unregister(const char *sApplication);	//Takes all items of the application out.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define APPMENU_MAX_ITEMS	32	//In one menu.

//The items in one menu. FileCommands has one for each of its menus that has them.
class ApplicationMenu : public Component {
public:
	ApplicationMenu(void);
	virtual ~ApplicationMenu(void);

	void AddTo(ContextMenu *pMenu);		//The items will be here: after what is in the menu now.
	ContextMenu *Menu(void) { return this->pMenu; }

	//Puts in the items that fit, in place of those of the last time. With no paths it is an empty place in sDirectory. With bDrag
	//	they are those for a drag with the right button: the paths were dragged, and sDirectory is where they were dropped.
	void Fill(const PathList *pSelected, const char *sDirectory, bool bDrag = false);

	void Empty(void);					//Takes the items out.

	//Starts what the item that was chosen says, with these paths. Only in the handler of Chosen. False if it did not start, after a message.
	bool Start(const PathList *pSelected, const char *sDirectory, Form *pOwner, uint *pId);

	EventHandler Chosen;

private:
	ApplicationMenu(const ApplicationMenu &);
	ApplicationMenu &operator=(const ApplicationMenu &);

	typedef struct _tag_Entry {
		char *sApplication;		//Complete path.
		char *sArguments;
	} ENTRY;

	void Keep(MenuItem *pItem);		//One of the menu itself, to take out the next time.
	void OnItem(Component *pSender);

	ContextMenu *pMenu;
	MenuItem *pPlace;				//Not visible, the items are in front of it.
	MenuItem *pAdded[APPMENU_MAX_ITEMS + 2];
	uint uAdded;
	ENTRY Entries[APPMENU_MAX_ITEMS];
	uint uEntries;
	const ENTRY *pChosen;
	bool bDrag;				//Of the last Fill().
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
