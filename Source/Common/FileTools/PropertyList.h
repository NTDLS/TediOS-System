////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETOOLS_PROPERTYLIST_H_
#define _FILETOOLS_PROPERTYLIST_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What the forms with the properties of a disk and of files share: the list with names and values, and counting what is in a directory.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Forms/Forms.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class PropertyList : public ListView {
public:
	PropertyList(void);
	void Set(const char *sName, const char *sValue);	//Changes the row with this name, or adds it.
	void SetCount(const char *sName, ui64 uCount, const char *sEnd = "");
	void SetBytes(const char *sName, ui64 uBytes);

protected:
	//Room for new virtual functions, see Documentation\Kernel\Compatibility.md.
	virtual void ReservedPropertyList1(void);
	virtual void ReservedPropertyList2(void);

private:
	void *pReserved[4];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//While a thread counts, a form can read it. All 0 at the start.
struct FILECOUNT {
	volatile uint uStop;		//Not 0: it is not needed any more.
	volatile ui64 uFiles;
	volatile ui64 uDirectories;
	volatile ui64 uBytes;
	volatile bool bDone;		//For the one who counts.
	Mutex Lock;					//For the largest file:
	char sLargest[APPLICATION_MAX_PATH];
	ui64 uLargest;
};

void CountFiles(const char *sDirectory, FILECOUNT *pCount);	//Adds everything in it, also in its directories.
void CountText(char *sOut, uint uSize, ui64 uCount);		//"1,234,567"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
