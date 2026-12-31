////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETOOLS_FILEPROPERTIESFORM_H_
#define _FILETOOLS_FILEPROPERTIESFORM_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What there is to know about a file or a directory, or about several together: the type, where it is, how large it is and when it was changed. For
        a shortcut also what it opens, and for something in the Trash Bin where it was. The check box Hidden changes FILEATTRIB_HIDDEN at once.

        FilePropertiesForm::Show(this, &Selected);

    A thread counts what is in the directories. The form displays how far it is, and can be closed meanwhile.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Forms/Forms.h"
#include "FilePaths.h"
#include "PropertyList.h"
#include "FilePropertiesFormDesign.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

struct FILEFACTS;

class FilePropertiesForm : public FilePropertiesFormDesign {
public:
	static bool Show(Form *pOwner, const PathList *pPaths);	//Returns when the user closes it. True if the user has changed something.

private:
	FilePropertiesForm(const PathList *pPaths);
	virtual ~FilePropertiesForm(void);

	void AddFile(const char *sPath, const SYSFILEINFO *pInfo);	//What is only known about one.
	void AddShortcut(const char *sPath);
	void Update(void);						//What the thread knows by now.
	void OnTimer(Component *pSender);
	void OnClose(Component *pSender);
	void OnHidden(Component *pSender);
	void OnTab(Component *pSender);			//Displays what the selected tab has.

	FILEFACTS *pFacts;						//NULL without memory.
	PathList Paths;
	bool bChanged;

protected:
	//Room for new virtual functions, see Documentation\Kernel\Compatibility.md.
	virtual void ReservedFilePropertiesForm1(void);
	virtual void ReservedFilePropertiesForm2(void);

private:
	void *pReserved[4];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
