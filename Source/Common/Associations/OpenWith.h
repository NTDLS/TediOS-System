////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _ASSOCIATIONS_OPENWITH_H_
#define _ASSOCIATIONS_OPENWITH_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Opening files in the right application, for Desktop and Explore. A double click uses the application of System\Associations.yaml, and
        displays the form "Open with" when there is none:

            char sApplication[APPLICATION_MAX_PATH];
            if(OpenWithDialog::Find(this, "C:\\Notes.txt", sApplication))
            {
                StartApplication(sApplication, "\"C:\\Notes.txt\"", &uId);
            }
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Forms/Forms.h"
#include "FileAssociations.h"
#include "OpenWithDialogDesign.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The form "Open with": all apps of Associations.yaml, a button to look for another one, and a box to always use it.
class OpenWithDialog : public OpenWithDialogDesign {
public:
	//The application for a file: the one of Associations.yaml, or else the one that the user chooses. A complete path, sOut must have room
	//	for APPLICATION_MAX_PATH characters. False if the user cancels.
	static bool Find(Form *pOwner, const char *sFile, char *sOut);

	//Always displays the form. When the user wants to keep the choice, it is in Associations.yaml afterwards.
	static bool Ask(Form *pOwner, const char *sFile, char *sOut);

private:
	OpenWithDialog(const char *sFile, const DataDocument *pDocument, bool bCanKeep);
	virtual ~OpenWithDialog(void);

	static bool AskWith(Form *pOwner, const char *sFile, const DataDocument *pDocument, bool bCanKeep, char *sOut);

	int AddApp(const char *sName);		//Its index, also when it was there already. -1 if it does not exist.
	void AddApps(const DataNode *pApplications);
	const char *Selected(void) { return (const char *)this->Apps.ItemTag(this->Apps.SelectedIndex()); }	//NULL if there is none.
	void OnSelected(Component *pSender);
	void OnActivated(Component *pSender);
	void OnSearch(Component *pSender);

protected:
	//Room for new virtual functions, see Documentation\Kernel\Compatibility.md.
	virtual void ReservedOpenWithDialog1(void);
	virtual void ReservedOpenWithDialog2(void);

private:
	void *pReserved[4];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define OPENWITH_MAX_APPLICATIONS	16

//Two items of a menu: "Open with", a submenu with the applications for this kind of file, and "Open with...", which displays the form.
//
//		this->OpenWith.AddTo(&this->ItemMenu);
//		this->OpenWith.Chosen.Add(this, &MainForm::OnOpenWith);		//Start OpenWith.Program() with OpenWith.File().
//
//	In the Opening event of the menu, SetFile() says which file it is for.
class OpenWithMenu : public Component {
public:
	OpenWithMenu(void);
	virtual ~OpenWithMenu(void);

	void AddTo(ContextMenu *pMenu);
	void SetFile(Form *pOwner, const char *sFile);	//A complete path. NULL if there is none: the items are gray.
	const char *File(void) { return this->sFile; }
	const char *ApplicationPath(void) { return this->sApplication; }	//During Chosen: the complete path of the application.

	EventHandler Chosen;

private:
	void AddApplication(const char *sName);
	void FreeProcesses(void);
	void OnApplication(Component *pSender);
	void OnAsk(Component *pSender);

	Form *pOwner;
	ContextMenu *pApplications;
	MenuItem *pApplicationsItem;	//That opens it.
	MenuItem *pAskItem;
	char sFile[APPLICATION_MAX_PATH];
	char sApplication[APPLICATION_MAX_PATH];
	char *sPaths[OPENWITH_MAX_APPLICATIONS];	//Of the items, as their Tag().
	uint uCount;

protected:
	//Room for new virtual functions, see Documentation\Kernel\Compatibility.md.
	virtual void ReservedOpenWithMenu1(void);
	virtual void ReservedOpenWithMenu2(void);

private:
	void *pReserved[4];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
