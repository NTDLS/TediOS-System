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

#include "ToolCall.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_FILE			(64ull * 1024 * 1024)
#define MAX_SEARCHED		(16ull * 1024 * 1024)	//Larger files are no text that somebody wrote.
#define DEFAULT_LINES		1000
#define DEFAULT_MATCHES		100
#define DEFAULT_ENTRIES		500
#define MAX_LINE			300			//Characters of a line with a match.
#define SEARCH_TIME			60000		//Milliseconds.
#define BINARY_CHECK		4096u

void MakeDirectories(const char *sFile);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The whole file with a null after it, for free(). NULL after Fail().
static char *LoadFile(ToolCall *pCall, const char *sPath, uint *pLength)
{
	File Source;
	if(!Source.Open(sPath, FILE_READ | FILE_SHARED) && !Source.Open(sPath, FILE_READ))
	{
		(void)pCall->Fail("%s: %s", sPath, FileSystem::LastErrorText());
		return NULL;
	}
	const ui64 uSize = Source.Size();
	if(uSize > MAX_FILE)
	{
		(void)pCall->Fail("%s has %llu MB: get it with HTTP, /files/%s.", sPath, uSize >> 20, sPath);
		return NULL;
	}
	char *pText = (char *)malloc((uint)uSize + 1);
	const uint uRead = pText ? Source.Read(pText, (uint)uSize) : 0;
	if(!pText || (uRead != (uint)uSize))
	{
		(void)pCall->Fail("%s could not be read: %s", sPath, pText ? FileSystem::LastErrorText() : "not enough memory");
		free(pText);
		return NULL;
	}
	pText[uRead] = '\0';
	*pLength = uRead;
	return pText;
}

static bool IsBinary(const char *pText, uint uLength)
{
	uLength = (uLength < BINARY_CHECK) ? uLength : BINARY_CHECK;
	for(uint uByte = 0; uByte < uLength; uByte++)
	{
		if(!pText[uByte])
		{
			return true;
		}
	}
	return false;
}

//The old file stays until the new one is complete.
static bool SaveFile(ToolCall *pCall, const char *sPath, const char *pText, uint uLength)
{
	char sTemporary[APPLICATION_MAX_PATH];
	File Target;
	if(!FileSystem::MakeTemporary(sPath, sTemporary) || !Target.Open(sTemporary, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE))
	{
		return pCall->Fail("%s can not be written: %s", sPath, FileSystem::LastErrorText());
	}
	const bool bWritten = !uLength || Target.Write(pText, uLength) == uLength;
	const char *sError = bWritten ? NULL : FileSystem::LastErrorText();
	Target.Close();
	if(bWritten && FileSystem::Replace(sTemporary, sPath))
	{
		return true;
	}
	sError = sError ? sError : FileSystem::LastErrorText();
	(void)FileSystem::DeleteFile(sTemporary);
	return pCall->Fail("%s could not be written: %s", sPath, sError);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool ReadOne(ToolCall *pCall)
{
	char sPath[APPLICATION_MAX_PATH];
	uint uLength;
	if(!pCall->Path("path", sPath))
	{
		return false;
	}
	char *pText = LoadFile(pCall, sPath, &uLength);
	if(!pText)
	{
		return false;
	}
	if(IsBinary(pText, uLength))
	{
		free(pText);
		return pCall->Fail("%s is no text, it has %u bytes. Get it with HTTP: /files/%s", sPath, uLength, sPath);
	}
	const int iFirst = pCall->Number("first_line", 1), iCount = pCall->Number("line_count", DEFAULT_LINES);
	const bool bNumbers = pCall->Bool("line_numbers");
	uint uLine = 1, uLast = 0;
	bool bReturns = false;
	for(const char *pLine = pText; pLine < pText + uLength; uLine++)
	{
		const char *pEnd = pLine;
		while(pEnd < pText + uLength && *pEnd != '\n')
		{
			pEnd++;
		}
		const bool bReturn = pEnd > pLine && pEnd[-1] == '\r';
		bReturns = bReturns || bReturn;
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
	free(pText);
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
	if(bReturns)
	{
		pCall->Print("[line ends are CRLF]");
	}
	return true;
}

static bool WriteOne(ToolCall *pCall)
{
	char sPath[APPLICATION_MAX_PATH];
	if(!pCall->Path("path", sPath))
	{
		return false;
	}
	const char *sText = pCall->Text("content");
	const uint uLength = strlen(sText);
	SYSFILEINFO Info;
	const bool bThere = FileSystem::GetFileInfo(sPath, &Info);
	if(bThere && (Info.uAttributes & FILEATTRIB_DIRECTORY))
	{
		return pCall->Fail("%s is a directory.", sPath);
	}
	MakeDirectories(sPath);
	if(pCall->Bool("append") && bThere)
	{
		File Target;
		if(!Target.Open(sPath, FILE_WRITE | FILE_APPEND) || Target.Write(sText, uLength) != uLength)
		{
			return pCall->Fail("%s could not be written: %s", sPath, FileSystem::LastErrorText());
		}
		pCall->Print("Added %u bytes to %s.", uLength, sPath);
		return true;
	}
	if(!SaveFile(pCall, sPath, sText, uLength))
	{
		return false;
	}
	pCall->Print("%s %s, %u bytes.", bThere ? "Replaced" : "Made", sPath, uLength);
	return true;
}

//With "\r\n" for each line end, if bReturns. Otherwise without any "\r".
static void AddWithEnds(TextBuffer *pOut, const char *sText, bool bReturns)
{
	for(; *sText; sText++)
	{
		if(*sText == '\r' && sText[1] == '\n')
		{
			continue;
		}
		if(*sText == '\n' && bReturns)
		{
			pOut->Add('\r');
		}
		pOut->Add(*sText);
	}
}

static uint LineOf(const char *pText, const char *pPlace)
{
	uint uLine = 1;
	for(; pText < pPlace; pText++)
	{
		uLine += (*pText == '\n') ? 1 : 0;
	}
	return uLine;
}

static bool EditOne(ToolCall *pCall)
{
	char sPath[APPLICATION_MAX_PATH];
	uint uLength;
	if(!pCall->Path("path", sPath))
	{
		return false;
	}
	char *pText = LoadFile(pCall, sPath, &uLength);
	if(!pText)
	{
		return false;
	}
	if(IsBinary(pText, uLength))
	{
		free(pText);
		return pCall->Fail("%s is no text.", sPath);
	}
	const int iFirstEnd = IndexOf(pText, '\n');
	const bool bReturns = iFirstEnd > 0 && pText[iFirstEnd - 1] == '\r';
	TextBuffer Old, New, Out;
	AddWithEnds(&Old, pCall->Text("old_text"), bReturns);
	AddWithEnds(&New, pCall->Text("new_text"), bReturns);
	uint uFound = 0, uSecond = 0, uFirstLine = 0;
	const char *pDone = pText;
	const char *pEnd = pText + uLength;
	for(const char *pPlace = pText; Old.Length() && pPlace + Old.Length() <= pEnd; )
	{
		if(*pPlace != *Old.Text() || strncmp(pPlace, Old.Text(), Old.Length()) != 0)
		{
			pPlace++;
			continue;
		}
		uFound++;
		if(uFound <= 2)
		{
			(uFound == 1 ? uFirstLine : uSecond) = LineOf(pText, pPlace);
		}
		Out.Add(pDone, (uint)(pPlace - pDone));
		Out.Add(New.Text(), New.Length());
		pPlace += Old.Length();
		pDone = pPlace;
	}
	Out.Add(pDone, (uint)(pEnd - pDone));
	free(pText);
	if(!uFound)
	{
		return pCall->Fail("old_text is not in %s. It must be the same to the last space: read the file again.", sPath);
	}
	if(uFound > 1 && !pCall->Bool("replace_all"))
	{
		return pCall->Fail("old_text is %u times in %s, first in lines %u and %u. Nothing was changed: give more text around it, or replace_all.", uFound, sPath, uFirstLine, uSecond);
	}
	if(!SaveFile(pCall, sPath, Out.Text(), Out.Length()))
	{
		return false;
	}
	pCall->Print((uFound == 1) ? "Changed %s in line %u." : "Changed %s in line %u and %u more places.", sPath, uFirstLine, uFound - 1);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Directories.

typedef struct _tag_File_Search {
	ToolCall *pCall;
	const char *sPattern;		//Of the names, NULL for all.
	const char *sText;			//In the files, NULL to list them.
	bool bCase;
	bool bRecursive;
	uint uFound;
	uint uMaxCount;
	uint uFiles;
	uint uStart;				//GetTickCount()
} FILESEARCH;

static bool IsOver(const FILESEARCH *pSearch)
{
	return pSearch->uFound > pSearch->uMaxCount || GetTickCount() - pSearch->uStart > SEARCH_TIME;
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
	if(!pText || uLength == FILE_ERROR || IsBinary(pText, uLength))
	{
		free(pText);
		return;
	}
	pText[uLength] = '\0';
	pSearch->uFiles++;
	const uint uWanted = strlen(pSearch->sText);
	const char cFirst = pSearch->sText[0], cOther = pSearch->bCase ? cFirst : (ToLower(cFirst) == cFirst) ? ToUpper(cFirst) : ToLower(cFirst);
	uint uLine = 1;
	const char *pLine = pText;
	for(const char *pChar = pText; pChar < pText + uLength && !IsOver(pSearch); pChar++)
	{
		if(*pChar == '\n')
		{
			uLine++;
			pLine = pChar + 1;
			continue;
		}
		if((*pChar != cFirst && *pChar != cOther) || (pSearch->bCase ? strncmp(pChar, pSearch->sText, uWanted) : strnicmp(pChar, pSearch->sText, uWanted)) != 0)
		{
			continue;
		}
		const char *pEnd = pChar;
		while(*pEnd && *pEnd != '\n' && *pEnd != '\r')
		{
			pEnd++;
		}
		if(++pSearch->uFound <= pSearch->uMaxCount)
		{
			pSearch->pCall->Print("%s:%u: ", sPath, uLine);
			const char *pShown = (pChar - pLine > MAX_LINE / 2) ? pChar - MAX_LINE / 2 : pLine;
			while(pShown < pChar && (*pShown == '\t' || *pShown == ' '))
			{
				pShown++;
			}
			pSearch->pCall->AddUTF8(pShown, (pEnd - pShown > MAX_LINE) ? MAX_LINE : (uint)(pEnd - pShown));
			pSearch->pCall->AddUTF8("\n", 1);
		}
		pChar = pEnd - 1;	//Each line once.
	}
	free(pText);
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
				Directories.Add(Path);
			}
			if(pSearch->sPattern && !FileSystem::MatchesPattern(Info.sName, pSearch->sPattern))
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
				pSearch->pCall->Print("%04u-%02u-%02u %02u:%02u %10s %s\n", Info.Modified.uYear, Info.Modified.uMonth, Info.Modified.uDay, Info.Modified.uHour,
					Info.Modified.uMinute, bDirectory ? "<dir>" : sSize, pSearch->bRecursive ? Path.Text() : Info.sName);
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
	pSearch->uFiles = 0;
	pSearch->uStart = GetTickCount();
	pSearch->sPattern = pCall->Has("pattern") ? pCall->FontText("pattern") : NULL;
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
	Search_.sText = NULL;
	Search_.bCase = false;
	Search_.bRecursive = pCall->Bool("recursive");
	Search_.uMaxCount = MaxCount(pCall, DEFAULT_ENTRIES);
	return Search(pCall, &Search_);
}

static bool SearchFiles(ToolCall *pCall)
{
	FILESEARCH Search_;
	Search_.sText = pCall->Text("text");
	Search_.bCase = pCall->Bool("match_case");
	Search_.bRecursive = pCall->Bool("recursive", true);
	Search_.uMaxCount = MaxCount(pCall, DEFAULT_MATCHES);
	return *Search_.sText ? Search(pCall, &Search_) : pCall->Fail("text is empty. list_files searches for names.");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define END					{ NULL, PARAMETER_TEXT, false, NULL, NULL }
#define PATH_PARAMETER		{ "path", PARAMETER_TEXT, true, "Complete, like C:\\Projects\\Main.cpp.", NULL }
#define DIRECTORY_PARAMETER	{ "path", PARAMETER_TEXT, true, "The directory, like C:\\Projects.", NULL }

static const TOOLPARAMETER gReadParameters[] = { PATH_PARAMETER,
	{ "first_line", PARAMETER_NUMBER, false, "From 1.", NULL },
	{ "line_count", PARAMETER_NUMBER, false, "Default 1000.", NULL },
	{ "line_numbers", PARAMETER_BOOL, false, "Put the number before each line. Default false.", NULL }, END };

static const TOOLPARAMETER gWriteParameters[] = { PATH_PARAMETER,
	{ "content", PARAMETER_TEXT, true, "All of the file.", NULL },
	{ "append", PARAMETER_BOOL, false, "Add it to the end instead of replacing the file. Default false.", NULL }, END };

static const TOOLPARAMETER gEditParameters[] = { PATH_PARAMETER,
	{ "old_text", PARAMETER_TEXT, true, "Exactly as in the file, without line numbers. It must be there only once.", NULL },
	{ "new_text", PARAMETER_TEXT, true, "What comes there instead.", NULL },
	{ "replace_all", PARAMETER_BOOL, false, "Every place where old_text is. Default false.", NULL }, END };

static const TOOLPARAMETER gListParameters[] = { DIRECTORY_PARAMETER,
	{ "pattern", PARAMETER_TEXT, false, "Only names like *.cpp.", NULL },
	{ "recursive", PARAMETER_BOOL, false, "Also in the directories in it. Default false.", NULL },
	{ "max_results", PARAMETER_NUMBER, false, "Default 500.", NULL }, END };

static const TOOLPARAMETER gSearchParameters[] = {
	{ "path", PARAMETER_TEXT, true, "A directory or a file.", NULL },
	{ "text", PARAMETER_TEXT, true, "What to find, as it is: no regular expression.", NULL },
	{ "pattern", PARAMETER_TEXT, false, "Only in files with names like *.h.", NULL },
	{ "match_case", PARAMETER_BOOL, false, "Default false.", NULL },
	{ "recursive", PARAMETER_BOOL, false, "Default true.", NULL },
	{ "max_results", PARAMETER_NUMBER, false, "Lines. Default 100.", NULL }, END };

static const TOOL gTools[] = {
	{ "list_files", TOOL_READS, "What is in a directory: time, size and name.", gListParameters, ListOne },
	{ "search_files", TOOL_READS, "Finds text in files. Returns path:line: and the line.", gSearchParameters, SearchFiles },
	{ "read_file", TOOL_READS, "Reads a text file.", gReadParameters, ReadOne },
	{ "write_file", TOOL_DESTROYS, "Writes a text file, and makes its directory. Use edit_file for a small change.", gWriteParameters, WriteOne },
	{ "edit_file", TOOL_DESTROYS, "Replaces a piece of text in a file. Line ends do not matter: they stay as the file has them.", gEditParameters, EditOne }
};

extern const TOOLLIST gFileTools = TOOL_LIST(gTools);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
