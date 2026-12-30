////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MCPSERV_FILETOOLS_CPP_
#define _MCPSERV_FILETOOLS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Tools for files. Text is UTF-8 on both sides, and other bytes are taken as Windows-1252. The line ends of a file stay as they are.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/sprintf.H"
#include "Common/Application/API/Preferences.h"

#include "Common/Text/Regex.h"
#include "TextEdit.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_SEARCHED		(16ull * 1024 * 1024)	//Larger files are no text that somebody wrote.
#define DEFAULT_LINES		1000
#define DEFAULT_MATCHES		100
#define DEFAULT_ENTRIES		500
#define MAX_LINE			300			//Characters of a line with a match.
#define SEARCH_TIME			60000		//Milliseconds.
#define MAX_CONTEXT			10			//Lines around a match.
#define MAX_FILES			20			//Of one read_file or edit_files.
#define NOT_FOUND			0xFFFFFFFFu

void MakeDirectories(const char *sFile);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//One file, or one of several.
static bool ReadLines(ToolCall *pCall, const char *sPath, int iFirst, int iCount, bool bNumbers)
{
	TextFile Source;
	if(!Source.Load(pCall, sPath))
	{
		return false;
	}
	TextFile::Remember(sPath, Source.Text(), Source.Length());
	const char *pFileEnd = Source.Text() + Source.Length();
	uint uLine = 1, uLast = 0;
	for(const char *pLine = Source.Text(); pLine < pFileEnd; uLine++)
	{
		const char *pEnd = pLine;
		while(pEnd < pFileEnd && *pEnd != '\n')
		{
			pEnd++;
		}
		const bool bReturn = pEnd > pLine && pEnd[-1] == '\r';
		if((int)uLine >= iFirst && (int)uLine - iFirst < iCount)
		{
			if(bNumbers)
			{
				pCall->Print("%5u  ", uLine);
			}
			pCall->AddUTF8(pLine, (uint)(pEnd - pLine) - (bReturn ? 1 : 0));
			pCall->AddUTF8("\n", 1);
			uLast = uLine;
		}
		pLine = pEnd + 1;
	}
	uLine--;
	if(!uLine)
	{
		pCall->Print("[the file is empty]");
	}
	else if(!uLast)
	{
		return pCall->Fail("%s only has %u lines.", sPath, uLine);
	}
	else if(uLast < uLine || iFirst > 1)
	{
		pCall->Print("[lines %d to %u of %u]", (iFirst < 1) ? 1 : iFirst, uLast, uLine);
	}
	if(Source.HasReturns())
	{
		pCall->Print("[line ends are CRLF]");
	}
	return true;
}

static bool ReadFiles(ToolCall *pCall)
{
	const int iFirst = pCall->Number("first_line", 1), iCount = pCall->Number("line_count", DEFAULT_LINES);
	const bool bNumbers = pCall->Bool("line_numbers");
	const DataNode *pPaths = pCall->List("paths");
	char sPath[APPLICATION_MAX_PATH];
	if(pCall->Has("path") == (pPaths != NULL))
	{
		return pCall->Fail("read_file needs either \"path\" for one file, or \"paths\" for several.");
	}
	if(!pPaths)
	{
		return pCall->Path("path", sPath) && ReadLines(pCall, sPath, iFirst, iCount, bNumbers);
	}
	if(pPaths->Count() < 1 || pPaths->Count() > MAX_FILES)
	{
		return pCall->Fail("\"paths\" can have 1 to %d files.", MAX_FILES);
	}
	//One that can not be read does not matter for the others.
	bool bAny = false;
	for(const DataNode *pPath = pPaths->First(); pPath; pPath = pPath->Next())
	{
		if(pCall->ToPath(pPath->Text() ? pPath->Text() : "", "paths", sPath))
		{
			pCall->Print("===== %s =====\n", sPath);
			bAny = ReadLines(pCall, sPath, iFirst, iCount, bNumbers) || bAny;
		}
		pCall->Print("\n\n");
	}
	return bAny;
}

static bool WriteOne(ToolCall *pCall)
{
	char sPath[APPLICATION_MAX_PATH];
	if(!pCall->Path("path", sPath))
	{
		return false;
	}
	SYSFILEINFO Info;
	const bool bThere = FileSystem::GetFileInfo(sPath, &Info);
	if(bThere && (Info.uAttributes & FILEATTRIB_DIRECTORY))
	{
		return pCall->Fail("%s is a directory.", sPath);
	}
	TextFile Old;
	ToolCall Quiet(NULL, NULL);		//When the old one is no text, or too large, it is only replaced.
	const bool bText = bThere && Old.Load(&Quiet, sPath) && Old.Length() > 0;
	const bool bAppend = pCall->Bool("append") && bThere;
	if(bText && !bAppend && TextFile::IsOther(sPath, Old.Text(), Old.Length()))
	{
		return pCall->Fail("%s has changed since you read or wrote it, so somebody else works on it too. Nothing was written: read it again, and put your changes into "
			"what is there now.", sPath);
	}
	TextBuffer New;
	const char *sText = pCall->Text("content");
	const bool bEnds = bText && IndexOf(Old.Text(), '\n') >= 0;
	if(bEnds)
	{
		TextFile::AddWithEnds(&New, sText, Old.HasReturns());
	}
	else{
		New.Add(sText);
	}
	MakeDirectories(sPath);
	if(bAppend)
	{
		File Target;
		if(!Target.Open(sPath, FILE_WRITE | FILE_APPEND) || Target.Write(New.Text(), New.Length()) != New.Length())
		{
			return pCall->Fail("%s could not be written: %s", sPath, FileSystem::LastErrorText());
		}
		TextFile::Forget(sPath);
		pCall->Print("Added %u bytes to %s.", New.Length(), sPath);
		return true;
	}
	if(!TextFile::Save(pCall, sPath, New.Text(), New.Length()))
	{
		return false;
	}
	pCall->Print("%s %s, %u bytes%s.", bThere ? "Replaced" : "Made", sPath, New.Length(), !bEnds ? "" : Old.HasReturns() ? ", with CRLF as before" : ", with LF as before");
	return true;
}

static bool EditOne(ToolCall *pCall)
{
	char sPath[APPLICATION_MAX_PATH];
	TextFile Source;
	TextBuffer Out;
	String Done;
	if(!pCall->Path("path", sPath) || !Source.Load(pCall, sPath) || !TextEdit::Replace(pCall, sPath, Source.Text(), Source.Length(), Source.HasReturns(),
		pCall->Text("old_text"), pCall->Text("new_text"), pCall->Bool("replace_all"), &Out, &Done) || !TextFile::Save(pCall, sPath, Out.Text(), Out.Length()))
	{
		return false;
	}
	pCall->Print("Changed %s in %s.", sPath, Done.Text());
	return true;
}

//A file of edit_files. Several edits can be in the same one.
class EditedFile {
public:
	String Path;
	TextFile Before;
	TextBuffer Now;
	String Done;		//What the answer says about it.
};

//Every edit is made in memory first. The files are only written when all of them were possible.
static bool MakeEdits(ToolCall *pCall, const DataNode *pEdits, ::List<EditedFile *> *pFiles)
{
	uint uEdit = 1;
	for(const DataNode *pEdit = pEdits->First(); pEdit; pEdit = pEdit->Next(), uEdit++)
	{
		char sPath[APPLICATION_MAX_PATH];
		if(!pCall->ToPath(FieldText(pEdit, "path"), "path", sPath))
		{
			return false;
		}
		EditedFile *pFile = NULL;
		for(uint uFile = 0; uFile < pFiles->Count(); uFile++)
		{
			pFile = (*pFiles)[uFile]->Path.IsSameName(sPath) ? (*pFiles)[uFile] : pFile;
		}
		if(!pFile)
		{
			pFile = new EditedFile();
			pFile->Path = sPath;
			pFiles->Add(pFile);
			if(pFiles->Count() > MAX_FILES)
			{
				return pCall->Fail("These are more than %d files. Nothing was changed.", MAX_FILES);
			}
			if(!pFile->Before.Load(pCall, sPath))
			{
				pCall->Print("\nNothing was changed.");
				return false;
			}
			pFile->Now.Add(pFile->Before.Text(), pFile->Before.Length());
		}
		TextBuffer Out;
		String Done;
		if(!TextEdit::Replace(pCall, sPath, pFile->Now.Text(), pFile->Now.Length(), pFile->Before.HasReturns(), FieldText(pEdit, "old_text"),
			FieldText(pEdit, "new_text"), strcmp(FieldText(pEdit, "replace_all"), "true") == 0, &Out, &Done))
		{
			pCall->Print("\nThis was edit %u of %u. None of them was made, in no file.", uEdit, pEdits->Count());
			return false;
		}
		pFile->Now.Clear();
		pFile->Now.Add(Out.Text(), Out.Length());
		pFile->Done += pFile->Done.IsEmpty() ? "" : "; ";
		pFile->Done += Done;
	}
	return true;
}

static bool EditFiles(ToolCall *pCall)
{
	const DataNode *pEdits = pCall->List("edits");
	if(!pEdits->Count())
	{
		return pCall->Fail("\"edits\" is empty.");
	}
	::List<EditedFile *> Edited;
	bool bOK = MakeEdits(pCall, pEdits, &Edited);
	uint uSaved = 0;
	while(bOK && uSaved < Edited.Count())
	{
		bOK = TextFile::Save(pCall, Edited[uSaved]->Path.Text(), Edited[uSaved]->Now.Text(), Edited[uSaved]->Now.Length());
		uSaved += bOK ? 1 : 0;
	}
	if(bOK)
	{
		for(uint uFile = 0; uFile < Edited.Count(); uFile++)
		{
			pCall->Print("Changed %s in %s.\n", Edited[uFile]->Path.Text(), Edited[uFile]->Done.Text());
		}
	}
	else if(uSaved)
	{
		bool bBack = true;
		for(uint uFile = 0; uFile < uSaved; uFile++)
		{
			pCall->Print("\n");
			bBack = TextFile::Save(pCall, Edited[uFile]->Path.Text(), Edited[uFile]->Before.Text(), Edited[uFile]->Before.Length()) && bBack;
		}
		pCall->Print(bBack ? "The files that were written before this one are as they were." : "Look at the files: not all of them could be brought back.");
	}
	for(uint uFile = 0; uFile < Edited.Count(); uFile++)
	{
		delete Edited[uFile];
	}
	return bOK;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Directories.

//What a build or a tool makes: nobody wrote it.
static const char * const gLeftOut[] = { ".git", ".vs", ".cache", "Obj", "Bin", "node_modules" };

typedef struct _tag_File_Search {
	ToolCall *pCall;
	::List<String> *pPatterns;	//Of the names. Empty for all.
	const char *sText;			//In the files, NULL to list them.
	Regex *pRegex;				//Instead of sText, or NULL.
	bool bCase;
	bool bWords;				//Not in the middle of a word.
	bool bCount;				//Only how many lines of each file have it.
	bool bRecursive;
	bool bAll;					//Also the directories of gLeftOut.
	uint uContext;
	uint uFound;
	uint uMaxCount;
	uint uLeftOut;
	uint uStart;				//GetTickCount()
} FILESEARCH;

static bool IsOver(const FILESEARCH *pSearch)
{
	return pSearch->uFound > pSearch->uMaxCount || GetTickCount() - pSearch->uStart > SEARCH_TIME;
}

static bool IsWordChar(char cChar)
{
	return IsLetterOrDigit(cChar) || cChar == '_';
}

//Where it is in a line, or NOT_FOUND.
static uint FindInLine(const FILESEARCH *pSearch, const char *pLine, uint uLength)
{
	uint uAt;
	if(pSearch->pRegex)
	{
		return pSearch->pRegex->Find(pLine, uLength, &uAt) ? uAt : NOT_FOUND;
	}
	const uint uWanted = strlen(pSearch->sText);
	const char cFirst = pSearch->sText[0], cOther = pSearch->bCase ? cFirst : (ToLower(cFirst) == cFirst) ? ToUpper(cFirst) : ToLower(cFirst);
	for(uAt = 0; uAt + uWanted <= uLength; uAt++)
	{
		if((pLine[uAt] != cFirst && pLine[uAt] != cOther)
			|| (pSearch->bCase ? strncmp(pLine + uAt, pSearch->sText, uWanted) : strnicmp(pLine + uAt, pSearch->sText, uWanted)) != 0)
		{
			continue;
		}
		if(!pSearch->bWords || ((!uAt || !IsWordChar(pLine[uAt - 1]) || !IsWordChar(cFirst))
			&& (uAt + uWanted == uLength || !IsWordChar(pLine[uAt + uWanted]) || !IsWordChar(pLine[uAt + uWanted - 1]))))
		{
			return uAt;
		}
	}
	return NOT_FOUND;
}

//Lines around a match have a "-" after their number.
static void PrintLine(ToolCall *pCall, const char *sPath, uint uLine, const char *pLine, uint uLength, uint uMatch)
{
	pCall->Print((uMatch == NOT_FOUND) ? "%s:%u- " : "%s:%u: ", sPath, uLine);
	uint uFrom = (uMatch != NOT_FOUND && uLength > MAX_LINE && uMatch > MAX_LINE / 2) ? uMatch - MAX_LINE / 2 : 0;
	pCall->Print("%s", uFrom ? "..." : "");
	uLength -= uFrom;
	pCall->AddUTF8(pLine + uFrom, (uLength > MAX_LINE) ? MAX_LINE : uLength);
	pCall->Print((uLength > MAX_LINE) ? "...\n" : "\n");
}

static void SearchFile(FILESEARCH *pSearch, const char *sPath, ui64 uSize)
{
	File Source;
	if(uSize > MAX_SEARCHED || !uSize || (!Source.Open(sPath, FILE_READ | FILE_SHARED) && !Source.Open(sPath, FILE_READ)))
	{
		return;
	}
	char *pText = (char *)malloc((uint)uSize + 1);
	const uint uLength = pText ? Source.Read(pText, (uint)uSize) : 0;
	if(!pText || uLength == FILE_ERROR || TextFile::IsBinary(pText, uLength))
	{
		free(pText);
		return;
	}
	const char *pFileEnd = pText + uLength;
	uint uPrinted = 0, uLines = 0, uAfter = 0;		//uAfter: lines after a match that are still to print.
	const char *pNext;
	uint uLine = 1;
	for(const char *pLine = pText; pLine < pFileEnd && !IsOver(pSearch); pLine = pNext, uLine++)
	{
		const char *pEnd = pLine;
		while(pEnd < pFileEnd && *pEnd != '\n')
		{
			pEnd++;
		}
		pNext = pEnd + 1;
		pEnd -= (pEnd > pLine && pEnd[-1] == '\r') ? 1 : 0;
		const uint uMatch = FindInLine(pSearch, pLine, (uint)(pEnd - pLine));
		if(uMatch == NOT_FOUND)
		{
			if(uAfter)
			{
				PrintLine(pSearch->pCall, sPath, uLine, pLine, (uint)(pEnd - pLine), NOT_FOUND);
				uPrinted = uLine;
				uAfter--;
			}
			continue;
		}
		uLines++;
		if(pSearch->bCount || ++pSearch->uFound > pSearch->uMaxCount)
		{
			continue;
		}
		//Back to the first line before it that is not printed yet.
		const char *pBefore = pLine;
		uint uBefore = uLine;
		while(uBefore > 1 && uLine - uBefore < pSearch->uContext && uBefore - 1 > uPrinted)
		{
			uBefore--;
			pBefore--;
			while(pBefore > pText && pBefore[-1] != '\n')
			{
				pBefore--;
			}
		}
		if(pSearch->uContext && uPrinted && uBefore > uPrinted + 1)
		{
			pSearch->pCall->Print("--\n");
		}
		while(uBefore < uLine)
		{
			const int iEnd = IndexOf(pBefore, (int)(pLine - pBefore), '\n');
			const uint uBytes = (iEnd < 0) ? 0 : (uint)iEnd;
			PrintLine(pSearch->pCall, sPath, uBefore, pBefore, (uBytes && pBefore[uBytes - 1] == '\r') ? uBytes - 1 : uBytes, NOT_FOUND);
			pBefore += uBytes + 1;
			uBefore++;
		}
		PrintLine(pSearch->pCall, sPath, uLine, pLine, (uint)(pEnd - pLine), uMatch);
		uPrinted = uLine;
		uAfter = pSearch->uContext;
	}
	free(pText);
	if(pSearch->bCount && uLines && ++pSearch->uFound <= pSearch->uMaxCount)
	{
		pSearch->pCall->Print("%s: %u\n", sPath, uLines);
	}
	else if(!pSearch->bCount && uLines && pSearch->uContext)
	{
		pSearch->pCall->Print("--\n");
	}
}

bool IsLeftOut(const char *sName)
{
	for(uint uName = 0; uName < sizeof(gLeftOut) / sizeof(gLeftOut[0]); uName++)
	{
		if(String(sName).IsSameName(gLeftOut[uName]))
		{
			return true;
		}
	}
	return false;
}

static bool HasName(const FILESEARCH *pSearch, const char *sName)
{
	bool bIs = pSearch->pPatterns->Count() == 0;
	for(uint uPattern = 0; uPattern < pSearch->pPatterns->Count() && !bIs; uPattern++)
	{
		bIs = FileSystem::MatchesPattern(sName, (*pSearch->pPatterns)[uPattern].Text());
	}
	return bIs;
}

static bool SearchDirectory(FILESEARCH *pSearch, const char *sPath)
{
	uint uPosition = 0, uCount;
	SYSFILEINFO *pInfo = new SYSFILEINFO[32];
	::List<String> Directories;
	const bool bRoot = strlen(sPath) == 3;
	SYSFILEINFO Self;
	if(!bRoot && (!FileSystem::GetFileInfo(sPath, &Self) || !(Self.uAttributes & FILEATTRIB_DIRECTORY)))
	{
		delete[] pInfo;
		return false;
	}
	while(!IsOver(pSearch) && (uCount = FileSystem::ReadDirectory(sPath, &uPosition, pInfo, 32)) != 0)
	{
		for(uint uFile = 0; uFile < uCount && !IsOver(pSearch); uFile++)
		{
			const SYSFILEINFO &Info = pInfo[uFile];
			const bool bDirectory = (Info.uAttributes & FILEATTRIB_DIRECTORY) != 0;
			const String Path = String(sPath) + (bRoot ? "" : "\\") + Info.sName;
			if(strcmp(Info.sName, ".") == 0 || strcmp(Info.sName, "..") == 0)
			{
				continue;
			}
			if(bDirectory && pSearch->bRecursive && Path.Length() < APPLICATION_MAX_PATH)
			{
				if(pSearch->bAll || !IsLeftOut(Info.sName))
				{
					Directories.Add(Path);
				}
				else{
					pSearch->uLeftOut++;
				}
			}
			if(!HasName(pSearch, Info.sName))
			{
				continue;
			}
			if(pSearch->sText)
			{
				if(!bDirectory)
				{
					SearchFile(pSearch, Path.Text(), Info.uSize);
				}
			}
			else if(++pSearch->uFound <= pSearch->uMaxCount)
			{
				char sSize[24];
				snprintf(sSize, sizeof(sSize), "%llu", Info.uSize);
				static const Preferences *pPrefs;		//Read at the first file.
				pPrefs = pPrefs ? pPrefs : new Preferences();
				SYSFILETIME Local;
				pPrefs->ToLocalTime(&Info.Modified, &Local);
				pSearch->pCall->Print("%04u-%02u-%02u %02u:%02u %10s %s\n", Local.uYear, Local.uMonth, Local.uDay, Local.uHour,
					Local.uMinute, bDirectory ? "<dir>" : sSize, pSearch->bRecursive ? Path.Text() : Info.sName);
			}
		}
	}
	delete[] pInfo;
	for(uint uDirectory = 0; uDirectory < Directories.Count() && !IsOver(pSearch); uDirectory++)
	{
		(void)SearchDirectory(pSearch, Directories[uDirectory].Text());
	}
	return true;
}

static bool Search(ToolCall *pCall, FILESEARCH *pSearch)
{
	char sPath[APPLICATION_MAX_PATH];
	SYSFILEINFO Info;
	if(!pCall->Path("path", sPath))
	{
		return false;
	}
	pSearch->pCall = pCall;
	pSearch->uFound = 0;
	pSearch->uLeftOut = 0;
	pSearch->uStart = GetTickCount();
	pSearch->bAll = pCall->Bool("all_directories");
	::List<String> Patterns;
	String Pattern;
	for(const char *sPattern = pCall->CleanText("pattern"); ; sPattern++)
	{
		if(*sPattern && *sPattern != ';' && *sPattern != ',')
		{
			Pattern += *sPattern;
			continue;
		}
		if(!Pattern.IsEmpty())
		{
			Patterns.Add(Pattern);
		}
		Pattern = "";
		if(!*sPattern)
		{
			break;
		}
	}
	pSearch->pPatterns = &Patterns;
	if(pSearch->sText && FileSystem::GetFileInfo(sPath, &Info) && !(Info.uAttributes & FILEATTRIB_DIRECTORY))
	{
		SearchFile(pSearch, sPath, Info.uSize);
	}
	else if(!SearchDirectory(pSearch, sPath))
	{
		return pCall->Fail("There is no directory %s.", sPath);
	}
	if(!pSearch->uFound)
	{
		pCall->Print("Nothing found.");
	}
	else if(pSearch->uFound > pSearch->uMaxCount)
	{
		pCall->Print("[there are more than these %u]", pSearch->uMaxCount);
	}
	else if(IsOver(pSearch))
	{
		pCall->Print("[stopped after %u seconds: search in a smaller directory]", SEARCH_TIME / 1000);
	}
	if(pSearch->uLeftOut)
	{
		pCall->Print("%s[%u directories with a name like .git, Obj or Bin were left out: all_directories]", pSearch->uFound ? "" : " ", pSearch->uLeftOut);
	}
	return true;
}

static uint MaxCount(ToolCall *pCall, uint uDefault)
{
	const int iCount = pCall->Number("max_results", uDefault);
	return (iCount < 1) ? 1 : (uint)iCount;
}

static bool ListOne(ToolCall *pCall)
{
	FILESEARCH Search_;
	memset(&Search_, 0, sizeof(Search_));
	Search_.bRecursive = pCall->Bool("recursive");
	Search_.uMaxCount = MaxCount(pCall, DEFAULT_ENTRIES);
	return Search(pCall, &Search_);
}

static bool SearchFiles(ToolCall *pCall)
{
	FILESEARCH Search_;
	Regex Pattern;
	const int iContext = pCall->Number("context_lines", 0);
	memset(&Search_, 0, sizeof(Search_));
	Search_.sText = pCall->Text("text");
	Search_.bCase = pCall->Bool("match_case");
	Search_.bWords = pCall->Bool("whole_words");
	Search_.bCount = pCall->Bool("only_files");
	Search_.uContext = (iContext < 0 || Search_.bCount) ? 0 : (iContext > MAX_CONTEXT) ? MAX_CONTEXT : (uint)iContext;
	Search_.bRecursive = pCall->Bool("recursive", true);
	Search_.uMaxCount = MaxCount(pCall, DEFAULT_MATCHES);
	if(!*Search_.sText)
	{
		return pCall->Fail("text is empty. list_files searches for names.");
	}
	if(IndexOf(Search_.sText, '\n') >= 0)
	{
		return pCall->Fail("text has a line end, but only what is in one line can be found. Search for the first line, with context_lines.");
	}
	if(pCall->Bool("regex"))
	{
		const String Text = Search_.bWords ? String("\\b(?:") + Search_.sText + ")\\b" : String(Search_.sText);
		if(!Pattern.Compile(Text.Text(), !Search_.bCase))
		{
			return pCall->Fail("text is no regular expression: %s", Pattern.ErrorText());
		}
		Search_.pRegex = &Pattern;
	}
	return Search(pCall, &Search_);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define END					{ NULL, PARAMETER_TEXT, false, NULL, NULL }
#define ALL_PARAMETER		{ "all_directories", PARAMETER_BOOL, false, "Also .git, .vs, .cache, Obj, Bin and node_modules, which are left out. Default false.", NULL, NULL }
#define PATH_PARAMETER		{ "path", PARAMETER_TEXT, true, "Complete, like C:\\Projects\\Main.cpp.", NULL, NULL }
#define DIRECTORY_PARAMETER	{ "path", PARAMETER_TEXT, true, "The directory, like C:\\Projects.", NULL, NULL }

static const TOOLPARAMETER gReadParameters[] = {
	{ "path", PARAMETER_TEXT, false, "Complete, like C:\\Projects\\Main.cpp.", NULL, NULL },
	{ "paths", PARAMETER_TEXTS, false, "Several files at once, instead of path. first_line and line_count are for each of them.", NULL, NULL },
	{ "first_line", PARAMETER_NUMBER, false, "From 1.", NULL, NULL },
	{ "line_count", PARAMETER_NUMBER, false, "Default 1000.", NULL, NULL },
	{ "line_numbers", PARAMETER_BOOL, false, "Put the number before each line. Default false.", NULL, NULL }, END };

static const TOOLPARAMETER gWriteParameters[] = { PATH_PARAMETER,
	{ "content", PARAMETER_TEXT, true, "All of the file.", NULL, NULL },
	{ "append", PARAMETER_BOOL, false, "Add it to the end instead of replacing the file. Default false.", NULL, NULL }, END };

static const TOOLPARAMETER gEditParameters[] = { PATH_PARAMETER,
	{ "old_text", PARAMETER_TEXT, true, "Exactly as in the file, without line numbers. It must be there only once.", NULL, NULL },
	{ "new_text", PARAMETER_TEXT, true, "What comes there instead.", NULL, NULL },
	{ "replace_all", PARAMETER_BOOL, false, "Every place where old_text is. Default false.", NULL, NULL }, END };

static const TOOLPARAMETER gEditFields[] = { PATH_PARAMETER,
	{ "old_text", PARAMETER_TEXT, true, "Exactly as in the file, only once.", NULL, NULL },
	{ "new_text", PARAMETER_TEXT, true, "What comes there instead.", NULL, NULL },
	{ "replace_all", PARAMETER_BOOL, false, "Every place where old_text is. Default false.", NULL, NULL }, END };

static const TOOLPARAMETER gEditsParameters[] = {
	{ "edits", PARAMETER_ITEMS, true, "They are made in this order. A later one of the same file sees what the earlier ones have changed.", NULL, gEditFields }, END };

static const TOOLPARAMETER gListParameters[] = { DIRECTORY_PARAMETER,
	{ "pattern", PARAMETER_TEXT, false, "Only names like *.cpp, or *.h;*.cpp.", NULL, NULL },
	{ "recursive", PARAMETER_BOOL, false, "Also in the directories in it. Default false.", NULL, NULL },
	ALL_PARAMETER,
	{ "max_results", PARAMETER_NUMBER, false, "Default 500.", NULL, NULL }, END };

static const TOOLPARAMETER gSearchParameters[] = {
	{ "path", PARAMETER_TEXT, true, "A directory or a file.", NULL, NULL },
	{ "text", PARAMETER_TEXT, true, "What to find in a line, as it is.", NULL, NULL },
	{ "regex", PARAMETER_BOOL, false, "text is a regular expression: . [] * + ? {2,5} | () \\1 (?= (?! ^ $ \\w \\d \\s \\b. Default false.", NULL, NULL },
	{ "whole_words", PARAMETER_BOOL, false, "Load does not find Reload. Default false.", NULL, NULL },
	{ "pattern", PARAMETER_TEXT, false, "Only in files with names like *.h, or *.h;*.cpp.", NULL, NULL },
	{ "match_case", PARAMETER_BOOL, false, "Default false.", NULL, NULL },
	{ "recursive", PARAMETER_BOOL, false, "Default true.", NULL, NULL },
	{ "context_lines", PARAMETER_NUMBER, false, "This many lines before and after each one, at most 10. Default 0.", NULL, NULL },
	{ "only_files", PARAMETER_BOOL, false, "Only which files have it, and in how many lines. Default false.", NULL, NULL },
	ALL_PARAMETER,
	{ "max_results", PARAMETER_NUMBER, false, "Lines, or files with only_files. Default 100.", NULL, NULL }, END };

static const TOOL gTools[] = {
	{ "list_files", TOOL_READS, "What is in a directory: time, size and name.", gListParameters, ListOne },
	{ "search_files", TOOL_READS, "Finds text in files, also with regular expressions. Returns path:line: and the line. With context_lines you often do not need to read the file. "
		"For classes and functions by their meaning, find_definition and find_references are more exact.", gSearchParameters, SearchFiles },
	{ "read_file", TOOL_READS, "Reads one or several text files. For a large source file, outline_file and read_section are shorter.", gReadParameters, ReadFiles },
	{ "write_file", TOOL_DESTROYS, "Writes a text file, and makes its directory. It keeps the kind of line ends, and refuses if the file has changed since you read it. Use edit_file "
		"for a small change.", gWriteParameters, WriteOne },
	{ "edit_file", TOOL_DESTROYS, "Replaces a piece of text in a file. Line ends do not matter: they stay as the file has them.", gEditParameters, EditOne },
	{ "edit_files", TOOL_DESTROYS, "Several edits in one or more files, like a function with its header and all callers. All of them are made, or none.", gEditsParameters, EditFiles }
};

extern const TOOLLIST gFileTools = TOOL_LIST(gTools);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
