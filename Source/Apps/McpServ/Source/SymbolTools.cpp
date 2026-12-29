////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MCPSERV_SYMBOLTOOLS_CPP_
#define _MCPSERV_SYMBOLTOOLS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Tools that know C and C++ like a compiler: where something is defined and used, and what is wrong in a file. See CodeSession.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"

#include "Common/BuildTools/Files.h"
#include "CodeSession.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define DEFAULT_RESULTS		100
#define MAX_RESULTS			1000
#define MAX_LINE			200u		//Of a line of code in an answer.
#define MAX_TRIES			40			//Places in a file that are tried for a name that only this file knows.
#define MAX_WORDS			300u		//Different ones in the files that list_symbols asks for.
#define MAX_DIFFERENT		10			//Things with the same name.

//What the tools were asked for.
class Wanted {
public:
	bool Read(ToolCall *pCall);
	bool Fits(const CodeSymbol &Symbol) const;

	char sPath[APPLICATION_MAX_PATH];
	String Name;			//Without its class.
	String Container;		//Empty if it was not said.
	String Word;			//What is in the files: without "~".
	int iLine;				//From 0, -1 if it was not said.
};

bool Wanted::Read(ToolCall *pCall)
{
	if(!pCall->Path("path", this->sPath))
	{
		return false;
	}
	String All(pCall->CleanText("name"));
	if(All.Length() > 2 && All.From(All.Length() - 2).Is("()"))
	{
		All = All.Start(All.Length() - 2);
	}
	int iColons = -1;
	for(uint uAt = 0; uAt + 1 < All.Length(); uAt++)
	{
		iColons = (strncmp(All.Text() + uAt, "::", 2) == 0) ? (int)uAt : iColons;
	}
	this->Name = (iColons < 0) ? All : All.From(iColons + 2);
	this->Container = (iColons < 0) ? String() : All.Start(iColons);
	this->Word = (this->Name.Text()[0] == '~') ? this->Name.From(1) : (strncmp(this->Name.Text(), "operator", 8) == 0) ? String("operator") : this->Name;
	this->iLine = pCall->Number("line", 0) - 1;
	if(this->Word.IsEmpty() || IndexOf(this->Word.Text(), ' ') >= 0)
	{
		return pCall->Fail("name has to be one name, like OnHello or MainForm::OnHello.");
	}
	return true;
}

//"Load" and "Document::Load" both fit to Editor::Document::Load.
bool Wanted::Fits(const CodeSymbol &Symbol) const
{
	const int iArguments = (this->Word.Is("operator")) ? -1 : IndexOf(Symbol.Name.Text(), '<');
	const String Its = (iArguments > 0) ? Symbol.Name.Start(iArguments) : Symbol.Name;
	const uint uIn = Symbol.Container.Length(), uWanted = this->Container.Length();
	if(!Its.Is(this->Name.Text()) || uIn < uWanted)
	{
		return false;
	}
	return !uWanted || (Symbol.Container.From(uIn - uWanted).Is(this->Container.Text()) && (uIn == uWanted || Symbol.Container.Text()[uIn - uWanted - 1] == ':'));
}

static const char *KindName(int iKind)
{
	switch(iKind)
	{
		case 3:		return "namespace";
		case 5:		return "class";
		case 6:		return "method";
		case 7:		return "property";
		case 8:		return "field";
		case 9:		return "constructor";
		case 10:	return "enum";
		case 11:	return "interface";
		case 12:	return "function";
		case 13:	return "variable";
		case 14:	return "constant";
		case 15:	return "macro";
		case 22:	return "enum value";
		case 23:	return "struct";
		case 25:	return "operator";
		case 26:	return "type";
		default:	return "";
	}
}

static bool IsSamePlace(const CodePlace &One, const CodePlace &Other)
{
	return One.iLine == Other.iLine && One.Path.IsSameName(Other.Path.Text());
}

static void PrintPlace(ToolCall *pCall, CodeSession *pCode, const char *sBefore, const CodePlace &Place)
{
	const String Line = pCode->LineOf(Place);
	pCall->Print("%s%s:%d: ", sBefore, Place.Path.Text(), Place.iLine + 1);
	pCall->AddUTF8(Line.Text(), (Line.Length() > MAX_LINE) ? MAX_LINE : Line.Length());
	pCall->Print((Line.Length() > MAX_LINE) ? "...\n" : "\n");
}

static void PrintLeft(ToolCall *pCall, uint uLeft)
{
	if(uLeft)
	{
		pCall->Print("[%u files with this text were not read in time, so something can be missing. Ask again: it continues with them. A smaller directory is faster]\n", uLeft);
	}
}

static uint MaxResults(const ToolCall *pCall)
{
	const int iMax = pCall->Number("max_results", DEFAULT_RESULTS);
	return (iMax < 1) ? 1 : (iMax > MAX_RESULTS) ? MAX_RESULTS : (uint)iMax;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The name in one file: in the line that was said, or the first place where it means something.
static bool FindInFile(CodeSession *pCode, const Wanted &What, CodeSymbol *pOut)
{
	TextFile Source;
	ToolCall Quiet(NULL, NULL);
	if(!Source.Load(&Quiet, What.sPath))
	{
		return false;
	}
	const char *pText = Source.Text();
	int iLine = 0, iTries = 0;
	uint uLineStart = 0, uSeen = 0;
	for(int iAt = pCode->FindWord(pText, Source.Length(), What.Word, 0); iAt >= 0 && iTries < MAX_TRIES;
		iAt = pCode->FindWord(pText, Source.Length(), What.Word, (uint)iAt + 1))
	{
		for(; uSeen < (uint)iAt; uSeen++)
		{
			if(pText[uSeen] == '\n')
			{
				iLine++;
				uLineStart = uSeen + 1;
			}
		}
		if(What.iLine >= 0 && What.iLine != iLine)
		{
			continue;
		}
		iTries++;
		CodePlace Place;
		CodeSymbol Symbol;
		Place.Path = What.sPath;
		Place.iLine = iLine;
		Place.iColumn = iAt - (int)uLineStart;
		if(!pCode->SymbolAt(Place, &Symbol))
		{
			continue;
		}
		Symbol.Name = Symbol.Name.IsEmpty() ? What.Name : Symbol.Name;	//A macro.
		if(What.Fits(Symbol))
		{
			*pOut = Symbol;
			return true;
		}
	}
	return false;
}

//Everything that has this name. The place of each is its definition, when that is in a file of the project. False after Fail().
static bool FindSymbols(ToolCall *pCall, CodeSession *pCode, Wanted *pWhat, List<CodeSymbol> *pOut, uint *puLeft)
{
	CodeSymbol InFile;
	bool bInFile = false;
	if(pWhat->iLine >= 0)
	{
		bInFile = FindInFile(pCode, *pWhat, &InFile);
		if(!bInFile)
		{
			return pCall->Fail("%s does not mean anything in line %d of %s. check_file says if something is wrong there.", pWhat->Name.Text(), pWhat->iLine + 1, pWhat->sPath);
		}
		pWhat->Container = InFile.Container;
	}
	*puLeft = pCode->Index(pWhat->Word, true);
	List<CodeSymbol> All;
	(void)pCode->Symbols(pWhat->Name, &All);
	for(uint uSymbol = 0; uSymbol < All.Count(); uSymbol++)
	{
		bool bNew = pWhat->Fits(All[uSymbol]) && (!bInFile || InFile.Container.Is(All[uSymbol].Container.Text()));
		for(uint uOther = 0; uOther < pOut->Count() && bNew; uOther++)
		{
			bNew = !IsSamePlace((*pOut)[uOther].Place, All[uSymbol].Place);
		}
		if(bNew)
		{
			pOut->Add(All[uSymbol]);
		}
	}
	//"Document" is the class. Its constructors are Document::Document.
	List<CodeSymbol> Classes;
	for(uint uSymbol = 0; uSymbol < pOut->Count() && !bInFile; uSymbol++)
	{
		const String &In = (*pOut)[uSymbol].Container;
		const uint uIn = In.Length(), uName = pWhat->Name.Length();
		const bool bConstructor = uIn >= uName && In.From(uIn - uName).Is(pWhat->Name.Text()) && (uIn == uName || In.Text()[uIn - uName - 1] == ':');
		if(!bConstructor)
		{
			Classes.Add((*pOut)[uSymbol]);
		}
	}
	if(Classes.Count() && pWhat->Container.IsEmpty())
	{
		*pOut = Classes;
	}
	//With a line, only this one, also of several with other parameters. When its definition is not known in the file, all of them stay.
	bool bExact = false;
	if(bInFile && pOut->Count() > 1 && !InFile.Declared.Path.IsEmpty())
	{
		for(uint uSymbol = 0; uSymbol < pOut->Count(); uSymbol++)
		{
			CodeSymbol About;
			if(pCode->SymbolAt((*pOut)[uSymbol].Place, &About) && IsSamePlace(About.Declared, InFile.Declared))
			{
				InFile.Place = (*pOut)[uSymbol].Place;
				InFile.iKind = (*pOut)[uSymbol].iKind;
			}
		}
	}
	for(uint uSymbol = 0; uSymbol < pOut->Count() && bInFile; uSymbol++)
	{
		bExact = bExact || IsSamePlace((*pOut)[uSymbol].Place, InFile.Place);
	}
	if(bInFile && (bExact || !pOut->Count()))	//A local variable is not in the list.
	{
		pOut->Clear();
		pOut->Add(InFile);
	}
	SYSFILEINFO Info;
	if(!pOut->Count() && FileSystem::GetFileInfo(pWhat->sPath, &Info) && !(Info.uAttributes & FILEATTRIB_DIRECTORY)
		&& Project::KindOf(pWhat->sPath) != FILEKIND_OTHER && FindInFile(pCode, *pWhat, &InFile))
	{
		pOut->Add(InFile);
	}
	if(!pOut->Count())
	{
		(void)pCall->Fail("Nothing is called %s%s%s in the %u source files that belong to %s. list_symbols finds a part of a name, search_files any text.\n",
			pWhat->Container.Text(), pWhat->Container.IsEmpty() ? "" : "::", pWhat->Name.Text(), pCode->AllFiles().Count(), pWhat->sPath);
		PrintLeft(pCall, *puLeft);
		return false;
	}
	return true;
}

static bool DefineOne(ToolCall *pCall, CodeSession *pCode)
{
	Wanted What;
	List<CodeSymbol> Symbols;
	uint uLeft;
	if(!What.Read(pCall) || !pCode->Use(pCall, What.sPath) || !FindSymbols(pCall, pCode, &What, &Symbols, &uLeft))
	{
		return false;
	}
	for(uint uSymbol = 0; uSymbol < Symbols.Count() && uSymbol < MAX_DIFFERENT; uSymbol++)
	{
		CodeSymbol &Symbol = Symbols[uSymbol];
		CodeSymbol About;
		if(Symbol.Declared.Path.IsEmpty() && pCode->SymbolAt(Symbol.Place, &About))
		{
			Symbol.Declared = About.Declared;
		}
		pCall->Print("%s%s%s%s\n", uSymbol ? "\n" : "", Symbol.FullName().Text(), *KindName(Symbol.iKind) ? ", " : "", KindName(Symbol.iKind));
		PrintPlace(pCall, pCode, "  ", Symbol.Place);
		if(!Symbol.Declared.Path.IsEmpty() && !IsSamePlace(Symbol.Declared, Symbol.Place))
		{
			PrintPlace(pCall, pCode, "  declared in ", Symbol.Declared);
		}
	}
	if(Symbols.Count() > MAX_DIFFERENT)
	{
		pCall->Print("[and %u more: say the class, like Document::%s]\n", Symbols.Count() - MAX_DIFFERENT, What.Name.Text());
	}
	PrintLeft(pCall, uLeft);
	return true;
}

static int ComparePlaces(const CodePlace &One, const CodePlace &Other)
{
	const int iPath = One.Path.IsSameName(Other.Path.Text()) ? 0 : strcmp(One.Path.Text(), Other.Path.Text());
	return iPath ? iPath : (One.iLine != Other.iLine) ? One.iLine - Other.iLine : One.iColumn - Other.iColumn;
}

static bool FindUses(ToolCall *pCall, CodeSession *pCode)
{
	Wanted What;
	List<CodeSymbol> Symbols;
	uint uLeft;
	if(!What.Read(pCall) || !pCode->Use(pCall, What.sPath) || !FindSymbols(pCall, pCode, &What, &Symbols, &uLeft))
	{
		return false;
	}
	bool bOneName = true;	//Functions that only have other parameters are one answer.
	for(uint uSymbol = 1; uSymbol < Symbols.Count(); uSymbol++)
	{
		bOneName = bOneName && Symbols[uSymbol].Container.Is(Symbols[0].Container.Text());
	}
	if(!bOneName)
	{
		(void)pCall->Fail("%u things are called %s. Say which one, like Document::%s, or with path and line:\n", Symbols.Count(), What.Name.Text(), What.Name.Text());
		for(uint uSymbol = 0; uSymbol < Symbols.Count() && uSymbol < MAX_DIFFERENT; uSymbol++)
		{
			pCall->Print("%s, ", Symbols[uSymbol].FullName().Text());
			PrintPlace(pCall, pCode, "", Symbols[uSymbol].Place);
		}
		return false;
	}
	List<CodePlace> Found;
	for(uint uSymbol = 0; uSymbol < Symbols.Count(); uSymbol++)
	{
		(void)pCode->References(Symbols[uSymbol].Place, &Found);
	}
	//In the order of the files, each line once.
	List<CodePlace> Sorted;
	const uint uMax = MaxResults(pCall);
	uint uLines = 0, uFiles = 0;
	for(;;)
	{
		int iBest = -1;
		for(uint uPlace = 0; uPlace < Found.Count(); uPlace++)
		{
			if((!Sorted.Count() || (ComparePlaces(Found[uPlace], Sorted[Sorted.Count() - 1]) > 0 && !IsSamePlace(Found[uPlace], Sorted[Sorted.Count() - 1])))
				&& (iBest < 0 || ComparePlaces(Found[uPlace], Found[iBest]) < 0))
			{
				iBest = (int)uPlace;
			}
		}
		if(iBest < 0)
		{
			break;
		}
		uLines++;
		uFiles += (!Sorted.Count() || !Sorted[Sorted.Count() - 1].Path.IsSameName(Found[iBest].Path.Text())) ? 1 : 0;
		Sorted.Add(Found[iBest]);
	}
	if(!uLines)
	{
		pCall->Print("%s is used nowhere.\n", Symbols[0].FullName().Text());
	}
	else{
		pCall->Print("%s is in %u lines of %u files:\n", Symbols[0].FullName().Text(), uLines, uFiles);
	}
	for(uint uPlace = 0; uPlace < Sorted.Count() && uPlace < uMax; uPlace++)
	{
		PrintPlace(pCall, pCode, "", Sorted[uPlace]);
	}
	if(uLines > uMax)
	{
		pCall->Print("[and %u more: max_results]\n", uLines - uMax);
	}
	PrintLeft(pCall, uLeft);
	return true;
}

static bool ListNames(ToolCall *pCall, CodeSession *pCode)
{
	char sPath[APPLICATION_MAX_PATH];
	const String Query(pCall->CleanText("query"));
	if(Query.IsEmpty())
	{
		return pCall->Fail("query is empty. outline_file has all names of one file.");
	}
	if(!pCall->Path("path", sPath) || !pCode->Use(pCall, sPath))
	{
		return false;
	}
	const uint uLeft = pCode->Index(Query, false);
	//clangd is content when the letters are somewhere in the name, but does not look in the middle of its words. So it is asked for the best ones, and then for
	//	each word that is in the files.
	List<String> Words;
	List<CodeSymbol> Found;
	Words.Add(Query);
	pCode->WordsWith(Query, MAX_WORDS, &Words);
	const uint uMax = MaxResults(pCall);
	for(uint uWord = 0; uWord < Words.Count() && Found.Count() < MAX_RESULTS; uWord++)
	{
		List<CodeSymbol> Symbols;
		(void)pCode->Symbols(Words[uWord], &Symbols, !uWord);
		for(uint uSymbol = 0; uSymbol < Symbols.Count(); uSymbol++)
		{
			const CodeSymbol &Symbol = Symbols[uSymbol];
			bool bNew = ContainsText(Symbol.Name.Text(), Query.Text());
			for(uint uOther = 0; uOther < Found.Count() && bNew; uOther++)
			{
				bNew = !IsSamePlace(Found[uOther].Place, Symbol.Place) || !Found[uOther].Name.Is(Symbol.Name.Text());
			}
			if(bNew)
			{
				Found.Add(Symbol);
			}
		}
	}
	//Those of the project first, then those of the headers that it uses.
	uint uPrinted = 0;
	for(int iOwn = 1; iOwn >= 0; iOwn--)
	{
		for(uint uSymbol = 0; uSymbol < Found.Count(); uSymbol++)
		{
			if(pCode->IsOwn(Found[uSymbol].Place.Path) == (iOwn != 0) && uPrinted++ < uMax)
			{
				pCall->Print("%-11s %s  ", KindName(Found[uSymbol].iKind), Found[uSymbol].FullName().Text());
				PrintPlace(pCall, pCode, "", Found[uSymbol].Place);
			}
		}
	}
	if(uPrinted > uMax)
	{
		pCall->Print("[and %u more: max_results]\n", uPrinted - uMax);
	}
	if(!uPrinted)
	{
		pCall->Print("Nothing has a name with %s in the %u source files that belong to %s.\n", Query.Text(), pCode->AllFiles().Count(), sPath);
	}
	PrintLeft(pCall, uLeft);
	return true;
}

static void PrintProblem(ToolCall *pCall, CodeSession *pCode, const String &Path, const CodeProblem &Problem)
{
	CodePlace Place;
	Place.Path = Path;
	Place.iLine = Problem.iLine;
	const String Line = pCode->LineOf(Place);
	pCall->Print("%s:%d:%d: %s: ", Path.Text(), Problem.iLine + 1, Problem.iColumn + 1, Problem.bError ? "error" : "warning");
	pCall->AddText(Problem.Text.Text());
	pCall->Print("\n    ");
	pCall->AddUTF8(Line.Text(), (Line.Length() > MAX_LINE) ? MAX_LINE : Line.Length());
	pCall->Print("\n");
	if(!Problem.Note.IsEmpty())
	{
		//"A.h:10:7:" and "note: ..." are two lines there.
		String Note;
		for(const char *sText = Problem.Note.Text(); *sText; sText++)
		{
			Note += (*sText != '\n') ? String(sText, 1) : (strncmp(sText + 1, "note:", 5) == 0) ? String(" ") : String("\n  ");
		}
		pCall->Print("  ");
		pCall->AddText(Note.Text());
		pCall->Print("\n");
	}
}

static bool CheckFiles(ToolCall *pCall, CodeSession *pCode)
{
	char sPath[APPLICATION_MAX_PATH];
	if(!pCall->Path("path", sPath) || !pCode->Use(pCall, sPath))
	{
		return false;
	}
	List<String> Paths;
	SYSFILEINFO Info;
	const bool bFile = strlen(sPath) > 3 && FileSystem::GetFileInfo(sPath, &Info) && !(Info.uAttributes & FILEATTRIB_DIRECTORY);
	const FILEKIND eOnly = bFile ? Project::KindOf(sPath) : FILEKIND_OTHER;
	if(eOnly == FILEKIND_CPP || eOnly == FILEKIND_C || eOnly == FILEKIND_HEADER)
	{
		Paths.Add(sPath);
	}
	else if(bFile && !Files::Extension(sPath).IsSameName(PROJECT_EXTENSION))
	{
		return pCall->Fail("This works for C and C++ files, for a directory with them, and for a .vdproj file.");
	}
	for(uint uFile = 0; uFile < pCode->AllFiles().Count() && eOnly == FILEKIND_OTHER; uFile++)
	{
		if(Project::IsCompiled(Project::KindOf(pCode->AllFiles()[uFile])))
		{
			Paths.Add(pCode->AllFiles()[uFile]);
		}
	}
	if(!Paths.Count())
	{
		return pCall->Fail("There are no C or C++ files in %s.", sPath);
	}
	List<CodeSession::Checked> Results;
	pCode->Check(Paths, &Results);
	const uint uMax = MaxResults(pCall);
	uint uErrors = 0, uWarnings = 0, uLeft = 0;
	for(uint uFile = 0; uFile < Results.Count(); uFile++)
	{
		uLeft += Results[uFile].bDone ? 0 : 1;
		for(uint uProblem = 0; uProblem < Results[uFile].Problems.Count(); uProblem++)
		{
			const CodeProblem &Problem = Results[uFile].Problems[uProblem];
			(Problem.bError ? uErrors : uWarnings)++;
			if(uErrors + uWarnings <= uMax)
			{
				PrintProblem(pCall, pCode, Paths[uFile], Problem);
			}
		}
	}
	if(uLeft == Paths.Count())
	{
		return pCall->Fail("clangd did not finish %s. Try it again, or build it.", (uLeft == 1) ? "this file" : "these files");
	}
	pCall->Print("%u errors and %u warnings in %u files.\n", uErrors, uWarnings, Paths.Count() - uLeft);
	if(uLeft)
	{
		pCall->Print("[%u other files were not finished in time: check a smaller directory]\n", uLeft);
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool WithSession(ToolCall *pCall, bool (*pRun)(ToolCall *pCall, CodeSession *pCode))
{
	CodeSession *pCode = CodeSession::Lock(pCall);
	const bool bOK = pCode && pRun(pCall, pCode);
	CodeSession::Unlock();
	return bOK;
}

static bool FindDefinition(ToolCall *pCall) { return WithSession(pCall, DefineOne); }
static bool FindReferences(ToolCall *pCall) { return WithSession(pCall, FindUses); }
static bool ListSymbols(ToolCall *pCall) { return WithSession(pCall, ListNames); }
static bool CheckFile(ToolCall *pCall) { return WithSession(pCall, CheckFiles); }

#define END					{ NULL, PARAMETER_TEXT, false, NULL, NULL, NULL }
#define SCOPE_PARAMETER		{ "path", PARAMETER_TEXT, true, "A file: its whole project is searched. Or a .vdproj file, or a directory for only what is in it.", NULL, NULL }
#define NAME_PARAMETER		{ "name", PARAMETER_TEXT, true, "Like OnHello or MainForm::OnHello.", NULL, NULL }
#define LINE_PARAMETER		{ "line", PARAMETER_NUMBER, false, "Where the name is in the file of path, for one of several with this name or a local variable.", NULL, NULL }
#define MAX_PARAMETER		{ "max_results", PARAMETER_NUMBER, false, "Default 100.", NULL, NULL }

static const TOOLPARAMETER gDefinitionParameters[] = { NAME_PARAMETER, SCOPE_PARAMETER, LINE_PARAMETER, END };
static const TOOLPARAMETER gReferencesParameters[] = { NAME_PARAMETER, SCOPE_PARAMETER, LINE_PARAMETER, MAX_PARAMETER, END };
static const TOOLPARAMETER gSymbolsParameters[] = {
	{ "query", PARAMETER_TEXT, true, "A part of the name.", NULL, NULL }, SCOPE_PARAMETER, MAX_PARAMETER, END };
static const TOOLPARAMETER gCheckParameters[] = {
	{ "path", PARAMETER_TEXT, true, "A C or C++ file, or all in a directory or of a .vdproj file.", NULL, NULL }, MAX_PARAMETER, END };

static const TOOL gTools[] = {
	{ "find_definition", TOOL_READS, "Where a class, function, variable or macro of C or C++ is defined and declared, as the compiler sees it, also in the headers of the SDK. "
		"The first question about a project can take some seconds.", gDefinitionParameters, FindDefinition },
	{ "find_references", TOOL_READS, "Every line where a class, function, variable or macro of C or C++ is used. Others with the same name, comments and texts are not in it. Use it "
		"before you change or rename something.", gReferencesParameters, FindReferences },
	{ "list_symbols", TOOL_READS, "Finds classes, functions, variables and macros of a C or C++ project by a part of their name.", gSymbolsParameters, ListSymbols },
	{ "check_file", TOOL_READS, "The errors and warnings of a C or C++ file without building it. Use it after an edit. What a form or Resources.yaml makes has to be there: vdbuild "
		"makes it.", gCheckParameters, CheckFile }
};

extern const TOOLLIST gSymbolTools = TOOL_LIST(gTools);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
