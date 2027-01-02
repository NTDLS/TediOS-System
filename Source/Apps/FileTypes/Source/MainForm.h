////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETYPES_MAINFORM_H_
#define _FILETYPES_MAINFORM_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    MainForm: the list of the extensions. Each change is written to the file at once.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "MainFormDesign.h"
#include "Common/Associations/AssociationsFile.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////

class MainForm : public MainFormDesign {
public:
	MainForm(void);

protected:
	virtual bool OnKeyDown(const KEYPRESS *pKey);

private:
	void Load(void);				//The file, and displays it.
	void Display(const char *sSelect);		//That extension is selected, NULL for the one that was.
	void Sort(void);
	void Save(const char *sSelect);			//When that fails, displays the file as it still is.
	void UpdateButtons(void);
	void Warn(const char *sText);
	const char *Selected(void);			//The extension, "" for none.
	void Change(const char *sExtension);		//Displays the form for it, NULL for a new one.

	void OnActivated(Component *pSender);
	void OnTick(Component *pSender);
	void OnSelected(Component *pSender);
	void OnSort(Component *pSender);
	void OnAdd(Component *pSender);
	void OnEdit(Component *pSender);
	void OnDelete(Component *pSender);

	AssociationsFile Types;
	AssociationValues Shown;				//The extensions in the order of the rows.
	bool bLoaded;					//False when the file has a mistake: it is not replaced then.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
