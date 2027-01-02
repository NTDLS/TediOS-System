////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETYPES_FILETYPESFILE_CPP_
#define _FILETYPES_FILETYPESFILE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of FileTypesFile.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/sprintf.H"
#include "Common/Text/Text.h"

#include "FileTypesFile.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FILE_DIRECTORY	"System"
#define FILE_NAME	FILE_DIRECTORY "\\Associations.yaml"

static const char *const sSectionNames[FILETYPES_SECTIONS] = { "associations", "icons", "types" };
static const char *const sValueNames[FILETYPES_SECTIONS] = { "applications", "icon", "name" };

//One "- extensions: ..." with what follows it.
struct FileEntry {
	TextBuffer Comments;	//The empty lines and comments before it.
	TextBuffer Lines;	//As it is written. Empty for one that was changed: it is written from the values.
	ValueList Extensions;
	ValueList Values;
};

struct FileSection {
	FileSection(void) : ppEntries(NULL), uCount(0), uSize(0), iIndent(2), bPresent(false) { }

	bool Insert(uint uAt, FileEntry *pEntry);
	void Delete(uint uAt);
	void Clear(void);

	TextBuffer Preface;	//Everything before its entries: comments and the line with its name.
	FileEntry **ppEntries;
	uint uCount;
	uint uSize;
	int iIndent;		//Of the dashes.
	bool bPresent;		//The file has its line.
};

bool FileSection::Insert(uint uAt, FileEntry *pEntry)
{
	if(this->uCount == this->uSize)
	{
		const uint uNew = this->uSize ? this->uSize * 2 : 32;
		FileEntry **ppNew = (FileEntry **)realloc(this->ppEntries, uNew * sizeof(FileEntry *));
		if(!ppNew)
		{
			return false;
		}
		this->ppEntries = ppNew;
		this->uSize = uNew;
	}
	for(uint uMove = this->uCount; uMove > uAt; uMove--)
	{
		this->ppEntries[uMove] = this->ppEntries[uMove - 1];
	}
	this->ppEntries[uAt] = pEntry;
	this->uCount++;
	return true;
}

void FileSection::Delete(uint uAt)
{
	delete this->ppEntries[uAt];
	this->uCount--;
	for(uint uMove = uAt; uMove < this->uCount; uMove++)
	{
		this->ppEntries[uMove] = this->ppEntries[uMove + 1];
	}
}

void FileSection::Clear(void)
{
	while(this->uCount)
	{
		delete this->ppEntries[--this->uCount];
	}
	free(this->ppEntries);
	this->ppEntries = NULL;
	this->uSize = 0;
	this->iIndent = 2;
	this->bPresent = false;
	this->Preface.Clear();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
//ValueList and FileType:

ValueList::~ValueList(void)
{
	this->Clear();
	free(this->psValues);
}

void ValueList::Clear(void)
{
	while(this->uCount)
	{
		free(this->psValues[--this->uCount]);
	}
}

bool ValueList::Add(const char *sValue)
{
	if(this->uCount == this->uSize)
	{
		const uint uNew = this->uSize ? this->uSize * 2 : 8;
		char **psNew = (char **)realloc(this->psValues, uNew * sizeof(char *));
		if(!psNew)
		{
			return false;
		}
		this->psValues = psNew;
		this->uSize = uNew;
	}
	char *sCopy = DuplicateText(sValue);
	if(!sCopy)
	{
		return false;
	}
	this->psValues[this->uCount++] = sCopy;
	return true;
}

void ValueList::Remove(uint uIndex)
{
	if(uIndex >= this->uCount)
	{
		return;
	}
	free(this->psValues[uIndex]);
	this->uCount--;
	for(uint uMove = uIndex; uMove < this->uCount; uMove++)
	{
		this->psValues[uMove] = this->psValues[uMove + 1];
	}
}

void ValueList::Swap(uint uIndex, uint uOther)
{
	char *sValue = this->psValues[uIndex];
	this->psValues[uIndex] = this->psValues[uOther];
	this->psValues[uOther] = sValue;
}

bool ValueList::Copy(const ValueList *pFrom)
{
	this->Clear();
	for(uint uIndex = 0; uIndex < pFrom->Count(); uIndex++)
	{
		if(!this->Add(pFrom->Get(uIndex)))
		{
			return false;
		}
	}
	return true;
}

bool ValueList::IsSame(const ValueList *pOther) const
{
	if(this->uCount != pOther->uCount)
	{
		return false;
	}
	for(uint uIndex = 0; uIndex < this->uCount; uIndex++)
	{
		if(strcmp(this->psValues[uIndex], pOther->psValues[uIndex]) != 0)
		{
			return false;
		}
	}
	return true;
}

int ValueList::Find(const char *sValue) const
{
	for(uint uIndex = 0; uIndex < this->uCount; uIndex++)
	{
		const char *sOne = this->psValues[uIndex];
		if(strcmpi((sOne[0] == '.') ? sOne + 1 : sOne, sValue) == 0)
		{
			return (int)uIndex;
		}
	}
	return -1;
}

FileType::FileType(void)
{
	this->sName[0] = '\0';
	this->sSmall[0] = '\0';
	this->sLarge[0] = '\0';
}

bool FileType::Copy(const FileType *pFrom)
{
	strcpy(this->sName, pFrom->sName);
	strcpy(this->sSmall, pFrom->sSmall);
	strcpy(this->sLarge, pFrom->sLarge);
	return this->Applications.Copy(&pFrom->Applications);
}

bool FileType::IsEmpty(void) const
{
	return !this->sName[0] && !this->sSmall[0] && !this->sLarge[0] && !this->Applications.Count();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
//The lines of the file:

struct YAMLLINE {
	const char *pStart;
	const char *pText;	//After the spaces that indent it.
	const char *pEnd;	//Without the line break.
	const char *pNext;
	bool bBlank;		//Only spaces, or a comment.
};

static void ReadLine(const char *pStart, YAMLLINE *pOut)
{
	pOut->pStart = pStart;
	pOut->pText = pStart;
	while(*pOut->pText == ' ')
	{
		pOut->pText++;
	}
	pOut->pEnd = pOut->pText;
	while(*pOut->pEnd && *pOut->pEnd != '\r' && *pOut->pEnd != '\n')
	{
		pOut->pEnd++;
	}
	pOut->pNext = pOut->pEnd;
	pOut->pNext += (*pOut->pNext == '\r') ? 1 : 0;
	pOut->pNext += (*pOut->pNext == '\n') ? 1 : 0;
	pOut->bBlank = pOut->pText == pOut->pEnd || *pOut->pText == '#';
}

static bool IsDash(const YAMLLINE *pLine)
{
	return *pLine->pText == '-' && (pLine->pText + 1 == pLine->pEnd || pLine->pText[1] == ' ');
}

//Which section the line starts, FILETYPES_SECTIONS for none.
static uint SectionOf(const YAMLLINE *pLine)
{
	for(uint uSection = 0; uSection < FILETYPES_SECTIONS && pLine->pText == pLine->pStart; uSection++)
	{
		const uint uLength = strlen(sSectionNames[uSection]);
		if(strncmp(pLine->pText, sSectionNames[uSection], uLength) == 0 && pLine->pText[uLength] == ':')
		{
			return uSection;
		}
	}
	return FILETYPES_SECTIONS;
}

//Complete lines, also when the last one of the file has no line break.
static void AddLines(TextBuffer *pOut, const char *pStart, const char *pEnd, const char *sBreak)
{
	pOut->Add(pStart, pEnd - pStart);
	if(pEnd > pStart && pEnd[-1] != '\n')
	{
		pOut->Add(sBreak);
	}
}

//Gives the entries that start at pAt their text, and returns where the last one ends.
static const char *SplitEntries(FileSection *pSection, const char *pAt, const char *sBreak)
{
	YAMLLINE Line;
	const char *pBlank = pAt;	//The end of the last line that has something.
	const char *pEntry = NULL;
	const char *pComments = pAt;
	int iIndent = -1;
	uint uEntry = 0;
	bool bEnd = false;
	while(!bEnd)
	{
		bEnd = *pAt == '\0';
		bool bNew = false;
		if(!bEnd)
		{
			ReadLine(pAt, &Line);
			if(Line.bBlank)
			{
				pAt = Line.pNext;
				continue;
			}
			const int iLine = (int)(Line.pText - Line.pStart);
			iIndent = (iIndent < 0 && IsDash(&Line)) ? iLine : iIndent;
			bNew = iLine == iIndent && IsDash(&Line);
			bEnd = !bNew && (iIndent < 0 || iLine <= iIndent);
		}
		if((bNew || bEnd) && pEntry)
		{
			if(uEntry < pSection->uCount)
			{
				AddLines(&pSection->ppEntries[uEntry]->Comments, pComments, pEntry, sBreak);
				AddLines(&pSection->ppEntries[uEntry]->Lines, pEntry, pBlank, sBreak);
			}
			uEntry++;
			pEntry = NULL;
		}
		if(bNew)
		{
			pComments = pBlank;
			pEntry = pAt;
		}
		if(!bEnd)
		{
			pAt = Line.pNext;
			pBlank = pAt;
		}
	}
	pSection->iIndent = (iIndent < 0) ? 2 : iIndent;
	//Lists that are written in another way, like "types: [...]", are written anew.
	for(uint uOne = 0; uEntry != pSection->uCount && uOne < pSection->uCount; uOne++)
	{
		pSection->ppEntries[uOne]->Comments.Clear();
		pSection->ppEntries[uOne]->Lines.Clear();
	}
	return pBlank;
}

static bool ReadValues(const DataNode *pNode, ValueList *pOut)
{
	for(const DataNode *pValue = FileAssociations::FirstValue(pNode); pValue; pValue = FileAssociations::NextValue(pNode, pValue))
	{
		if(pValue->Text() && pValue->Text()[0] && !pOut->Add(pValue->Text()))
		{
			return false;
		}
	}
	return true;
}

bool FileTypesFile::Parse(const char *sText, char *sWhy)
{
	DataDocument Data;
	if(!Data.Parse(sText, strlen(sText), DATA_FORMAT_YAML))
	{
		snprintf(sWhy, FILETYPES_WHY_SIZE, "%s: %s, line %u.", this->sPath, Data.ErrorText(), Data.ErrorLine());
		return false;
	}
	for(uint uSection = 0; uSection < FILETYPES_SECTIONS; uSection++)
	{
		const DataNode *pList = Data.Find(sSectionNames[uSection]);
		if(pList && (pList->Kind() == DATA_OBJECT || pList->Text()))
		{
			snprintf(sWhy, FILETYPES_WHY_SIZE, "%s: %s is not a list.", this->sPath, sSectionNames[uSection]);
			return false;
		}
		for(const DataNode *pItem = pList ? pList->First() : NULL; pItem; pItem = pItem->Next())
		{
			FileEntry *pEntry = new FileEntry();
			if(!ReadValues(pItem->Child("extensions"), &pEntry->Extensions)
				|| !ReadValues(pItem->Child(sValueNames[uSection]), &pEntry->Values)
				|| !this->pSections[uSection].Insert(this->pSections[uSection].uCount, pEntry))
			{
				delete pEntry;
				snprintf(sWhy, FILETYPES_WHY_SIZE, "There is not enough memory.");
				return false;
			}
		}
	}

	this->sBreak = (strchr(sText, '\n') && !strchr(sText, '\r')) ? "\n" : "\r\n";
	const char *pDone = sText;	//What is divided already.
	const char *pAt = sText;
	while(*pAt)
	{
		YAMLLINE Line;
		ReadLine(pAt, &Line);
		const uint uSection = SectionOf(&Line);
		if(uSection == FILETYPES_SECTIONS || this->pSections[uSection].bPresent)
		{
			pAt = Line.pNext;
			continue;
		}
		FileSection *pSection = &this->pSections[uSection];
		pSection->bPresent = true;
		this->uOrder[this->uFound++] = uSection;

		const char *pValue = Line.pText + strlen(sSectionNames[uSection]) + 1;
		while(*pValue == ' ')
		{
			pValue++;
		}
		if(pValue < Line.pEnd && *pValue != '#')	//Like "types: []": entries can not follow that.
		{
			AddLines(&pSection->Preface, pDone, Line.pStart, this->sBreak);
			pSection->Preface.Add(sSectionNames[uSection]);
			pSection->Preface.Add(':');
			pSection->Preface.Add(this->sBreak);
		}
		else{
			AddLines(&pSection->Preface, pDone, Line.pNext, this->sBreak);
		}
		pDone = SplitEntries(pSection, Line.pNext, this->sBreak);
		pAt = pDone;
	}
	AddLines(&this->Tail, pDone, pDone + strlen(pDone), this->sBreak);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
//The file:

FileTypesFile::FileTypesFile(void)
{
	this->pSections = new FileSection[FILETYPES_SECTIONS];
	this->sPath[0] = '\0';
	this->uFound = 0;
	this->sBreak = "\r\n";
	this->uFileSize = 0;
	memset(&this->FileTime, 0, sizeof(this->FileTime));
}

FileTypesFile::~FileTypesFile(void)
{
	this->Clear();
	delete[] this->pSections;
}

void FileTypesFile::Clear(void)
{
	for(uint uSection = 0; uSection < FILETYPES_SECTIONS; uSection++)
	{
		this->pSections[uSection].Clear();
	}
	this->uFound = 0;
	this->Tail.Clear();
}

void FileTypesFile::Remember(void)
{
	SYSFILEINFO Info;
	if(FileSystem::GetFileInfo(this->sPath, &Info))
	{
		this->uFileSize = Info.uSize;
		this->FileTime = Info.Modified;
	}
}

bool FileTypesFile::Changed(void) const
{
	SYSFILEINFO Info;
	if(!FileSystem::GetFileInfo(this->sPath, &Info))
	{
		return false;	//Just now an editor may be replacing it.
	}
	return Info.uSize != this->uFileSize || memcmp(&Info.Modified, &this->FileTime, sizeof(SYSFILETIME)) != 0;
}

bool FileTypesFile::Load(char *sWhy)
{
	sWhy[0] = '\0';
	this->Clear();
	if(!FindSystemFile(FILE_NAME, this->sPath))
	{
		//There is none yet: it is made when something is saved.
		if(!FindSystemFile(FILE_DIRECTORY, this->sPath) || strlen(this->sPath) + sizeof(FILE_NAME) > sizeof(this->sPath))
		{
			this->sPath[0] = '\0';
			snprintf(sWhy, FILETYPES_WHY_SIZE, "There is no directory " FILE_DIRECTORY ".");
			return false;
		}
		strcat(this->sPath, FILE_NAME + sizeof(FILE_DIRECTORY) - 1);
		this->uFileSize = 0;
		return true;
	}
	this->Remember();

	File Input;
	if(!Input.Open(this->sPath, FILE_READ))
	{
		snprintf(sWhy, FILETYPES_WHY_SIZE, "%s: %s.", this->sPath, FileSystem::LastErrorText());
		return false;
	}
	const uint uSize = (uint)this->uFileSize;
	char *sText = (char *)malloc(uSize + 1);
	const bool bRead = sText && Input.Read(sText, uSize) == uSize;
	Input.Close();
	bool bRight = false;
	if(bRead)
	{
		sText[uSize] = '\0';
		bRight = this->Parse(sText, sWhy);
	}
	else{
		snprintf(sWhy, FILETYPES_WHY_SIZE, "%s could not be read.", this->sPath);
	}
	free(sText);
	if(!bRight)
	{
		this->Clear();
	}
	return bRight;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
//What an extension has:

//The entry that counts for this extension: the first one that has it and, but for an icon, also a value.
FileEntry *FileTypesFile::Find(uint uSection, const char *sExtension) const
{
	const FileSection *pSection = &this->pSections[uSection];
	for(uint uEntry = 0; uEntry < pSection->uCount; uEntry++)
	{
		FileEntry *pEntry = pSection->ppEntries[uEntry];
		if((pEntry->Values.Count() || uSection == FILETYPES_ICONS) && pEntry->Extensions.Find(sExtension) >= 0)
		{
			return pEntry;
		}
	}
	return NULL;
}

bool FileTypesFile::Has(const char *sExtension) const
{
	for(uint uSection = 0; uSection < FILETYPES_SECTIONS; uSection++)
	{
		if(this->Find(uSection, sExtension))
		{
			return true;
		}
	}
	return false;
}

bool FileTypesFile::Extensions(ValueList *pOut) const
{
	pOut->Clear();
	for(uint uSection = 0; uSection < FILETYPES_SECTIONS; uSection++)
	{
		const FileSection *pSection = &this->pSections[uSection];
		for(uint uEntry = 0; uEntry < pSection->uCount; uEntry++)
		{
			const ValueList *pList = &pSection->ppEntries[uEntry]->Extensions;
			for(uint uValue = 0; uValue < pList->Count(); uValue++)
			{
				char sExtension[FILETYPES_EXTENSION_SIZE];
				const char *sValue = pList->Get(uValue);
				CopyText(sExtension, sizeof(sExtension), (sValue[0] == '.') ? sValue + 1 : sValue);
				for(char *pChar = sExtension; *pChar; pChar++)
				{
					*pChar = (*pChar >= 'A' && *pChar <= 'Z') ? *pChar + 'a' - 'A' : *pChar;
				}
				if(sExtension[0] && this->Has(sExtension) && pOut->Find(sExtension) < 0 && !pOut->Add(sExtension))
				{
					return false;
				}
			}
		}
	}
	return true;
}

bool FileTypesFile::Get(const char *sExtension, FileType *pOut) const
{
	const FileEntry *pApplications = this->Find(FILETYPES_APPLICATIONS, sExtension);
	const FileEntry *pIcon = this->Find(FILETYPES_ICONS, sExtension);
	const FileEntry *pName = this->Find(FILETYPES_TYPES, sExtension);
	CopyText(pOut->sName, sizeof(pOut->sName), pName ? pName->Values.Get(0) : "");
	CopyText(pOut->sSmall, sizeof(pOut->sSmall), pIcon ? pIcon->Values.Get(0) : "");
	CopyText(pOut->sLarge, sizeof(pOut->sLarge), pIcon ? pIcon->Values.Get(1) : "");
	pOut->Applications.Clear();
	return !pApplications || pOut->Applications.Copy(&pApplications->Values);
}

//Puts the extension into an entry that has these values already, or else into one of its own, which stays where the old one was.
//	Without values it only leaves the list.
bool FileTypesFile::SetValues(uint uSection, const char *sExtension, const ValueList *pValues)
{
	FileSection *pSection = &this->pSections[uSection];
	FileEntry *pOld = this->Find(uSection, sExtension);
	if(pOld ? pOld->Values.IsSame(pValues) : !pValues->Count())
	{
		return true;
	}

	FileEntry *pTarget = NULL;
	for(uint uEntry = 0; uEntry < pSection->uCount && pValues->Count() && !pTarget; uEntry++)
	{
		FileEntry *pEntry = pSection->ppEntries[uEntry];
		if(pEntry->Values.IsSame(pValues))
		{
			pTarget = pEntry;
		}
	}
	//The old one is changed in place when it is for this extension alone, which keeps its comment.
	if(!pTarget && pValues->Count() && pOld && pOld->Extensions.Count() == 1)
	{
		if(!pOld->Values.Copy(pValues))
		{
			return false;
		}
		pOld->Lines.Clear();
		pTarget = pOld;
	}

	uint uAfter = pSection->uCount;	//Where a new entry goes.
	for(uint uEntry = 0; uEntry < pSection->uCount;)
	{
		FileEntry *pEntry = pSection->ppEntries[uEntry];
		const int iAt = (pEntry == pTarget) ? -1 : pEntry->Extensions.Find(sExtension);
		if(pEntry == pOld)
		{
			uAfter = uEntry + 1;
		}
		if(iAt < 0)
		{
			uEntry++;
			continue;
		}
		while(pEntry->Extensions.Find(sExtension) >= 0)
		{
			pEntry->Extensions.Remove(pEntry->Extensions.Find(sExtension));
		}
		pEntry->Lines.Clear();
		if(pEntry->Extensions.Count())
		{
			uEntry++;
			continue;
		}
		if(pEntry == pOld)
		{
			uAfter = uEntry;
		}
		pSection->Delete(uEntry);
	}

	if(!pValues->Count())
	{
		return true;
	}
	if(pTarget)
	{
		if(pTarget->Extensions.Find(sExtension) >= 0)
		{
			return true;
		}
		pTarget->Lines.Clear();
		return pTarget->Extensions.Add(sExtension);
	}
	FileEntry *pNew = new FileEntry();
	uAfter = (uAfter < pSection->uCount) ? uAfter : pSection->uCount;
	if(!pNew->Extensions.Add(sExtension) || !pNew->Values.Copy(pValues) || !pSection->Insert(uAfter, pNew))
	{
		delete pNew;
		return false;
	}
	if(uSection == FILETYPES_APPLICATIONS && uAfter)
	{
		pNew->Comments.Add(this->sBreak);	//An empty line between them.
	}
	return true;
}

bool FileTypesFile::Set(const char *sExtension, const FileType *pNew)
{
	ValueList Icons;
	ValueList Name;
	if((pNew->sSmall[0] && !Icons.Add(pNew->sSmall)) || (pNew->sLarge[0] && !Icons.Add(pNew->sLarge))
		|| (pNew->sName[0] && !Name.Add(pNew->sName)))
	{
		return false;
	}
	return this->SetValues(FILETYPES_APPLICATIONS, sExtension, &pNew->Applications)
		&& this->SetValues(FILETYPES_ICONS, sExtension, &Icons)
		&& this->SetValues(FILETYPES_TYPES, sExtension, &Name);
}

//Also the entries that do not count, so that nothing of the extension comes back.
bool FileTypesFile::Remove(const char *sExtension)
{
	for(uint uSection = 0; uSection < FILETYPES_SECTIONS; uSection++)
	{
		FileSection *pSection = &this->pSections[uSection];
		for(uint uEntry = 0; uEntry < pSection->uCount;)
		{
			FileEntry *pEntry = pSection->ppEntries[uEntry];
			bool bHad = false;
			while(pEntry->Extensions.Find(sExtension) >= 0)
			{
				pEntry->Extensions.Remove(pEntry->Extensions.Find(sExtension));
				bHad = true;
			}
			if(bHad)
			{
				pEntry->Lines.Clear();
				if(!pEntry->Extensions.Count())
				{
					pSection->Delete(uEntry);
					continue;
				}
			}
			uEntry++;
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
//Writing it:

//Without quotes when it reads as the same text then. bFlow: in "[a, b]", where more characters mean something.
static void AddScalar(TextBuffer *pOut, const char *sText, bool bFlow)
{
	const uint uLength = strlen(sText);
	bool bPlain = uLength && sText[0] != ' ' && sText[uLength - 1] != ' ' && !strchr("-?!&*%@`~|>\"'#{}[],:", sText[0])
		&& strcmpi(sText, "null") != 0;
	for(const char *pChar = sText; *pChar && bPlain; pChar++)
	{
		const char c = *pChar;
		bPlain = c != ':' && c != '#' && c != '\t' && !(bFlow && strchr(",[]{}", c));
	}
	if(bPlain)
	{
		pOut->Add(sText);
		return;
	}
	pOut->Add('\'');
	for(const char *pChar = sText; *pChar; pChar++)
	{
		pOut->Add(*pChar);
		if(*pChar == '\'')
		{
			pOut->Add('\'');	//A ' in the quotes is written twice.
		}
	}
	pOut->Add('\'');
}

static void AddList(TextBuffer *pOut, const ValueList *pList)
{
	pOut->Add('[');
	for(uint uIndex = 0; uIndex < pList->Count(); uIndex++)
	{
		pOut->Add(uIndex ? ", " : "");
		AddScalar(pOut, pList->Get(uIndex), true);
	}
	pOut->Add(']');
}

static void AddIndent(TextBuffer *pOut, int iSpaces)
{
	for(int iSpace = 0; iSpace < iSpaces; iSpace++)
	{
		pOut->Add(' ');
	}
}

void FileTypesFile::MakeText(TextBuffer *pOut) const
{
	//The lists of the file in its order, then those that it does not have yet.
	uint uOrder[FILETYPES_SECTIONS];
	uint uCount = 0;
	for(; uCount < this->uFound; uCount++)
	{
		uOrder[uCount] = this->uOrder[uCount];
	}
	for(uint uSection = 0; uSection < FILETYPES_SECTIONS; uSection++)
	{
		if(!this->pSections[uSection].bPresent)
		{
			uOrder[uCount++] = uSection;
		}
	}

	for(uint uPlace = 0; uPlace < uCount; uPlace++)
	{
		const uint uSection = uOrder[uPlace];
		const FileSection *pSection = &this->pSections[uSection];
		if(pSection->bPresent)
		{
			pOut->Add(pSection->Preface.Text());
		}
		else if(pSection->uCount)
		{
			pOut->Add(pOut->Length() ? this->sBreak : "");
			pOut->Add(sSectionNames[uSection]);
			pOut->Add(':');
			pOut->Add(this->sBreak);
		}
		for(uint uEntry = 0; uEntry < pSection->uCount; uEntry++)
		{
			const FileEntry *pEntry = pSection->ppEntries[uEntry];
			pOut->Add(pEntry->Comments.Text());
			if(pEntry->Lines.Length())
			{
				pOut->Add(pEntry->Lines.Text());
				continue;
			}
			AddIndent(pOut, pSection->iIndent);
			pOut->Add("- extensions: ");
			AddList(pOut, &pEntry->Extensions);
			pOut->Add(this->sBreak);
			AddIndent(pOut, pSection->iIndent + 2);
			pOut->Add(sValueNames[uSection]);
			pOut->Add(": ");
			if(uSection == FILETYPES_APPLICATIONS || pEntry->Values.Count() > 1)
			{
				AddList(pOut, &pEntry->Values);
			}
			else{
				AddScalar(pOut, pEntry->Values.Get(0), false);
			}
			pOut->Add(this->sBreak);
		}
	}
	pOut->Add(this->Tail.Text());
}

//To a temporary file first, so the old one stays when the disk is full.
bool FileTypesFile::Save(char *sWhy)
{
	TextBuffer Text;
	this->MakeText(&Text);

	char sTemporary[APPLICATION_MAX_PATH];
	File Output;
	if(!FileSystem::MakeTemporary(this->sPath, sTemporary) || !Output.Open(sTemporary, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE))
	{
		snprintf(sWhy, FILETYPES_WHY_SIZE, "%s: %s.", this->sPath, FileSystem::LastErrorText());
		return false;
	}
	const bool bWritten = Output.Write(Text.Text(), Text.Length()) == Text.Length();
	Output.Close();
	if(!bWritten || !FileSystem::Replace(sTemporary, this->sPath))
	{
		snprintf(sWhy, FILETYPES_WHY_SIZE, "%s: %s.", this->sPath, FileSystem::LastErrorText());
		FileSystem::DeleteFile(sTemporary);
		return false;
	}
	this->Remember();
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
