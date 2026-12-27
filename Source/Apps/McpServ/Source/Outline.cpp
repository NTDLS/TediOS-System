////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MCPSERV_OUTLINE_CPP_
#define _MCPSERV_OUTLINE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Outline, see Outline.h.

    SourceReader goes through C and C++ once. It collects what comes before a "{" or a ";" and decides then what it is. What is in a function is left out.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"

#include "Common/BuildTools/Files.h"
#include "Common/Text/TextBuffer.h"
#include "Outline.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_PENDING			2000u	//Characters. A declaration that is longer is cut off.
#define MAX_ITEM_TEXT		160u
#define NO_ITEM				-1

static bool IsNameChar(char cChar)
{
	return IsLetterOrDigit(cChar) || cChar == '_' || (byte)cChar >= 128;
}

static bool IsOneOf(const String &Word, const char * const *ppWords, uint uCount)
{
	for(uint uWord = 0; uWord < uCount; uWord++)
	{
		if(Word.Is(ppWords[uWord]))
		{
			return true;
		}
	}
	return false;
}

#define IS_ONE_OF(Word, gWords)	IsOneOf(Word, gWords, sizeof(gWords) / sizeof(gWords[0]))

static const char * const gTypeWords[] = { "class", "struct", "union", "enum", "interface", "record" };
static const char * const gNoFunctions[] = { "if", "for", "while", "switch", "return", "sizeof", "decltype", "void", "int", "bool", "char", "uint", "long", "short",
	"unsigned", "float", "double", "defined", "catch", "static_assert", "_Static_assert", "" };
static const char * const gLabels[] = { "public", "private", "protected" };
static const char * const gNoDeclarations[] = { "typedef", "using", "friend", "return", "goto", "throw", "delete", "new", "extern template" };
static const char * const gAttributes[] = { "__attribute__", "__declspec", "alignas", "__asm__", "asm" };

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//What stands before a "{" or a ";".

class Declaration {
public:
	Declaration(const String &Text);

	String Text;			//Without attributes, and without "template <...>".
	String Name;			//Of the function or the type. Empty if there is none.
	String FirstWord;
	bool bFunction;
	bool bReturns;			//Something is before the name: a type, or "~".
	bool bType;
	bool bAssigned;			//"=" comes before any "(".
	bool bNamespace;
	bool bLanguage;			//extern "C"
};

//The place after the bracket that closes the one at uAt.
static uint PastBrackets(const char *sText, uint uAt)
{
	const char cOpen = sText[uAt], cClose = (cOpen == '(') ? ')' : (cOpen == '[') ? ']' : '>';
	uint uDepth = 0;
	for(; sText[uAt]; uAt++)
	{
		uDepth += (sText[uAt] == cOpen) ? 1 : 0;
		if(sText[uAt] == cClose && --uDepth == 0)
		{
			return uAt + 1;
		}
	}
	return uAt;
}

static String Trimmed(const String &Text)
{
	uint uStart = 0, uEnd = Text.Length();
	while(uStart < uEnd && IsSpace(Text.Text()[uStart]))
	{
		uStart++;
	}
	while(uEnd > uStart && IsSpace(Text.Text()[uEnd - 1]))
	{
		uEnd--;
	}
	return String(Text.Text() + uStart, uEnd - uStart);
}

static String WordAt(const char *sText, uint uAt)
{
	uint uEnd = uAt;
	while(IsNameChar(sText[uEnd]))
	{
		uEnd++;
	}
	return String(sText + uAt, uEnd - uAt);
}

Declaration::Declaration(const String &All)
{
	this->bFunction = this->bReturns = this->bType = this->bAssigned = this->bNamespace = this->bLanguage = false;
	const char *sAll = All.Text();
	for(uint uAt = 0; sAll[uAt]; )
	{
		const bool bWordStart = IsNameChar(sAll[uAt]) && (!uAt || !IsNameChar(sAll[uAt - 1]));
		const String Word = bWordStart ? WordAt(sAll, uAt) : String();
		uint uNext = uAt + Word.Length();
		while(sAll[uNext] == ' ')
		{
			uNext++;
		}
		if((Word.Is("template") && sAll[uNext] == '<') || (IS_ONE_OF(Word, gAttributes) && !Word.IsEmpty() && sAll[uNext] == '('))
		{
			uAt = PastBrackets(sAll, uNext);
			continue;
		}
		if(sAll[uAt] == '[' && Trimmed(this->Text).IsEmpty())
		{
			uAt = PastBrackets(sAll, uAt);	//[[nodiscard]], or an attribute of C#.
			continue;
		}
		this->Text += Word.IsEmpty() ? String(sAll + uAt, 1) : Word;
		uAt += Word.IsEmpty() ? 1 : Word.Length();
	}
	this->Text = Trimmed(this->Text);

	const char *sText = this->Text.Text();
	this->FirstWord = WordAt(sText, 0);
	this->bLanguage = strncmp(sText, "extern \"", 8) == 0 && IndexOf(sText, '(') < 0;
	uint uOperator = this->Text.Length(), uAngles = 0;
	String Type;
	bool bTypeDone = false;
	for(uint uAt = 0; sText[uAt]; )
	{
		if(IsNameChar(sText[uAt]))
		{
			const String Word = WordAt(sText, uAt);
			if(Word.Is("operator"))
			{
				uOperator = uAt;
				break;
			}
			if(Word.Is("namespace"))
			{
				this->bNamespace = true;
			}
			else if(IS_ONE_OF(Word, gTypeWords))
			{
				this->bType = true;
			}
			else if((this->bType || this->bNamespace) && !uAngles && !bTypeDone && !Word.Is("final") && !Word.Is("sealed"))
			{
				Type = Word;		//The last one before the ":" is the name: a macro can be before it.
			}
			uAt += Word.Length();
			continue;
		}
		const char cChar = sText[uAt];
		uAngles += (cChar == '<') ? 1 : (cChar == '>' && uAngles) ? -1 : 0;
		if(cChar == ':' && sText[uAt + 1] == ':')
		{
			uAt += 2;
			continue;
		}
		bTypeDone = bTypeDone || cChar == ':';
		if(cChar == '=')
		{
			this->bAssigned = true;
			break;
		}
		if(cChar == '(')
		{
			break;
		}
		uAt++;
	}

	//The name of a function is what stands before the first "(". For operator() that is the second one.
	uint uOpen = uOperator;
	if(uOperator < this->Text.Length())
	{
		uOpen += 8;
		while(sText[uOpen] == ' ')
		{
			uOpen++;
		}
		uOpen += (sText[uOpen] == '(') ? 2 : 0;
	}
	else{
		uOpen = 0;
	}
	while(sText[uOpen] && sText[uOpen] != '(')
	{
		uOpen++;
	}
	if(!sText[uOpen] || this->bAssigned)
	{
		this->Name = Type;
		if(this->bAssigned || !this->bType)
		{
			//The word before the "=" or the "[" is the name of a table.
			uint uEnd = 0;
			while(sText[uEnd] && sText[uEnd] != '=' && sText[uEnd] != '[' && sText[uEnd] != '(')
			{
				uEnd++;
			}
			while(uEnd && sText[uEnd - 1] == ' ')
			{
				uEnd--;
			}
			uint uStart = uEnd;
			while(uStart && (IsNameChar(sText[uStart - 1]) || sText[uStart - 1] == ':'))
			{
				uStart--;
			}
			this->Name = (this->bNamespace && !this->bAssigned) ? Type : String(sText + uStart, uEnd - uStart);
		}
		return;
	}
	uint uEnd = uOpen;
	while(uEnd && sText[uEnd - 1] == ' ')
	{
		uEnd--;
	}
	uint uStart = (uOperator < uEnd) ? uOperator : uEnd;
	if(uStart == uEnd)
	{
		while(uStart && IsNameChar(sText[uStart - 1]))
		{
			uStart--;
		}
		if(IS_ONE_OF(String(sText + uStart, uEnd - uStart), gNoFunctions) || sText[uOpen + 1] == '*')
		{
			this->Name = Type;		//"void (*pCall)(int)" is no function.
			return;
		}
	}
	const bool bTilde = uStart && sText[uStart - 1] == '~';
	uStart -= bTilde ? 1 : 0;
	//The classes before it: "List<T>::".
	while(uStart > 2 && sText[uStart - 1] == ':' && sText[uStart - 2] == ':')
	{
		uint uClass = uStart - 2;
		if(sText[uClass - 1] == '>')
		{
			uint uDepth = 0;
			while(uClass)
			{
				uClass--;
				uDepth += (sText[uClass] == '>') ? 1 : 0;
				if(sText[uClass] == '<' && --uDepth == 0)
				{
					break;
				}
			}
		}
		while(uClass && IsNameChar(sText[uClass - 1]))
		{
			uClass--;
		}
		uStart = uClass;
	}
	this->Name = String(sText + uStart, uEnd - uStart);
	this->bFunction = true;
	this->bType = false;
	this->bReturns = uStart > 0 || bTilde;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class SourceReader {
public:
	SourceReader(List<OutlineItem> *pFound) : pFound(pFound) { this->uLine = 1; this->uCommentStart = this->uCommentEnd = 0; }
	void Read(const char *pText, uint uLength);

private:
	class Scope {
	public:
		Scope(void) : bBody(false), bType(false), iItem(NO_ITEM), uBraces(0), uDepth(0) { }
		bool bBody;			//Nothing in it is an item.
		bool bType;
		String Name;		//With those that it is in.
		int iItem;
		uint uBraces;		//Open ones in a body, with its own.
		uint uDepth;		//Of the items in it.
	};
	class State {			//What an #else goes back to.
	public:
		State(void) : uPendingLine(0), uParentheses(0), iNamed(NO_ITEM) { }
		List<Scope> Scopes;
		String Pending;
		uint uPendingLine;
		uint uParentheses;
		int iNamed;			//After "typedef struct { }": the name comes behind it.
	};

	void AddPending(char cChar);
	void ClearPending(void);
	int AddItem(OUTLINEKIND eKind, const Declaration &What, const String &Name);
	String FullName(const String &Name) const;
	void Open(void);
	void Close(void);
	void End(void);
	uint Directive(const char *pText, uint uLength, uint uAt);
	void Comment(uint uFirst, uint uLast, bool bAlone);
	Scope &Top(void) { return this->Now.Scopes[this->Now.Scopes.Count() - 1]; }
	const Scope &Top(void) const { return this->Now.Scopes[this->Now.Scopes.Count() - 1]; }

	List<OutlineItem> *pFound;
	State Now;
	List<State> Branches;
	uint uLine;
	uint uCommentStart;
	uint uCommentEnd;
};

void SourceReader::AddPending(char cChar)
{
	if(IsSpace(cChar))
	{
		if(!this->Now.Pending.IsEmpty() && this->Now.Pending.Last() != ' ')
		{
			this->Now.Pending += ' ';
		}
		return;
	}
	if(this->Now.Pending.IsEmpty())
	{
		this->Now.uPendingLine = this->uLine;
	}
	if(this->Now.Pending.Length() < MAX_PENDING)
	{
		this->Now.Pending += cChar;
	}
}

void SourceReader::ClearPending(void)
{
	this->Now.Pending = "";
	this->Now.uParentheses = 0;
}

//Only comments that stand alone belong to what is after them.
void SourceReader::Comment(uint uFirst, uint uLast, bool bAlone)
{
	if(!bAlone)
	{
		return;
	}
	if(!this->uCommentEnd || uFirst > this->uCommentEnd + 1)
	{
		this->uCommentStart = uFirst;
	}
	this->uCommentEnd = uLast;
}

String SourceReader::FullName(const String &Name) const
{
	const Scope &In = this->Top();
	return In.Name.IsEmpty() ? Name : Name.IsEmpty() ? In.Name : In.Name + "::" + Name;
}

int SourceReader::AddItem(OUTLINEKIND eKind, const Declaration &What, const String &Name)
{
	OutlineItem New;
	New.eKind = eKind;
	New.Name = this->FullName(Name);
	New.Text = (What.Text.Length() > MAX_ITEM_TEXT) ? What.Text.Start(MAX_ITEM_TEXT) + "..." : What.Text;
	New.uDepth = this->Top().uDepth;
	New.uLine = this->Now.uPendingLine;
	New.uEnd = this->uLine;
	New.uComment = (this->uCommentEnd && this->uCommentEnd + 1 == New.uLine) ? this->uCommentStart : New.uLine;
	this->pFound->Add(New);
	return (int)this->pFound->Count() - 1;
}

//"{"
void SourceReader::Open(void)
{
	const Declaration What(this->Now.Pending);
	Scope New;
	New.uDepth = this->Top().uDepth;
	New.Name = this->Top().Name;
	if(What.bLanguage)
	{
	}
	else if(What.bNamespace)
	{
		New.iItem = this->AddItem(OUTLINE_SCOPE, What, What.Name);
		New.Name = this->FullName(What.Name);
		New.uDepth++;
	}
	else if(What.bFunction)
	{
		New.iItem = this->AddItem(OUTLINE_FUNCTION, What, What.Name);
		New.bBody = true;
	}
	else if(What.bAssigned)
	{
		New.iItem = What.Name.IsEmpty() ? NO_ITEM : this->AddItem(OUTLINE_DATA, What, What.Name);
		New.bBody = true;
	}
	else if(What.bType)
	{
		New.iItem = this->AddItem(OUTLINE_SCOPE, What, What.Name);
		New.Name = this->FullName(What.Name);
		New.bType = true;
		New.bBody = What.FirstWord.Is("enum") || strncmp(What.Text.Text(), "typedef enum", 12) == 0;
		New.uDepth++;
	}
	else{
		New.bBody = true;	//A property of C#, or something unknown.
	}
	New.uBraces = 1;
	this->Now.iNamed = NO_ITEM;
	this->Now.Scopes.Add(New);
	this->ClearPending();
}

//"}"
void SourceReader::Close(void)
{
	Scope Closed = this->Top();
	if(this->Now.Scopes.Count() > 1)
	{
		this->Now.Scopes.Remove(this->Now.Scopes.Count() - 1);
	}
	if(Closed.iItem != NO_ITEM)
	{
		OutlineItem &Item = (*this->pFound)[Closed.iItem];
		Item.uEnd = this->uLine;
		this->Now.iNamed = (Item.eKind == OUTLINE_SCOPE && strncmp(Item.Text.Text(), "typedef", 7) == 0) ? Closed.iItem : NO_ITEM;
	}
	this->ClearPending();
}

//";"
void SourceReader::End(void)
{
	const Declaration What(this->Now.Pending);
	const Scope &In = this->Top();
	if(this->Now.iNamed != NO_ITEM)
	{
		const char *sName = this->Now.Pending.Text();
		while(*sName && !IsNameChar(*sName))
		{
			sName++;
		}
		const String Name = WordAt(sName, 0);
		OutlineItem &Item = (*this->pFound)[this->Now.iNamed];
		Item.Name = Name.IsEmpty() ? Item.Name : this->FullName(Name);
		Item.Text += Name.IsEmpty() ? String() : String(" ") + Name;
	}
	else if(What.bFunction && !IS_ONE_OF(What.FirstWord, gNoDeclarations))
	{
		//A call of a macro has nothing before its name, and is no constructor.
		const uint uClass = In.Name.Length(), uName = What.Name.Length();
		const bool bConstructor = In.bType && uClass >= uName && In.Name.From(uClass - uName).Is(What.Name.Text());
		if(What.bReturns || bConstructor)
		{
			(void)this->AddItem(OUTLINE_DECLARATION, What, What.Name);
		}
	}
	this->Now.iNamed = NO_ITEM;
	this->ClearPending();
}

//From the "#" to the end of the line. Returns that place.
uint SourceReader::Directive(const char *pText, uint uLength, uint uAt)
{
	const uint uStart = uAt, uFirstLine = this->uLine;
	while(uAt < uLength && pText[uAt] != '\n')
	{
		if(pText[uAt] == '\\' && uAt + 1 < uLength && (pText[uAt + 1] == '\n' || (pText[uAt + 1] == '\r' && uAt + 2 < uLength && pText[uAt + 2] == '\n')))
		{
			uAt += (pText[uAt + 1] == '\r') ? 2 : 1;
			this->uLine++;
		}
		uAt++;
	}
	const String Line(pText + uStart, uAt - uStart);
	uint uWord = 1;
	while(Line.Text()[uWord] == ' ' || Line.Text()[uWord] == '\t')
	{
		uWord++;
	}
	const String Word = WordAt(Line.Text(), uWord);
	if(Word.Is("if") || Word.Is("ifdef") || Word.Is("ifndef"))
	{
		this->Branches.Add(this->Now);
	}
	else if((Word.Is("else") || Word.Is("elif")) && this->Branches.Count())
	{
		this->Now = this->Branches[this->Branches.Count() - 1];
	}
	else if(Word.Is("endif") && this->Branches.Count())
	{
		this->Branches.Remove(this->Branches.Count() - 1);
	}
	else if(Word.Is("define") && !this->Top().bBody)
	{
		uint uName = uWord + Word.Length();
		while(IsSpace(Line.Text()[uName]))
		{
			uName++;
		}
		const String Name = WordAt(Line.Text(), uName);
		const uint uOpen = uName + Name.Length();
		if(!Name.IsEmpty() && Line.Text()[uOpen] == '(')
		{
			OutlineItem New;
			New.eKind = OUTLINE_DATA;
			New.Name = Name;
			New.Text = Line.Start(PastBrackets(Line.Text(), uOpen));
			New.uDepth = this->Top().uDepth;
			New.uLine = uFirstLine;
			New.uEnd = this->uLine;
			New.uComment = (this->uCommentEnd && this->uCommentEnd + 1 == uFirstLine) ? this->uCommentStart : uFirstLine;
			this->pFound->Add(New);
		}
	}
	return uAt;
}

void SourceReader::Read(const char *pText, uint uLength)
{
	this->Now.Scopes.Add(Scope());
	bool bLineStart = true;		//Only spaces came before in this line.
	for(uint uAt = 0; uAt < uLength; uAt++)
	{
		const char cChar = pText[uAt];
		const char cNext = (uAt + 1 < uLength) ? pText[uAt + 1] : '\0';
		if(cChar == '\n')
		{
			if(!this->Top().bBody)
			{
				this->AddPending(' ');
			}
			this->uLine++;
			bLineStart = true;
			continue;
		}
		if(cChar == '#' && bLineStart)
		{
			uAt = this->Directive(pText, uLength, uAt) - 1;
			continue;
		}
		const bool bWasStart = bLineStart;
		bLineStart = bLineStart && IsSpace(cChar);
		if(cChar == '/' && (cNext == '/' || cNext == '*'))
		{
			const uint uFirst = this->uLine;
			for(uAt += 2; uAt < uLength; uAt++)
			{
				if(cNext == '/' && pText[uAt] == '\n')
				{
					uAt--;		//The line end is one for the others too.
					break;
				}
				this->uLine += (pText[uAt] == '\n') ? 1 : 0;
				if(cNext == '*' && pText[uAt] == '*' && uAt + 1 < uLength && pText[uAt + 1] == '/')
				{
					uAt++;
					break;
				}
			}
			this->Comment(uFirst, this->uLine, bWasStart);
			if(!this->Top().bBody)
			{
				this->AddPending(' ');
			}
			bLineStart = bWasStart;
			continue;
		}
		if(cChar == '"' || (cChar == '\'' && !(uAt && IsNameChar(pText[uAt - 1]))))
		{
			//A quote in a number, like 1'000, is no text.
			const uint uStart = uAt;
			for(uAt++; uAt < uLength && pText[uAt] != cChar && pText[uAt] != '\n'; uAt++)
			{
				uAt += (pText[uAt] == '\\') ? 1 : 0;
			}
			for(uint uCopy = uStart; uCopy <= uAt && uCopy < uLength && !this->Top().bBody && pText[uCopy] != '\n'; uCopy++)
			{
				//A bracket in a text is none.
				this->AddPending((IndexOf("(){}<>[]=;:", pText[uCopy]) >= 0) ? '.' : pText[uCopy]);
			}
			uAt -= (uAt < uLength && pText[uAt] == '\n') ? 1 : 0;
			continue;
		}
		Scope &In = this->Top();
		if(In.bBody)
		{
			In.uBraces += (cChar == '{') ? 1 : 0;
			if(cChar == '}' && --In.uBraces == 0)
			{
				this->Close();
			}
			continue;
		}
		if(cChar == '(' || cChar == ')')
		{
			this->Now.uParentheses += (cChar == '(') ? 1 : this->Now.uParentheses ? -1 : 0;
		}
		else if(cChar == '{')
		{
			this->Open();
			continue;
		}
		else if(cChar == '}')
		{
			this->Close();
			continue;
		}
		else if(cChar == ';' && !this->Now.uParentheses)
		{
			this->End();
			continue;
		}
		else if(cChar == ':' && cNext != ':' && this->Now.Pending.Last() != ':')
		{
			if(IS_ONE_OF(Trimmed(this->Now.Pending), gLabels))
			{
				this->ClearPending();
				continue;
			}
		}
		this->AddPending(cChar);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint CountLines(const char *pText, uint uLength)
{
	uint uLines = 0;
	for(uint uAt = 0; uAt < uLength; uAt++)
	{
		uLines += (pText[uAt] == '\n') ? 1 : 0;
	}
	return uLines + ((uLength && pText[uLength - 1] != '\n') ? 1 : 0);
}

//The next line without its end. False after the last one.
static bool NextLine(const char *pText, uint uLength, uint *puAt, String *pLine)
{
	if(*puAt >= uLength)
	{
		return false;
	}
	uint uEnd = *puAt;
	while(uEnd < uLength && pText[uEnd] != '\n')
	{
		uEnd++;
	}
	*pLine = String(pText + *puAt, uEnd - *puAt - ((uEnd > *puAt && pText[uEnd - 1] == '\r') ? 1 : 0));
	*puAt = uEnd + 1;
	return true;
}

//A heading ends before the next one that is not below it.
void Outline::ReadDocument(const char *pText, uint uLength)
{
	bool bCode = false;
	uint uAt = 0;
	String Line;
	for(uint uLine = 1; NextLine(pText, uLength, &uAt, &Line); uLine++)
	{
		const char *sLine = Line.Text();
		if(strncmp(sLine, "```", 3) == 0 || strncmp(sLine, "~~~", 3) == 0)
		{
			bCode = !bCode;
		}
		uint uLevel = 0;
		while(sLine[uLevel] == '#')
		{
			uLevel++;
		}
		if(bCode || !uLevel || uLevel > 6 || sLine[uLevel] != ' ')
		{
			continue;
		}
		OutlineItem New;
		New.eKind = OUTLINE_HEADING;
		New.Text = Line;
		New.Name = Trimmed(Line.From(uLevel));
		New.uDepth = uLevel - 1;
		New.uLine = New.uComment = uLine;
		this->Found.Add(New);
	}
	for(uint uItem = 0; uItem < this->Found.Count(); uItem++)
	{
		uint uNext = uItem + 1;
		while(uNext < this->Found.Count() && this->Found[uNext].uDepth > this->Found[uItem].uDepth)
		{
			uNext++;
		}
		this->Found[uItem].uEnd = (uNext < this->Found.Count()) ? this->Found[uNext].uLine - 1 : this->uLines;
	}
}

//"Name:" of an assembly file, ":Name" of a batch file.
void Outline::ReadLabels(const char *pText, uint uLength, bool bBatch)
{
	uint uAt = 0;
	String Line;
	for(uint uLine = 1; NextLine(pText, uLength, &uAt, &Line); uLine++)
	{
		const char *sLine = Line.Text();
		const String Name = WordAt(sLine, bBatch ? 1 : 0);
		if(Name.IsEmpty() || (bBatch ? sLine[0] != ':' : sLine[Name.Length()] != ':'))
		{
			continue;
		}
		if(this->Found.Count())
		{
			this->Found[this->Found.Count() - 1].uEnd = uLine - 1;
		}
		OutlineItem New;
		New.eKind = OUTLINE_LABEL;
		New.Name = Name;
		New.Text = Trimmed(Line);
		New.uLine = New.uComment = uLine;
		New.uEnd = this->uLines;
		this->Found.Add(New);
	}
}

bool Outline::Read(const char *sPath, const char *pText, uint uLength)
{
	static const char * const gSources[] = { ".c", ".cc", ".cpp", ".cxx", ".h", ".hh", ".hpp", ".hxx", ".inl", ".cs", ".java" };
	const String Extension = Files::Extension(sPath);
	this->Found.Clear();
	this->uLines = CountLines(pText, uLength);
	for(uint uKind = 0; uKind < sizeof(gSources) / sizeof(gSources[0]); uKind++)
	{
		if(Extension.IsSameName(gSources[uKind]))
		{
			SourceReader Reader(&this->Found);
			Reader.Read(pText, uLength);
			return true;
		}
	}
	if(Extension.IsSameName(".md"))
	{
		this->ReadDocument(pText, uLength);
		return true;
	}
	const bool bBatch = Extension.IsSameName(".bat") || Extension.IsSameName(".cmd");
	if(bBatch || Extension.IsSameName(".s") || Extension.IsSameName(".asm"))
	{
		this->ReadLabels(pText, uLength, bBatch);
		return true;
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
