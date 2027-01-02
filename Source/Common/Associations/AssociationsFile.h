////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _ASSOCIATIONS_ASSOCIATIONSFILE_H_
#define _ASSOCIATIONS_ASSOCIATIONSFILE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    AssociationsFile: System\Associations.yaml, seen by extension. Its three lists, "associations:", "icons:" and "types:", each group
        extensions; Get() puts together what one extension has in all of them, and Set() changes it. Save() keeps the comments and the
        entries that were not changed as they are written. All that changes the file does it with this, see Documentation/Libraries/Associations.md.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Types.H"
#include "../Application/API.h"
#include "../Text/TextBuffer.h"
#include "FileAssociations.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ASSOCIATIONS_EXTENSION_SIZE	64
#define ASSOCIATIONS_NAME_SIZE		128

#define ASSOCIATIONS_SECTIONS		3	//The lists of the file.

////////////////////////////////////////////////////////////////////////////////////////////////////////

//Texts in their order: the values of one "key: [a, b]".
class AssociationValues {
public:
	AssociationValues(void);
	~AssociationValues(void);

	uint Count(void) const { return this->uCount; }
	const char *Get(uint uIndex) const { return (uIndex < this->uCount) ? this->psValues[uIndex] : ""; }
	bool Add(const char *sValue);
	void Remove(uint uIndex);
	void Swap(uint uIndex, uint uOther);
	void Clear(void);
	bool Copy(const AssociationValues *pFrom);
	bool IsSame(const AssociationValues *pOther) const;	//The same texts in the same order.
	int Find(const char *sValue) const;		//Capitals do not matter, and neither does a dot in front. -1 if it is not there.

private:
	AssociationValues(const AssociationValues &);
	AssociationValues &operator=(const AssociationValues &);

	char **psValues;
	uint uCount;
	uint uSize;
	void *pReserved[2];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

//What one extension has.
class FileType {
public:
	FileType(void);
	bool Copy(const FileType *pFrom);
	bool IsEmpty(void) const;	//Nothing that the file could keep.

	char sName[ASSOCIATIONS_NAME_SIZE];		//"" for none.
	char sSmall[APPLICATION_MAX_PATH];		//The icons as they are written, "" for none.
	char sLarge[APPLICATION_MAX_PATH];
	AssociationValues Applications;	//The first one opens the file.

private:
	void *pReserved[4];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////

struct AssociationEntry;
struct AssociationSection;

class AssociationsFile {
public:
	AssociationsFile(void);
	~AssociationsFile(void);

	//False if the file has a mistake or can't be read, with the reason in sWhy. Nothing is in it then, and it is not to be saved.
	bool Load(char *sWhy);
	bool Save(char *sWhy);
	bool Changed(void) const;			//By another application, since it was loaded or saved.
	const char *Path(void) const { return this->sPath; }

	//All extensions that one of the lists names, in small letters, each once.
	bool Extensions(AssociationValues *pOut) const;
	bool Has(const char *sExtension) const;
	bool Get(const char *sExtension, FileType *pOut) const;
	bool Set(const char *sExtension, const FileType *pNew);		//False without memory.
	//Only the applications of the extension, its icon and type name stay.
	bool SetApplications(const char *sExtension, const AssociationValues *pApplications);
	//A setup puts its icon in front of the one that is there, and taking it out displays that one again. sLarge can be NULL or "".
	bool AddIcon(const char *sExtension, const char *sSmall, const char *sLarge);
	bool RemoveIcon(const char *sExtension, const char *sSmall);
	bool Remove(const char *sExtension);				//From all three lists.

private:
	AssociationsFile(const AssociationsFile &);
	AssociationsFile &operator=(const AssociationsFile &);

	void Clear(void);
	void Remember(void);
	bool Parse(const char *sText, char *sWhy);
	AssociationEntry *Find(uint uSection, const char *sExtension) const;
	bool SetValues(uint uSection, const char *sExtension, const AssociationValues *pValues);
	void MakeText(TextBuffer *pOut) const;

	AssociationSection *pSections;
	uint uOrder[ASSOCIATIONS_SECTIONS];	//As they are in the file.
	uint uFound;				//How many of uOrder are in the file.
	TextBuffer Tail;			//After the last entry.
	const char *sBreak;			//Of the lines.
	char sPath[APPLICATION_MAX_PATH];
	ui64 uFileSize;
	SYSFILETIME FileTime;
	void *pReserved[4];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
