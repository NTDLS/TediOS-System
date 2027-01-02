////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _ASSOCIATIONS_ASSOCIATIONSFILE_CPP_
#define _ASSOCIATIONS_ASSOCIATIONSFILE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of AssociationsFile.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"
#include "../Text/Text.h"
#include "AssociationsFile.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FILE_DIRECTORY	"System"
#define FILE_NAME	FILE_DIRECTORY "\\Associations.yaml"

#define SECTION_APPLICATIONS	0	//The order of sSectionNames.
#define SECTION_ICONS		1
#define SECTION_TYPES		2

//Of a file that is made.
static const char sHeader[] =
	"# Which applications open which files, for Desktop and Explore. It is read each time a file is opened, so a change works at once.\r\n"
	"# The first application opens the file, all of them are in the menu \"Open with\". See Documentation/Libraries/Associations.md.\r\n"
	"\r\n";

static const char *const sSectionNames[ASSOCIATIONS_SECTIONS] = { "associations", "icons", "types" };
static const char *const sValueNames[ASSOCIATIONS_SECTIONS] = { "applications", "icon", "name" };

//One "- extensions: ..." with what follows it.
struct AssociationEntry {
	TextBuffer Comments;	//The empty lines and comments before it.
	TextBuffer Lines;	//As it is written. Empty for one that was changed: it is written from the values.
	AssociationValues Extensions;
	AssociationValues Values;
};

struct AssociationSection {
	AssociationSection(void) : ppEntries(NULL), uCount(0), uSize(0), iIndent(2), bPresent(false) { }

	bool Insert(uint uAt, AssociationEntry *pEntry);
	void Delete(uint uAt);
	void Clear(void);

	TextBuffer Preface;	//Everything before its entries: comments and the line with its name.
	AssociationEntry **ppEntries;
	uint uCount;
	uint uSize;
	int iIndent;		//Of the dashes.
	bool bPresent;		//The file has its line.
};

bool AssociationSection::Insert(uint uAt, AssociationEntry *pEntry)
{
	if(this->uCount == this->uSize)
	{
		const uint uNew = this->uSize ? this->uSize * 2 : 32;
		AssociationEntry **ppNew = (AssociationEntry **)realloc(this->ppEntries, uNew * sizeof(AssociationEntry *));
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

void AssociationSection::Delete(uint uAt)
{
	delete this->ppEntries[uAt];
	this->uCount--;
	for(uint uMove = uAt; uMove < this->uCount; uMove++)
	{
		this->ppEntries[uMove] = this->ppEntries[uMove + 1];
	}
}

void AssociationSection::Clear(void)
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
//AssociationValues and FileType:

AssociationValues::AssociationValues(void) : psValues(NULL), uCount(0), uSize(0)
{
}

AssociationValues::~AssociationValues(void)
{
	this->Clear();
	free(this->psValues);
}

void AssociationValues::Clear(void)
{
	while(this->uCount)
	{
		free(this->psValues[--this->uCount]);
	}
}

bool AssociationValues::Add(const char *sValue)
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

void AssociationValues::Remove(uint uIndex)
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

void AssociationValues::Swap(uint uIndex, uint uOther)
{
	char *sValue = this->psValues[uIndex];
	this->psValues[uIndex] = this->psValues[uOther];
	this->psValues[uOther] = sValue;
}

bool AssociationValues::Copy(const AssociationValues *pFrom)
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

bool AssociationValues::IsSame(const AssociationValues *pOther) const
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

int AssociationValues::Find(const char *sValue) const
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

//Which section the line starts, ASSOCIATIONS_SECTIONS for none.
static uint SectionOf(const YAMLLINE *pLine)
{
	for(uint uSection = 0; uSection < ASSOCIATIONS_SECTIONS && pLine->pText == pLine->pStart; uSection++)
	{
		const uint uLength = strlen(sSectionNames[uSection]);
		if(strncmp(pLine->pText, sSectionNames[uSection], uLength) == 0 && pLine->pText[uLength] == ':')
		{
			return uSection;
		}
	}
	return ASSOCIATIONS_SECTIONS;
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
static const char *SplitEntries(AssociationSection *pSection, const char *pAt, const char *sBreak)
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

static bool ReadValues(const DataNode *pNode, AssociationValues *pOut)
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

bool AssociationsFile::Parse(const char *sText, char *sWhy)
{
	DataDocument Data;
	if(!Data.Parse(sText, strlen(sText), DATA_FORMAT_YAML))
	{
		snprintf(sWhy, ASSOCIATIONS_WHY_SIZE, "%s: %s, line %u.", this->sPath, Data.ErrorText(), Data.ErrorLine());
		return false;
	}
	for(uint uSection = 0; uSection < ASSOCIATIONS_SECTIONS; uSection++)
	{
		const DataNode *pList = Data.Find(sSectionNames[uSection]);
		if(pList && (pList->Kind() == DATA_OBJECT || pList->Text()))
		{
			snprintf(sWhy, ASSOCIATIONS_WHY_SIZE, "%s: %s is not a list.", this->sPath, sSectionNames[uSection]);
			return false;
		}
		for(const DataNode *pItem = pList ? pList->First() : NULL; pItem; pItem = pItem->Next())
		{
			AssociationEntry *pEntry = new AssociationEntry();
			if(!ReadValues(pItem->Child("extensions"), &pEntry->Extensions)
				|| !ReadValues(pItem->Child(sValueNames[uSection]), &pEntry->Values)
				|| !this->pSections[uSection].Insert(this->pSections[uSection].uCount, pEntry))
			{
				delete pEntry;
				snprintf(sWhy, ASSOCIATIONS_WHY_SIZE, "There is not enough memory.");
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
		if(uSection == ASSOCIATIONS_SECTIONS || this->pSections[uSection].bPresent)
		{
			pAt = Line.pNext;
			continue;
		}
		AssociationSection *pSection = &this->pSections[uSection];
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

AssociationsFile::AssociationsFile(void)
{
	this->pSections = new AssociationSection[ASSOCIATIONS_SECTIONS];
	this->sPath[0] = '\0';
	this->uFound = 0;
	this->sBreak = "\r\n";
	this->uFileSize = 0;
	memset(&this->FileTime, 0, sizeof(this->FileTime));
}

AssociationsFile::~AssociationsFile(void)
{
	this->Clear();
	delete[] this->pSections;
}

void AssociationsFile::Clear(void)
{
	for(uint uSection = 0; uSection < ASSOCIATIONS_SECTIONS; uSection++)
	{
		this->pSections[uSection].Clear();
	}
	this->uFound = 0;
	this->Tail.Clear();
}

void AssociationsFile::Remember(void)
{
	SYSFILEINFO Info;
	if(FileSystem::GetFileInfo(this->sPath, &Info))
	{
		this->uFileSize = Info.uSize;
		this->FileTime = Info.Modified;
	}
}

bool AssociationsFile::Changed(void) const
{
	SYSFILEINFO Info;
	if(!FileSystem::GetFileInfo(this->sPath, &Info))
	{
		return false;	//Just now an editor may be replacing it.
	}
	return Info.uSize != this->uFileSize || memcmp(&Info.Modified, &this->FileTime, sizeof(SYSFILETIME)) != 0;
}

bool AssociationsFile::Load(char *sWhy)
{
	sWhy[0] = '\0';
	this->Clear();
	if(!FindSystemFile(FILE_NAME, this->sPath))
	{
		//There is none yet: it is made when something is saved.
		if(!FindSystemFile(FILE_DIRECTORY, this->sPath) || strlen(this->sPath) + sizeof(FILE_NAME) > sizeof(this->sPath))
		{
			this->sPath[0] = '\0';
			snprintf(sWhy, ASSOCIATIONS_WHY_SIZE, "There is no directory " FILE_DIRECTORY ".");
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
		snprintf(sWhy, ASSOCIATIONS_WHY_SIZE, "%s: %s.", this->sPath, FileSystem::LastErrorText());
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
		snprintf(sWhy, ASSOCIATIONS_WHY_SIZE, "%s could not be read.", this->sPath);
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
AssociationEntry *AssociationsFile::Find(uint uSection, const char *sExtension) const
{
	const AssociationSection *pSection = &this->pSections[uSection];
	for(uint uEntry = 0; uEntry < pSection->uCount; uEntry++)
	{
		AssociationEntry *pEntry = pSection->ppEntries[uEntry];
		if((pEntry->Values.Count() || uSection == SECTION_ICONS) && pEntry->Extensions.Find(sExtension) >= 0)
		{
			return pEntry;
		}
	}
	return NULL;
}

bool AssociationsFile::Has(const char *sExtension) const
{
	for(uint uSection = 0; uSection < ASSOCIATIONS_SECTIONS; uSection++)
	{
		if(this->Find(uSection, sExtension))
		{
			return true;
		}
	}
	return false;
}

bool AssociationsFile::Extensions(AssociationValues *pOut) const
{
	pOut->Clear();
	for(uint uSection = 0; uSection < ASSOCIATIONS_SECTIONS; uSection++)
	{
		const AssociationSection *pSection = &this->pSections[uSection];
		for(uint uEntry = 0; uEntry < pSection->uCount; uEntry++)
		{
			const AssociationValues *pList = &pSection->ppEntries[uEntry]->Extensions;
			for(uint uValue = 0; uValue < pList->Count(); uValue++)
			{
				char sExtension[ASSOCIATIONS_EXTENSION_SIZE];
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

bool AssociationsFile::Get(const char *sExtension, FileType *pOut) const
{
	const AssociationEntry *pApplications = this->Find(SECTION_APPLICATIONS, sExtension);
	const AssociationEntry *pIcon = this->Find(SECTION_ICONS, sExtension);
	const AssociationEntry *pName = this->Find(SECTION_TYPES, sExtension);
	CopyText(pOut->sName, sizeof(pOut->sName), pName ? pName->Values.Get(0) : "");
	CopyText(pOut->sSmall, sizeof(pOut->sSmall), pIcon ? pIcon->Values.Get(0) : "");
	CopyText(pOut->sLarge, sizeof(pOut->sLarge), pIcon ? pIcon->Values.Get(1) : "");
	pOut->Applications.Clear();
	return !pApplications || pOut->Applications.Copy(&pApplications->Values);
}

//Puts the extension into an entry that has these values already, or else into one of its own, which stays where the old one was.
//	Without values it only leaves the list.
bool AssociationsFile::SetValues(uint uSection, const char *sExtension, const AssociationValues *pValues)
{
	AssociationSection *pSection = &this->pSections[uSection];
	AssociationEntry *pOld = this->Find(uSection, sExtension);
	if(pOld ? pOld->Values.IsSame(pValues) : !pValues->Count())
	{
		return true;
	}

	//Icons behind the one that counts stay: a setup put its own in front of them, and gives them back when it is removed.
	const bool bBehind = uSection == SECTION_ICONS && pValues->Count() && pOld;
	AssociationEntry *pTarget = NULL;
	for(uint uEntry = 0; uEntry < pSection->uCount && pValues->Count() && !pTarget; uEntry++)
	{
		AssociationEntry *pEntry = pSection->ppEntries[uEntry];
		if(pEntry->Values.IsSame(pValues))
		{
			pTarget = pEntry;
		}
		else if(bBehind && pEntry != pOld && pEntry->Extensions.Find(sExtension) >= 0)
		{
			break;	//Behind this one it would not count.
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
		AssociationEntry *pEntry = pSection->ppEntries[uEntry];
		const int iAt = (pEntry == pTarget || (bBehind && pEntry != pOld)) ? -1 : pEntry->Extensions.Find(sExtension);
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
	AssociationEntry *pNew = new AssociationEntry();
	uAfter = (uAfter < pSection->uCount) ? uAfter : pSection->uCount;
	if(!pNew->Extensions.Add(sExtension) || !pNew->Values.Copy(pValues) || !pSection->Insert(uAfter, pNew))
	{
		delete pNew;
		return false;
	}
	if(uSection == SECTION_APPLICATIONS && uAfter)
	{
		pNew->Comments.Add(this->sBreak);	//An empty line between them.
	}
	return true;
}

bool AssociationsFile::Set(const char *sExtension, const FileType *pNew)
{
	AssociationValues Icons;
	AssociationValues Name;
	if((pNew->sSmall[0] && !Icons.Add(pNew->sSmall)) || (pNew->sLarge[0] && !Icons.Add(pNew->sLarge))
		|| (pNew->sName[0] && !Name.Add(pNew->sName)))
	{
		return false;
	}
	return this->SetValues(SECTION_APPLICATIONS, sExtension, &pNew->Applications)
		&& this->SetValues(SECTION_ICONS, sExtension, &Icons)
		&& this->SetValues(SECTION_TYPES, sExtension, &Name);
}

bool AssociationsFile::SetApplications(const char *sExtension, const AssociationValues *pApplications)
{
	return this->SetValues(SECTION_APPLICATIONS, sExtension, pApplications);
}

bool AssociationsFile::RemoveIcon(const char *sExtension, const char *sSmall)
{
	AssociationSection *pSection = &this->pSections[SECTION_ICONS];
	for(uint uEntry = 0; uEntry < pSection->uCount;)
	{
		AssociationEntry *pEntry = pSection->ppEntries[uEntry];
		if(strcmpi(pEntry->Values.Get(0), sSmall) != 0 || pEntry->Extensions.Find(sExtension) < 0)
		{
			uEntry++;
			continue;
		}
		while(pEntry->Extensions.Find(sExtension) >= 0)
		{
			pEntry->Extensions.Remove(pEntry->Extensions.Find(sExtension));
		}
		pEntry->Lines.Clear();
		if(!pEntry->Extensions.Count())
		{
			pSection->Delete(uEntry);
			continue;
		}
		uEntry++;
	}
	return true;
}

bool AssociationsFile::AddIcon(const char *sExtension, const char *sSmall, const char *sLarge)
{
	(void)this->RemoveIcon(sExtension, sSmall);	//Not twice.
	AssociationEntry *pNew = new AssociationEntry();
	if(!pNew->Extensions.Add(sExtension) || !pNew->Values.Add(sSmall) || (sLarge && sLarge[0] && !pNew->Values.Add(sLarge))
		|| !this->pSections[SECTION_ICONS].Insert(0, pNew))
	{
		delete pNew;
		return false;
	}
	return true;
}

//Also the entries that do not count, so that nothing of the extension comes back.
bool AssociationsFile::Remove(const char *sExtension)
{
	for(uint uSection = 0; uSection < ASSOCIATIONS_SECTIONS; uSection++)
	{
		AssociationSection *pSection = &this->pSections[uSection];
		for(uint uEntry = 0; uEntry < pSection->uCount;)
		{
			AssociationEntry *pEntry = pSection->ppEntries[uEntry];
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

static void AddList(TextBuffer *pOut, const AssociationValues *pList)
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

void AssociationsFile::MakeText(TextBuffer *pOut) const
{
	//The lists of the file in its order, then those that it does not have yet.
	uint uOrder[ASSOCIATIONS_SECTIONS];
	uint uCount = 0;
	for(; uCount < this->uFound; uCount++)
	{
		uOrder[uCount] = this->uOrder[uCount];
	}
	for(uint uSection = 0; uSection < ASSOCIATIONS_SECTIONS; uSection++)
	{
		if(!this->pSections[uSection].bPresent)
		{
			uOrder[uCount++] = uSection;
		}
	}

	if(!this->uFound && !this->Tail.Length())
	{
		pOut->Add(sHeader);	//The file is new.
	}
	for(uint uPlace = 0; uPlace < uCount; uPlace++)
	{
		const uint uSection = uOrder[uPlace];
		const AssociationSection *pSection = &this->pSections[uSection];
		if(pSection->bPresent)
		{
			pOut->Add(pSection->Preface.Text());
		}
		else if(pSection->uCount)
		{
			pOut->Add((pOut->Length() && this->uFound) ? this->sBreak : "");
			pOut->Add(sSectionNames[uSection]);
			pOut->Add(':');
			pOut->Add(this->sBreak);
		}
		for(uint uEntry = 0; uEntry < pSection->uCount; uEntry++)
		{
			const AssociationEntry *pEntry = pSection->ppEntries[uEntry];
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
			if(uSection == SECTION_APPLICATIONS || pEntry->Values.Count() > 1)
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
bool AssociationsFile::Save(char *sWhy)
{
	TextBuffer Text;
	this->MakeText(&Text);

	char sTemporary[APPLICATION_MAX_PATH];
	File Output;
	if(!FileSystem::MakeTemporary(this->sPath, sTemporary) || !Output.Open(sTemporary, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE))
	{
		snprintf(sWhy, ASSOCIATIONS_WHY_SIZE, "%s: %s.", this->sPath, FileSystem::LastErrorText());
		return false;
	}
	const bool bWritten = Output.Write(Text.Text(), Text.Length()) == Text.Length();
	Output.Close();
	if(!bWritten || !FileSystem::Replace(sTemporary, this->sPath))
	{
		snprintf(sWhy, ASSOCIATIONS_WHY_SIZE, "%s: %s.", this->sPath, FileSystem::LastErrorText());
		FileSystem::DeleteFile(sTemporary);
		return false;
	}
	this->Remember();
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
