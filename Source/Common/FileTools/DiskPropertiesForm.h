////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETOOLS_DISKPROPERTIESFORM_H_
#define _FILETOOLS_DISKPROPERTIESFORM_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What there is to know about a disk: how full it is, its file system, what is on it, and the drive itself.

        DiskPropertiesForm::Show(this, 'C');

    Counting the files and looking at every block takes a while on a large disk, so a thread does that. The form displays how far it is, and can be
        closed meanwhile.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Forms/Forms.h"
#include "PropertyList.h"
#include "DiskPropertiesFormDesign.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

struct DISKFACTS;

class DiskPropertiesForm : public DiskPropertiesFormDesign {
public:
	static void Show(Form *pOwner, char cLetter);	//Returns when the user closes it.

private:
	DiskPropertiesForm(const SYSDISKINFO *pDisk);
	virtual ~DiskPropertiesForm(void);

	void AddDrive(void);							//What the drive says about itself.
	void Update(void);								//What the thread knows by now.
	void OnTimer(Component *pSender);
	void OnClose(Component *pSender);

	SYSDISKINFO Disk;
	DISKFACTS *pFacts;								//NULL when nothing is counted.

protected:
	//Room for new virtual functions, see Documentation\Kernel\Compatibility.md.
	virtual void ReservedDiskPropertiesForm1(void);
	virtual void ReservedDiskPropertiesForm2(void);

private:
	void *pReserved[4];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
