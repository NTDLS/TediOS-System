////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _ASSOCIATIONS_OPENWITHDIALOG_H_
#define _ASSOCIATIONS_OPENWITHDIALOG_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    OpenWithDialog: the form "Open with". Applications include OpenWith.h, which includes this.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Forms/Forms.h"
#include "FileAssociations.h"
#include "OpenWithDialogDesign.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//What the form and OpenWithMenu both need. Only for the two.
namespace OpenWithNames {
	//"Paint" of "C:\\Apps\\Paint\\Paint.bxe". sOut must have room for FILE_MAX_NAME characters.
	void ShownName(const char *sApplication, char *sOut);
	char *CopyOf(const char *sText);	//From malloc(), NULL without memory.
}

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
#endif
