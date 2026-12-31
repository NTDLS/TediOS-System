////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _ABIGUARD_CPP_
#define _ABIGUARD_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See AbiGuard.h.

    A record has one fact in each line, sorted:
        export _ZN4Form4ShowEv                  A function or variable that applications can use, by its name for the linker.
        size Form 608                           Of a class or structure, in bytes.
        base Form Control 0
        field Control.iX 40 int
        virtual Control 3 _ZN7Control9SetBoundsEiiii    The place in the table of virtual functions.
        enum Kind KIND_ONE 1
        define FORM_ICON_SIZE 16
    A private member is only in it when the headers use its name more than once, which is how an application can get to it: through an inline function.
        Room that is kept for the future, the members with "Reserved" in their names, may disappear: that is what it is for.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"

#include "AbiGuard.h"
#include "ElfFile.h"
#include "Common/BuildTools/Files.h"
#include "Common/BuildTools/Job.h"
#include "Common/Crypto/Sha256.h"

#define ABI_DIRECTORY	"..\\Abi"		//From Common.
#define RECORD_SUFFIX	".abi"
#define SHOWN_CHANGES	12				//In a message.

////////////////////////////////////////////////////////////////////////////////////////////////////////
//Small helpers for text.

static bool IsWordChar(char cChar)
{
	return (cChar >= 'a' && cChar <= 'z') || (cChar >= 'A' && cChar <= 'Z') || (cChar >= '0' && cChar <= '9') || cChar == '_';
}

static bool IsDigitChar(char cChar)
{
	return cChar >= '0' && cChar <= '9';
}

//The decimal or hexadecimal number at sText.
static ui64 ReadNumber(const char *sText)
{
	ui64 uNumber = 0;
	if(sText[0] == '0' && sText[1] == 'x')
	{
		for(sText += 2; ; sText++)
		{
			if(IsDigitChar(*sText))						uNumber = uNumber * 16 + (*sText - '0');
			else if(*sText >= 'a' && *sText <= 'f')		uNumber = uNumber * 16 + (*sText - 'a' + 10);
			else										return uNumber;
		}
	}
	while(IsDigitChar(*sText))
	{
		uNumber = uNumber * 10 + (*sText++ - '0');
	}
	return uNumber;
}

static String Number(ui64 uNumber)
{
	char sText[24];
	uint uAt = sizeof(sText) - 1;
	sText[uAt] = '\0';
	do
	{
		sText[--uAt] = (char)('0' + uNumber % 10);
		uNumber /= 10;
	} while(uNumber);
	return String(sText + uAt);
}

//Where sWhat is in sText, NULL if it is not.
static const char *Find(const char *sText, const char *sWhat)
{
	const uint uWhat = strlen(sWhat);
	for(; *sText; sText++)
	{
		if(*sText == *sWhat && strncmp(sText, sWhat, uWhat) == 0)
		{
			return sText;
		}
	}
	return NULL;
}

static bool StartsWith(const char *sText, const char *sStart)
{
	return strncmp(sText, sStart, strlen(sStart)) == 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
//What the headers say: the constants, the names of the types, and how often each word is in them.

typedef struct _tag_Header_Facts {
	StringSet Words;		//With the number of times.
	StringSet Types;		//Classes, structures, unions and enumerations that they declare.
	List<String> Defines;	//"define NAME value"
} HEADERFACTS;

//The text without comments, so that what they say does not count. Strings stay.
static String WithoutComments(const String &Text)
{
	const char *sText = Text.Text();
	char *pOut = (char *)malloc(Text.Length() + 1);
	uint uOut = 0;
	for(uint uAt = 0; uAt < Text.Length(); )
	{
		if(sText[uAt] == '/' && sText[uAt + 1] == '/')
		{
			while(sText[uAt] && sText[uAt] != '\n')
			{
				uAt++;
			}
		}
		else if(sText[uAt] == '/' && sText[uAt + 1] == '*')
		{
			for(uAt += 2; sText[uAt] && !(sText[uAt] == '*' && sText[uAt + 1] == '/'); uAt++)
			{
			}
			uAt += sText[uAt] ? 2 : 0;
			pOut[uOut++] = ' ';
		}
		else if(sText[uAt] == '"' || sText[uAt] == '\'')
		{
			const char cEnd = sText[uAt];
			pOut[uOut++] = sText[uAt++];
			while(sText[uAt] && sText[uAt] != cEnd && sText[uAt] != '\n')
			{
				if(sText[uAt] == '\\' && sText[uAt + 1])
				{
					pOut[uOut++] = sText[uAt++];
				}
				pOut[uOut++] = sText[uAt++];
			}
			if(sText[uAt] == cEnd)
			{
				pOut[uOut++] = sText[uAt++];
			}
		}
		else
		{
			pOut[uOut++] = sText[uAt++];
		}
	}
	const String Result(pOut, uOut);
	free(pOut);
	return Result;
}

static void CountWord(StringSet *pWords, const String &Word)
{
	const uint *puCount = pWords->Find(Word.Text());
	if(puCount)
	{
		(*(uint *)puCount)++;
	}
	else
	{
		(void)pWords->Add(Word.Text(), 1);
	}
}

static void ReadHeader(const String &Path, HEADERFACTS *pFacts)
{
	const String Text = WithoutComments(Files::ReadText(Path));
	const char *sText = Text.Text();
	bool bAfterKeyword = false;
	for(const char *sAt = sText; *sAt; )
	{
		if(!IsWordChar(*sAt))
		{
			sAt++;
			continue;
		}
		const char *sEnd = sAt;
		while(IsWordChar(*sEnd))
		{
			sEnd++;
		}
		const String Word(sAt, (uint)(sEnd - sAt));
		sAt = sEnd;
		CountWord(&pFacts->Words, Word);
		if(bAfterKeyword)
		{
			const char *sNext = sAt;
			while(*sNext == ' ' || *sNext == '\t' || *sNext == '\r' || *sNext == '\n')
			{
				sNext++;
			}
			if(*sNext == '{' || *sNext == ':')
			{
				(void)pFacts->Types.Add(Word.Text());
			}
		}
		bAfterKeyword = Word.Is("class") || Word.Is("struct") || Word.Is("union") || Word.Is("enum");
	}

	//Constants: "#define NAME value", not those with arguments, and not those that only say that something was included.
	for(const char *sLine = sText; *sLine; )
	{
		const char *sEnd = sLine;
		while(*sEnd && *sEnd != '\n')
		{
			sEnd++;
		}
		const char *sAt = sLine;
		while(*sAt == ' ' || *sAt == '\t' || *sAt == '#')
		{
			sAt++;
		}
		if(*sLine != '\n' && sAt != sLine && StartsWith(sAt, "define") && !IsWordChar(sAt[6]))
		{
			for(sAt += 6; *sAt == ' ' || *sAt == '\t'; sAt++)
			{
			}
			const char *sName = sAt;
			while(IsWordChar(*sAt))
			{
				sAt++;
			}
			const String Name(sName, (uint)(sAt - sName));
			String Value;
			bool bSpace = false;
			for(const char *sValue = sAt; sValue < sEnd; sValue++)
			{
				if(*sValue == ' ' || *sValue == '\t' || *sValue == '\r')
				{
					bSpace = !Value.IsEmpty();
					continue;
				}
				Value += bSpace ? " " : "";
				Value += *sValue;
				bSpace = false;
			}
			//The version is meant to change.
			if(*sAt != '(' && !Value.IsEmpty() && !StartsWith(Name.Text(), "TIGHTOS_ABI_"))
			{
				pFacts->Defines.Add(String("define ") + Name + " " + Value);
			}
		}
		sLine = *sEnd ? sEnd + 1 : sEnd;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
//The debug information, as readelf displays it: one entry for each thing that was declared, with those in it one level deeper.

typedef struct _tag_Debug_Entry {
	ui64 uOffset;
	uint uLevel;
	String Tag;				//Without DW_TAG_.
	String Name;
	String LinkageName;
	String Value;			//Of an enumerator.
	ui64 uType;				//The offset of another entry, 0 for none.
	ui64 uSize;
	ui64 uLocation;			//Of a member.
	ui64 uSlot;				//Of a virtual function.
	ui64 uUpperBound;
	uint uAccess;			//1 public, 2 protected, 3 private, 0 not said.
	bool bHasSize;
	bool bHasLocation;
	bool bVirtual;
	bool bHasBound;
} DEBUGENTRY;

class DebugInfo {
public:
	DebugInfo(const String &Dump);
	~DebugInfo(void) { delete[] this->pEntries; }

	//Adds the lines of the types with these names.
	void AddFacts(const HEADERFACTS &Headers, List<String> *pFacts, StringSet *pHidden);

private:
	DebugInfo(const DebugInfo &);
	DebugInfo &operator=(const DebugInfo &);

	void ReadAttribute(DEBUGENTRY *pEntry, const char *sName, const String &Value);
	const DEBUGENTRY *At(ui64 uOffset) const;
	String TypeName(ui64 uOffset, uint uDepth) const;
	void AddType(uint uEntry, const String &Name, const HEADERFACTS &Headers, List<String> *pFacts, StringSet *pHidden);
	bool IsUsedInHeaders(const HEADERFACTS &Headers, const String &Name) const;

	DEBUGENTRY *pEntries;
	uint uCount;
};

DebugInfo::DebugInfo(const String &Dump)
	: pEntries(NULL), uCount(0)
{
	const char *sDump = Dump.Text();
	uint uEntries = 0;
	for(const char *sAt = sDump; (sAt = Find(sAt, "Abbrev Number: ")) != NULL; sAt++)
	{
		uEntries++;
	}
	this->pEntries = new DEBUGENTRY[uEntries + 1];

	DEBUGENTRY *pEntry = NULL;
	for(const char *sLine = sDump; *sLine; )
	{
		const char *sEnd = sLine;
		while(*sEnd && *sEnd != '\n' && *sEnd != '\r')
		{
			sEnd++;
		}
		const String Line(sLine, (uint)(sEnd - sLine));
		sLine = sEnd;
		while(*sLine == '\n' || *sLine == '\r')
		{
			sLine++;
		}

		const char *sAt = Line.Text();
		while(*sAt == ' ')
		{
			sAt++;
		}
		if(*sAt != '<')
		{
			continue;
		}
		const char *sEntry = Find(sAt, "Abbrev Number: ");
		if(sEntry)	//<level><offset>: Abbrev Number: 4 (DW_TAG_member). Number 0 ends the entries of a level.
		{
			const char *sTag = Find(sEntry, "(DW_TAG_");
			pEntry = NULL;
			if(sTag)
			{
				pEntry = &this->pEntries[this->uCount++];
				pEntry->uLevel = (uint)ReadNumber(sAt + 1);
				const char *sOffset = Find(sAt + 1, "<");
				String Hex("0x");
				for(sOffset = sOffset ? sOffset + 1 : sAt; *sOffset && *sOffset != '>'; sOffset++)
				{
					Hex += *sOffset;
				}
				pEntry->uOffset = ReadNumber(Hex.Text());
				pEntry->uType = 0;
				pEntry->uSize = 0;
				pEntry->uLocation = 0;
				pEntry->uSlot = 0;
				pEntry->uUpperBound = 0;
				pEntry->uAccess = 0;
				pEntry->bHasSize = false;
				pEntry->bHasLocation = false;
				pEntry->bVirtual = false;
				pEntry->bHasBound = false;
				const char *sTagEnd = Find(sTag, ")");
				pEntry->Tag = String(sTag + 8, sTagEnd ? (uint)(sTagEnd - sTag - 8) : 0);
			}
			continue;
		}
		const char *sName = Find(sAt, "DW_AT_");
		if(!pEntry || !sName)
		{
			continue;
		}
		const char *sColon = sName;
		while(*sColon && *sColon != ':')
		{
			sColon++;
		}
		const char *sNameEnd = sName;
		while(IsWordChar(*sNameEnd))
		{
			sNameEnd++;
		}
		const char *sValue = *sColon ? sColon + 1 : sColon;
		while(*sValue == ' ' || *sValue == '\t')
		{
			sValue++;
		}
		//The form of the value is before it, like "(data1) 4". Long texts are not in the entry itself: "(strp) (offset: 0x1f): Control".
		if(*sValue == '(')
		{
			const char *sAfter = Find(sValue, ") ");
			sValue = sAfter ? sAfter + 2 : sValue;
		}
		if(StartsWith(sValue, "(offset:") || StartsWith(sValue, "(indirect"))
		{
			const char *sText = Find(sValue, "): ");
			sValue = sText ? sText + 3 : sValue;
		}
		this->ReadAttribute(pEntry, String(sName + 6, (uint)(sNameEnd - sName - 6)).Text(), String(sValue));
	}
}

void DebugInfo::ReadAttribute(DEBUGENTRY *pEntry, const char *sName, const String &Value)
{
	const char *sValue = Value.Text();
	uint uLength = Value.Length();
	while(uLength && (sValue[uLength - 1] == ' ' || sValue[uLength - 1] == '\t'))
	{
		uLength--;
	}
	const String Text = Value.Start(uLength);

	if(strcmp(sName, "name") == 0)					pEntry->Name = Text;
	else if(strcmp(sName, "linkage_name") == 0)		pEntry->LinkageName = Text;
	else if(strcmp(sName, "const_value") == 0)		pEntry->Value = Text;
	else if(strcmp(sName, "type") == 0)				pEntry->uType = (sValue[0] == '<') ? ReadNumber(sValue + 1) : 0;
	else if(strcmp(sName, "accessibility") == 0)	pEntry->uAccess = (uint)ReadNumber(sValue);
	else if(strcmp(sName, "virtuality") == 0)		pEntry->bVirtual = ReadNumber(sValue) != 0;
	else if(strcmp(sName, "byte_size") == 0)
	{
		pEntry->uSize = ReadNumber(sValue);
		pEntry->bHasSize = true;
	}
	else if(strcmp(sName, "upper_bound") == 0)
	{
		pEntry->uUpperBound = ReadNumber(sValue);
		pEntry->bHasBound = true;
	}
	else if(strcmp(sName, "data_member_location") == 0)
	{
		const char *sPlus = Find(sValue, "DW_OP_plus_uconst: ");
		pEntry->uLocation = ReadNumber(sPlus ? sPlus + 19 : sValue);
		pEntry->bHasLocation = true;
	}
	else if(strcmp(sName, "vtable_elem_location") == 0)	//"2 byte block: 10 3 (DW_OP_constu: 3)"
	{
		const char *sSlot = Find(sValue, "DW_OP_constu: ");
		const char *sLiteral = Find(sValue, "DW_OP_lit");
		pEntry->uSlot = sSlot ? ReadNumber(sSlot + 14) : (sLiteral ? ReadNumber(sLiteral + 9) : 0);
	}
}

//The entries are in the order of their offsets.
const DEBUGENTRY *DebugInfo::At(ui64 uOffset) const
{
	uint uFirst = 0;
	uint uEnd = this->uCount;
	while(uFirst < uEnd)
	{
		const uint uMiddle = (uFirst + uEnd) / 2;
		if(this->pEntries[uMiddle].uOffset < uOffset)
		{
			uFirst = uMiddle + 1;
		}
		else
		{
			uEnd = uMiddle;
		}
	}
	return (uFirst < this->uCount && this->pEntries[uFirst].uOffset == uOffset) ? &this->pEntries[uFirst] : NULL;
}

//Like "const char*" or "uint[4]".
String DebugInfo::TypeName(ui64 uOffset, uint uDepth) const
{
	const DEBUGENTRY *pType = uOffset ? this->At(uOffset) : NULL;
	if(!pType || uDepth > 16)
	{
		return String("void");
	}
	if(pType->Tag.Is("pointer_type"))			return this->TypeName(pType->uType, uDepth + 1) + "*";
	if(pType->Tag.Is("reference_type"))			return this->TypeName(pType->uType, uDepth + 1) + "&";
	if(pType->Tag.Is("const_type"))				return String("const ") + this->TypeName(pType->uType, uDepth + 1);
	if(pType->Tag.Is("volatile_type"))			return String("volatile ") + this->TypeName(pType->uType, uDepth + 1);
	if(pType->Tag.Is("subroutine_type"))		return String("function");
	if(pType->Tag.Is("ptr_to_member_type"))		return String("member-pointer");
	if(pType->Tag.Is("array_type"))
	{
		String Name = this->TypeName(pType->uType, uDepth + 1);
		for(const DEBUGENTRY *pRange = pType + 1; pRange < this->pEntries + this->uCount && pRange->uLevel > pType->uLevel; pRange++)
		{
			if(pRange->Tag.Is("subrange_type"))
			{
				Name += String("[") + (pRange->bHasBound ? Number(pRange->uUpperBound + 1) : String()) + "]";
			}
		}
		return Name;
	}
	return pType->Name.IsEmpty() ? String("(anonymous)") : pType->Name;
}

//A name of a private member only counts when something in the headers uses it: an inline function can then take it into an application.
bool DebugInfo::IsUsedInHeaders(const HEADERFACTS &Headers, const String &Name) const
{
	const uint *puCount = Headers.Words.Find(Name.Text());
	return puCount && *puCount > 1;
}

//The members of one class or structure. An anonymous one in it counts as a part of it.
void DebugInfo::AddType(uint uEntry, const String &Name, const HEADERFACTS &Headers, List<String> *pFacts, StringSet *pHidden)
{
	const DEBUGENTRY &Type = this->pEntries[uEntry];
	const bool bClass = Type.Tag.Is("class_type");
	for(uint uMember = uEntry + 1; uMember < this->uCount && this->pEntries[uMember].uLevel > Type.uLevel; uMember++)
	{
		const DEBUGENTRY &Member = this->pEntries[uMember];
		if(Member.uLevel != Type.uLevel + 1)
		{
			continue;
		}
		const bool bPrivate = Member.uAccess == 3 || (Member.uAccess == 0 && bClass);
		if(Member.Tag.Is("member") && Member.bHasLocation)
		{
			const DEBUGENTRY *pOfType = this->At(Member.uType);
			if(pOfType && pOfType->Name.IsEmpty() && (pOfType->Tag.Is("union_type") || pOfType->Tag.Is("structure_type")))
			{
				this->AddType((uint)(pOfType - this->pEntries), Name + "." + Member.Name + "+" + Number(Member.uLocation), Headers, pFacts, pHidden);
			}
			if(!bPrivate || this->IsUsedInHeaders(Headers, Member.Name))
			{
				pFacts->Add(String("field ") + Name + "." + Member.Name + " " + Number(Member.uLocation) + " " + this->TypeName(Member.uType, 0));
			}
		}
		else if(Member.Tag.Is("inheritance"))
		{
			pFacts->Add(String("base ") + Name + " " + this->TypeName(Member.uType, 0) + " " + Number(Member.uLocation));
		}
		else if(Member.Tag.Is("subprogram"))
		{
			if(Member.bVirtual)
			{
				pFacts->Add(String("virtual ") + Name + " " + Number(Member.uSlot) + " "
					+ (Member.LinkageName.IsEmpty() ? Member.Name : Member.LinkageName));
			}
			if(bPrivate && !Member.LinkageName.IsEmpty() && !this->IsUsedInHeaders(Headers, Member.Name))
			{
				(void)pHidden->Add(Member.LinkageName.Text());
			}
		}
	}
}

void DebugInfo::AddFacts(const HEADERFACTS &Headers, List<String> *pFacts, StringSet *pHidden)
{
	List<String> Outer;		//The names of the classes and namespaces that the entry is in, by level.
	StringSet Done;
	for(uint uEntry = 0; uEntry < this->uCount; uEntry++)
	{
		const DEBUGENTRY &Entry = this->pEntries[uEntry];
		while(Outer.Count() > Entry.uLevel)
		{
			Outer.Remove(Outer.Count() - 1);
		}
		while(Outer.Count() < Entry.uLevel)
		{
			Outer.Add(String());
		}
		const bool bStructure = Entry.Tag.Is("class_type") || Entry.Tag.Is("structure_type") || Entry.Tag.Is("union_type");
		const bool bEnum = Entry.Tag.Is("enumeration_type");
		const String Parent = Entry.uLevel > 1 ? Outer[Entry.uLevel - 1] : String();
		const String Name = Parent.IsEmpty() ? Entry.Name : Parent + "::" + Entry.Name;
		Outer.Add((bStructure || Entry.Tag.Is("namespace")) && !Entry.Name.IsEmpty() ? Name : String());

		if((!bStructure && !bEnum) || Entry.Name.IsEmpty() || !Headers.Types.Has(Entry.Name.Text()) || !Entry.bHasSize || !Done.Add(Name.Text()))
		{
			continue;
		}
		pFacts->Add(String("size ") + Name + " " + Number(Entry.uSize));
		if(bStructure)
		{
			this->AddType(uEntry, Name, Headers, pFacts, pHidden);
			continue;
		}
		for(uint uValue = uEntry + 1; uValue < this->uCount && this->pEntries[uValue].uLevel > Entry.uLevel; uValue++)
		{
			pFacts->Add(String("enum ") + Name + " " + this->pEntries[uValue].Name + " " + this->pEntries[uValue].Value);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
//The names that a library exports.

//Whether the headers have all the names that are in this name for the linker: a class and a function of it, or a plain name of C.
static bool IsInHeaders(const String &Symbol, const HEADERFACTS &Headers)
{
	const char *sAt = Symbol.Text();
	if(!StartsWith(sAt, "_Z"))
	{
		return Headers.Words.Has(sAt);
	}
	sAt += 2;
	if(StartsWith(sAt, "TV") || StartsWith(sAt, "TI") || StartsWith(sAt, "TS") || StartsWith(sAt, "TT"))
	{
		sAt += 2;
	}
	const bool bNested = *sAt == 'N';
	sAt += bNested ? 1 : 0;
	while(*sAt == 'K' || *sAt == 'V')
	{
		sAt++;
	}
	bool bAny = false;
	while(IsDigitChar(*sAt))
	{
		const uint uLength = (uint)ReadNumber(sAt);
		while(IsDigitChar(*sAt))
		{
			sAt++;
		}
		if(uLength > strlen(sAt) || !Headers.Words.Has(String(sAt, uLength).Text()))
		{
			return false;
		}
		sAt += uLength;
		bAny = true;
		if(!bNested)
		{
			break;
		}
	}
	return bAny || bNested;		//Operators have no name of their own: "_ZN6StringaSERKS_".
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
//One library.

typedef struct _tag_Abi_Work {
	const Library *pLibrary;
	String Output;
	List<String> Headers;
	String RecordPath;
	String StampPath;		//Of what was checked last, so that nothing happens twice.
	String Stamp;
	String Probe;			//The source that includes the headers.
	String Compile;			//Its options.
	String CommonDirectory;
	const Toolchain *pTools;
	String Readelf;
	String Error;
	String Dump;			//What readelf says about the probe.
} ABIWORK;

//Compiles the headers of one library, and reads the debug information. In a thread of its own.
static void RunProbe(void *pContext, uint uIndex)
{
	ABIWORK *pWork = (*(List<ABIWORK *> *)pContext)[uIndex];
	const String Source = pWork->Probe + ".cpp";
	const String Object = pWork->Probe + ".o";

	Job Compile;
	Compile.Name = pWork->pLibrary->Name;
	Compile.Executable = pWork->pTools->Compiler;
	Compile.Arguments = String("-c \"") + Source + "\" " + pWork->pTools->CompilerOptions + pWork->Compile
		+ " -g -gdwarf-4 -fno-eliminate-unused-debug-types -femit-class-debug-always -fno-debug-types-section -w -o \"" + Object + "\"";
	Compile.Directory = pWork->CommonDirectory;
	Compile.Output = Object;
	String Text;
	if(!Compile.Run(&Text))
	{
		pWork->Error = String("The headers of ") + pWork->pLibrary->Name + " can not be compiled together:\n" + Text;
		return;
	}

	Job Read;
	Read.Name = pWork->pLibrary->Name;
	Read.Executable = pWork->Readelf;
	Read.Arguments = String("-W --debug-dump=info \"") + Object + "\"";
	Read.Directory = pWork->CommonDirectory;
	if(!Read.Run(&pWork->Dump))
	{
		pWork->Error = String("readelf failed for ") + pWork->pLibrary->Name + ":\n" + pWork->Dump.Start(400);
	}
}

static int CompareLines(const String &First, const String &Second)
{
	return strcmp(First.Text(), Second.Text());
}

//Sorted, and each only once.
static List<String> Sorted(List<String> &Lines)
{
	Lines.Sort(CompareLines);
	List<String> Result;
	for(uint uLine = 0; uLine < Lines.Count(); uLine++)
	{
		if(!Result.Count() || !Result[Result.Count() - 1].Is(Lines[uLine].Text()))
		{
			Result.Add(Lines[uLine]);
		}
	}
	return Result;
}

//Room that was kept for the future: a member or a virtual function that may be taken.
static bool IsRoom(const String &Line)
{
	return (StartsWith(Line.Text(), "field ") || StartsWith(Line.Text(), "virtual ")) && Find(Line.Text(), "Reserved") != NULL;
}

static List<String> CollectFacts(const ABIWORK *pWork)
{
	HEADERFACTS Headers;
	for(uint uHeader = 0; uHeader < pWork->Headers.Count(); uHeader++)
	{
		ReadHeader(pWork->Headers[uHeader], &Headers);
	}

	List<String> Facts = Headers.Defines;
	StringSet Hidden;
	if(pWork->Headers.Count())
	{
		DebugInfo Info(pWork->Dump);
		Info.AddFacts(Headers, &Facts, &Hidden);
	}

	StringSet Exports;
	ElfFile File(pWork->Output);
	File.GetSymbols(true, &Exports, false);
	for(uint uSymbol = 0; uSymbol < Exports.Count(); uSymbol++)
	{
		const char *sSymbol = Exports.Text(uSymbol);
		const char *sVersion = Find(sSymbol, "@");
		const String Symbol = sVersion ? String(sSymbol, (uint)(sVersion - sSymbol)) : String(sSymbol);
		//Without headers, like the C library: all of them. Names with two "_" are of the compiler and the linker.
		//The name of a spare virtual function that got a use is in no header any more, but the library still has to have it for the
		//	applications that are already built, see Compatibility.md.
		if(Symbol.IsEmpty() || (pWork->Headers.Count() && ((!IsInHeaders(Symbol, Headers) && !Find(Symbol.Text(), "Reserved")) || Hidden.Has(Symbol.Text()))))
		{
			continue;
		}
		if(!pWork->Headers.Count() && (StartsWith(Symbol.Text(), "__") || Symbol.Is(pWork->pLibrary->Interface.Text())))
		{
			continue;
		}
		Facts.Add(String("export ") + Symbol);
	}
	return Sorted(Facts);
}

static String Listed(const List<String> &Lines)
{
	String Text;
	for(uint uLine = 0; uLine < Lines.Count() && uLine < SHOWN_CHANGES; uLine++)
	{
		Text += String("\n    ") + Lines[uLine];
	}
	if(Lines.Count() > SHOWN_CHANGES)
	{
		Text += String("\n    and ") + Number(Lines.Count() - SHOWN_CHANGES) + " more";
	}
	return Text;
}

//The version of a record is its first line: "version 1.0".
static bool ReadVersion(const List<String> &Record, uint *puMajor, uint *puMinor)
{
	if(!Record.Count() || !StartsWith(Record[0].Text(), "version "))
	{
		return false;
	}
	const char *sAt = Record[0].Text() + 8;
	*puMajor = (uint)ReadNumber(sAt);
	const char *sDot = Find(sAt, ".");
	*puMinor = sDot ? (uint)ReadNumber(sDot + 1) : 0;
	return true;
}

//False when the version does not allow what has changed: pWhy says what. Writes the record when it does.
static bool Compare(const ABIWORK *pWork, const List<String> &Facts, uint uMajor, uint uMinor, String *pWhy)
{
	const List<String> Record = Files::Exists(pWork->RecordPath) ? Files::ReadLines(pWork->RecordPath) : List<String>();
	uint uRecordMajor = 0, uRecordMinor = 0;
	const bool bRecord = ReadVersion(Record, &uRecordMajor, &uRecordMinor);
	const String &Name = pWork->pLibrary->Name;
	if(bRecord && (uMajor < uRecordMajor || (uMajor == uRecordMajor && uMinor < uRecordMinor)))
	{
		*pWhy = String("Source\\Common\\Version.h is older than what Source\\Abi\\") + Name + RECORD_SUFFIX " was made with: " + Record[0];
		return false;
	}

	StringSet Old, New;
	for(uint uLine = 1; uLine < Record.Count(); uLine++)
	{
		(void)Old.Add(Record[uLine].Text());
	}
	for(uint uLine = 0; uLine < Facts.Count(); uLine++)
	{
		(void)New.Add(Facts[uLine].Text());
	}
	List<String> Gone, Added;
	for(uint uLine = 1; uLine < Record.Count(); uLine++)
	{
		if(!Record[uLine].IsEmpty() && !New.Has(Record[uLine].Text()) && !IsRoom(Record[uLine]))
		{
			Gone.Add(Record[uLine]);
		}
	}
	for(uint uLine = 0; uLine < Facts.Count(); uLine++)
	{
		if(!Old.Has(Facts[uLine].Text()))
		{
			Added.Add(Facts[uLine]);
		}
	}

	if(bRecord && uMajor == uRecordMajor && Gone.Count())
	{
		*pWhy = String("This change to ") + Name + " breaks applications that are already built. Gone or different:" + Listed(Gone);
		if(Added.Count())
		{
			*pWhy += String("\n  New:") + Listed(Added);
		}
		*pWhy += "\n  Make it in a way that keeps these, or raise TIGHTOS_ABI_MAJOR in Source\\Common\\Version.h and set TIGHTOS_ABI_MINOR to 0: then every"
			" application has to be built again. See Documentation\\Kernel\\Compatibility.md.";
		return false;
	}
	if(bRecord && uMajor == uRecordMajor && uMinor == uRecordMinor && Added.Count())
	{
		*pWhy = Name + " has something new, so applications that use it need a newer TightOS:" + Listed(Added)
			+ "\n  Raise TIGHTOS_ABI_MINOR in Source\\Common\\Version.h. See Documentation\\Kernel\\Compatibility.md.";
		return false;
	}

	if(!bRecord || Gone.Count() || Added.Count() || uMajor != uRecordMajor)
	{
		String Text = String("version ") + Number(uMajor) + "." + Number(uMinor) + "\r\n";
		for(uint uLine = 0; uLine < Facts.Count(); uLine++)
		{
			Text += Facts[uLine] + "\r\n";
		}
		Files::MakeDirectory(Files::Directory(pWork->RecordPath));
		Files::WriteText(pWork->RecordPath, Text);
		printf("Source\\Abi\\%s" RECORD_SUFFIX " written for %u.%u: commit it with the change.\n", Name.Text(), uMajor, uMinor);
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
//The headers that applications can use: those that Source\Common\SDK\Library.txt copies for the SDK.

static void AddHeaders(const String &Path, List<String> *pOut)
{
	if(Files::DirectoryExists(Path))
	{
		const List<String> Paths = Files::InDirectory(Path);
		for(uint uPath = 0; uPath < Paths.Count(); uPath++)
		{
			if(Files::Extension(Paths[uPath]).IsSameName(".h"))
			{
				pOut->Add(Paths[uPath]);
			}
		}
	}
	else if(Files::Extension(Path).IsSameName(".h") && Files::Exists(Path))
	{
		pOut->Add(Path);
	}
}

static List<String> PublicHeaders(const String &CommonDirectory)
{
	List<String> Headers;
	const List<String> Lines = Files::ReadLines(CommonDirectory + "\\SDK\\Library.txt");
	for(uint uLine = 0; uLine < Lines.Count(); uLine++)
	{
		const char *sLine = Lines[uLine].Text();
		if(!StartsWith(sLine, "copy ") && !StartsWith(sLine, "copy-headers "))
		{
			continue;
		}
		const char *sFrom = Find(sLine, " ") + 1;
		if(!StartsWith(sFrom, "..\\"))
		{
			continue;
		}
		const char *sEnd = sFrom;
		while(*sEnd && *sEnd != ' ')
		{
			sEnd++;
		}
		AddHeaders(CommonDirectory + "\\" + String(sFrom + 3, (uint)(sEnd - sFrom - 3)), &Headers);
	}
	return Headers;
}

//Whether the file is in the directory, or in one below it.
static bool IsBelow(const String &Path, const String &Directory)
{
	return Path.Length() > Directory.Length() && Path.Text()[Directory.Length()] == '\\' && Path.Start(Directory.Length()).IsSameName(Directory.Text());
}

//The one with the deepest source directory that the header is in or below. The application library has all that no other one has.
static const Library *OwnerOf(const String &Header, const String &CommonDirectory, const List<ABILIBRARY> &Libraries)
{
	const Library *pOwner = NULL;
	uint uOwner = 0;
	for(uint uLibrary = 0; uLibrary < Libraries.Count(); uLibrary++)
	{
		const Library *pLibrary = Libraries[uLibrary].pLibrary;
		for(uint uDirectory = 0; uDirectory < pLibrary->Directories.Count(); uDirectory++)
		{
			const String &Path = pLibrary->Directories[uDirectory].Path;
			//"Scintilla\Original\..." is a source directory, and its headers are part of "Scintilla" too.
			const char *sEnd = Find(Path.Text(), "\\");
			const String Top = sEnd ? Path.Start((uint)(sEnd - Path.Text())) : Path;
			if(!Path.IsEmpty() && !Top.IsSameName("Application") && Top.Length() >= uOwner && IsBelow(Header, Files::Combine(CommonDirectory, Top)))
			{
				pOwner = pLibrary;
				uOwner = Top.Length();
			}
		}
	}
	return pOwner;
}

static void AddToHash(Sha256 *pHash, const String &Path)
{
	uint uBytes;
	byte *pData = Files::ReadAll(Path, &uBytes);
	pHash->Add(pData, uBytes);
	free(pData);
}

static String HashText(Sha256 *pHash)
{
	byte Result[SHA256_SIZE];
	pHash->Finish(Result);
	String Text;
	for(uint uByte = 0; uByte < SHA256_SIZE; uByte++)
	{
		Text += (char)('A' + (Result[uByte] >> 4));
		Text += (char)('A' + (Result[uByte] & 15));
	}
	return Text;
}

//Of the headers, the library, and the record: the same ones give the same result.
static String MakeStamp(const ABIWORK *pWork, const List<String> &AllHeaders, const String &CommonDirectory)
{
	Sha256 Hash;
	for(uint uHeader = 0; uHeader < AllHeaders.Count(); uHeader++)
	{
		AddToHash(&Hash, AllHeaders[uHeader]);
	}
	AddToHash(&Hash, CommonDirectory + "\\Version.h");
	AddToHash(&Hash, pWork->Output);
	if(Files::Exists(pWork->RecordPath))
	{
		AddToHash(&Hash, pWork->RecordPath);
	}
	Hash.Add(pWork->Compile.Text(), pWork->Compile.Length());
	return HashText(&Hash);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
void CheckAbi(const String &CommonDirectory, const String &ObjectsDirectory, const Toolchain &Tools, const List<ABILIBRARY> &Libraries, uint uMajor,
	uint uMinor)
{
	//Next to the compiler. In TightOS there is none, then nothing is checked.
	const char *sCompiler = Tools.Compiler.Text();
	const char *sName = Find(sCompiler, "g++");
	if(!sName)
	{
		return;
	}
	const String Readelf = String(sCompiler, (uint)(sName - sCompiler)) + "readelf.exe";
	if(!Files::Exists(Readelf))
	{
		return;
	}

	const String Records = CommonDirectory + "\\" ABI_DIRECTORY;
	const String Probes = ObjectsDirectory + "\\Abi";
	Files::MakeDirectory(Probes);
	const List<String> Headers = PublicHeaders(CommonDirectory);

	List<ABIWORK *> Changed;
	for(uint uLibrary = 0; uLibrary < Libraries.Count(); uLibrary++)
	{
		const Library *pLibrary = Libraries[uLibrary].pLibrary;
		ABIWORK *pWork = new ABIWORK();
		pWork->pLibrary = pLibrary;
		pWork->Output = Libraries[uLibrary].Output;
		pWork->pTools = &Tools;
		pWork->Readelf = Readelf;
		pWork->CommonDirectory = CommonDirectory;
		pWork->RecordPath = Records + "\\" + pLibrary->Name + RECORD_SUFFIX;
		pWork->Probe = Probes + "\\" + pLibrary->Name;
		pWork->StampPath = pWork->Probe + ".checked";
		pWork->Compile = pLibrary->ProbeOptions;

		for(uint uHeader = 0; uHeader < Headers.Count(); uHeader++)
		{
			const Library *pOwner = OwnerOf(Headers[uHeader], CommonDirectory, Libraries);
			if(pOwner == pLibrary || (!pOwner && pLibrary->Name.Is(SYSTEM_LIBRARY)))
			{
				pWork->Headers.Add(Headers[uHeader]);
			}
		}
		//One that the SDK does not have, like Wifi: its own headers.
		for(uint uDirectory = 0; !pWork->Headers.Count() && uDirectory < pLibrary->Directories.Count(); uDirectory++)
		{
			const String &Path = pLibrary->Directories[uDirectory].Path;
			if(!Path.IsEmpty())
			{
				AddHeaders(Files::Combine(CommonDirectory, Path), &pWork->Headers);
			}
		}

		pWork->Stamp = MakeStamp(pWork, Headers, CommonDirectory);
		if(Files::Exists(pWork->StampPath) && Files::ReadText(pWork->StampPath).Is(pWork->Stamp.Text()))
		{
			delete pWork;
			continue;
		}
		String Source;
		for(uint uHeader = 0; uHeader < pWork->Headers.Count(); uHeader++)
		{
			String Path;
			for(const char *sChar = pWork->Headers[uHeader].Text(); *sChar; sChar++)
			{
				Path += (*sChar == '\\') ? '/' : *sChar;
			}
			Source += String("#include \"") + Path + "\"\r\n";
		}
		Files::WriteText(pWork->Probe + ".cpp", Source);
		Changed.Add(pWork);
	}

	if(Changed.Count())
	{
		printf("Checking the interface of %u libraries...\n", Changed.Count());
		RunParallel(Changed.Count(), RunProbe, &Changed);
	}

	String Why;
	for(uint uWork = 0; uWork < Changed.Count(); uWork++)
	{
		ABIWORK *pWork = Changed[uWork];
		String This = pWork->Error;
		if(This.IsEmpty() && Compare(pWork, CollectFacts(pWork), uMajor, uMinor, &This))
		{
			Files::WriteText(pWork->StampPath, MakeStamp(pWork, Headers, CommonDirectory));
		}
		if(!This.IsEmpty())
		{
			Why += Why.IsEmpty() ? "" : "\n";
			Why += This;
		}
		delete pWork;
	}

	//A library that applications were built with is not there any more.
	const List<String> Paths = Files::DirectoryExists(Records) ? Files::InDirectory(Records) : List<String>();
	for(uint uPath = 0; uPath < Paths.Count(); uPath++)
	{
		const String Name = Files::WithoutExtension(Files::Name(Paths[uPath]));
		uint uRecordMajor = 0, uRecordMinor = 0;
		if(Files::Extension(Paths[uPath]).IsSameName(RECORD_SUFFIX) && !Name.IsSameName(SYSTEM_LIBRARY)
			&& !Files::DirectoryExists(CommonDirectory + "\\" + Name) && ReadVersion(Files::ReadLines(Paths[uPath]), &uRecordMajor, &uRecordMinor))
		{
			if(uRecordMajor == uMajor)
			{
				Why += String("\nThe library ") + Name + " is gone, and applications use it. Only a new TIGHTOS_ABI_MAJOR may do that.";
			}
			else
			{
				Files::Delete(Paths[uPath]);
			}
		}
	}

	if(!Why.IsEmpty())
	{
		printf("%s\n", Why.Text());	//FailBuild() would cut it off.
		FailBuild("The check of the interfaces of the libraries failed, see above.");
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
