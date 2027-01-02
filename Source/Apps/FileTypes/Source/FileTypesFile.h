////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETYPES_FILETYPESFILE_H_
#define _FILETYPES_FILETYPESFILE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    FileTypesFile: System\Associations.yaml, seen by extension. Its three lists, "associations:", "icons:" and "types:", each group
        extensions; Get() puts together what one extension has in all of them, and Set() changes it. Unlike the writer of the library
        Associations, Save() keeps the comments and the entries that were not changed as they are written.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/Application/API.h"
#include "Common/Associations/FileAssociations.h"
#include "Common/Text/TextBuffer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FILETYPES_EXTENSION_SIZE	64
#define FILETYPES_NAME_SIZE		128
#define FILETYPES_WHY_SIZE		ASSOCIATIONS_WHY_SIZE

#define FILETYPES_APPLICATIONS		0	//The sections of the file.
#define FILETYPES_ICONS			1
#define FILETYPES_TYPES			2
#define FILETYPES_SECTIONS		3

////////////////////////////////////////////////////////////////////////////////////////////////////////

//Texts in their order: the values of one "key: [a, b]".
class ValueList {
public:
	ValueList(void) : psValues(NULL), uCount(0), uSize(0) { }
	~ValueList(void);

	uint Count(void) const { return this->uCount; }
	const char *Get(uint uIndex) const { return (uIndex < this->uCount) ? this->psValues[uIndex] : ""; }
	bool Add(const char *sValue);
	void Remove(uint uIndex);
	void Swap(uint uIndex, uint uOther);
	void Clear(void);
	bool Copy(const ValueList *pFrom);
	bool IsSame(const ValueList *pOther) const;	//The same texts in the same order.
	int Find(const char *sValue) const;		//Capitals do not matter, and neither does a dot in front. -1 if it is not there.

private:
	ValueList(const ValueList &);
	ValueList &operator=(const ValueList &);

	char **psValues;
	uint uCount;
	uint uSize;
};

//What one extension has.
class FileType {
public:
	FileType(void);
	bool Copy(const FileType *pFrom);
	bool IsEmpty(void) const;	//Nothing that the file could keep.

	char sName[FILETYPES_NAME_SIZE];		//"" for none.
	char sSmall[APPLICATION_MAX_PATH];		//The icons as they are written, "" for none.
	char sLarge[APPLICATION_MAX_PATH];
	ValueList Applications;				//The first one opens the file.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////

struct FileEntry;
struct FileSection;

class FileTypesFile {
public:
	FileTypesFile(void);
	~FileTypesFile(void);

	//False if the file has a mistake or can't be read, with the reason in sWhy. Nothing is in it then, and it is not to be saved.
	bool Load(char *sWhy);
	bool Save(char *sWhy);
	bool Changed(void) const;			//By another application, since it was loaded or saved.
	const char *Path(void) const { return this->sPath; }

	//All extensions that one of the lists names, in small letters, each once.
	bool Extensions(ValueList *pOut) const;
	bool Has(const char *sExtension) const;
	bool Get(const char *sExtension, FileType *pOut) const;
	bool Set(const char *sExtension, const FileType *pNew);		//False without memory.
	bool Remove(const char *sExtension);				//From all three lists.

private:
	FileTypesFile(const FileTypesFile &);
	FileTypesFile &operator=(const FileTypesFile &);

	void Clear(void);
	void Remember(void);
	bool Parse(const char *sText, char *sWhy);
	FileEntry *Find(uint uSection, const char *sExtension) const;
	bool SetValues(uint uSection, const char *sExtension, const ValueList *pValues);
	void MakeText(TextBuffer *pOut) const;

	FileSection *pSections;
	uint uOrder[FILETYPES_SECTIONS];	//As they are in the file.
	uint uFound;				//How many of uOrder are in the file.
	TextBuffer Tail;			//After the last entry.
	const char *sBreak;			//Of the lines.
	char sPath[APPLICATION_MAX_PATH];
	ui64 uFileSize;
	SYSFILETIME FileTime;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
