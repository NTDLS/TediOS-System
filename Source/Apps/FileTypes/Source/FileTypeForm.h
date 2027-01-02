////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETYPES_FILETYPEFORM_H_
#define _FILETYPES_FILETYPEFORM_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    FileTypeForm: adds or changes what an extension has. With several extensions typed, all of them get the same.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "FileTypeFormDesign.h"
#include "Common/Associations/AssociationsFile.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////

class FileTypeForm : public FileTypeFormDesign {
public:
	//sExtension is NULL for a new one. The file is only changed by Apply().
	FileTypeForm(AssociationsFile *pTypes, const char *sExtension);

	bool Apply(void);				//After DIALOG_OK. False without memory.
	const char *FirstExtension(void) const { return this->Typed.Get(0); }

	//"Paint" of "C:\Apps\Paint\Paint.bxe". sOut must have room for FILE_MAX_NAME characters.
	static void ShownName(const char *sApplication, char *sOut);

private:
	void ListApps(int iSelect);
	void UpdateButtons(void);
	void ShowPicture(Picture *pPicture, TextBox *pBox, Image *pImage);
	bool Warn(const char *sText, Control *pFocus);	//Returns false.
	bool ReadExtensions(void);			//Into Typed. False after a message.
	bool ReadIcons(void);				//Into Type. False after a message.
	void FullPath(const char *sPath, char *sOut);	//A path that starts with "\" is on the disk of the file.
	bool Browse(TextBox *pBox);

	void OnAppSelected(Component *pSender);
	void OnAddApp(Component *pSender);
	void OnRemoveApp(Component *pSender);
	void OnUp(Component *pSender);
	void OnDown(Component *pSender);
	void OnIconChanged(Component *pSender);
	void OnBrowseSmall(Component *pSender);
	void OnBrowseLarge(Component *pSender);
	void OnOk(Component *pSender);

	AssociationsFile *pTypes;
	char sOld[ASSOCIATIONS_EXTENSION_SIZE];		//"" for a new one.
	FileType Type;
	AssociationValues Typed;				//The extensions.
	Image SmallImage;
	Image LargeImage;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
