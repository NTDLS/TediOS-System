////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MCPSERV_CODESESSION_CPP_
#define _MCPSERV_CODESESSION_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See CodeSession.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/Crc32.h"

#include "Common/BuildTools/Files.h"
#include "CodeSession.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define COMPILE_FLAGS		"compile_flags.txt"
#define MAX_SOURCES			10000u
#define MAX_AT_ONCE			4u			//Files that clangd compiles at the same time.
#define INDEX_TIME			60000u		//Milliseconds.
#define CHECK_TIME			120000u
#define ANSWER_TIME			30000u
#define IDLE_TIME			600000u		//Then it ends: it needs a lot of memory.
#define IDLE_CHECK			10000
#define READ_TIME			50
#define SYMBOL_TRIES		5			//The names of headers come a little later than the end of the file.

static CodeSession *gSession;
static Mutex gSessionLock;
static uint gLastUse;					//GetTickCount()

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

CodeSession::CodeSession(void)
{
	this->uSettingsCrc = 0;
	this->uAsked = 0;
	this->bAnswered = false;
	this->pLines = NULL;
}

CodeSession::~CodeSession(void)
{
	this->ForgetAll();
	delete this->pLines;
}

int CodeSession::IdleThread(void *pArgument)
{
	(void)pArgument;
	while(Sleep(IDLE_CHECK))
	{
		if(gSessionLock.TryLock())
		{
			if(gSession->IsRunning() && GetTickCount() - gLastUse > IDLE_TIME)
			{
				gSession->ForgetAll();
			}
			gSessionLock.Unlock();
		}
	}
	return 0;
}

CodeSession *CodeSession::Lock(ToolCall *pCall)
{
	gSessionLock.Lock();
	gLastUse = GetTickCount();
	if(!IsInstalled())
	{
		(void)pCall->Fail("clangd is not on this system: Development\\Compilers\\clang\\bin\\Clangd.bxe is missing. Use search_files, outline_file and read_section.");
		return NULL;
	}
	if(!gSession)
	{
		uint uThread;
		gSession = new CodeSession();
		(void)CreateThread(IdleThread, NULL, &uThread);
	}
	return gSession;
}

void CodeSession::Unlock(void)
{
	if(gSession)
	{
		delete gSession->pLines;	//The files can change until the next call.
		gSession->pLines = NULL;
	}
	gLastUse = GetTickCount();
	gSessionLock.Unlock();
}

void CodeSession::ForgetAll(void)
{
	this->Stop();
	for(uint uFile = 0; uFile < this->Files.Count(); uFile++)
	{
		delete this->Files[uFile];
	}
	this->Files.Clear();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The settings and the files.

static bool IsSource(const String &Path)
{
	const FILEKIND eKind = Project::KindOf(Path);
	return eKind == FILEKIND_CPP || eKind == FILEKIND_C || eKind == FILEKIND_HEADER;
}

void CodeSession::AddFiles(const String &Directory, bool bRecursive)
{
	uint uPosition = 0, uCount;
	SYSFILEINFO *pInfo = new SYSFILEINFO[32];
	List<String> Directories;
	const String Start = (Directory.Last() == '\\') ? Directory : Directory + "\\";
	while(this->Sources.Count() < MAX_SOURCES && (uCount = FileSystem::ReadDirectory(Directory.Text(), &uPosition, pInfo, 32)) != 0)
	{
		for(uint uFile = 0; uFile < uCount; uFile++)
		{
			const SYSFILEINFO &Info = pInfo[uFile];
			const String Path = Start + Info.sName;
			if(!(Info.uAttributes & FILEATTRIB_DIRECTORY))
			{
				if(IsSource(Path))
				{
					this->Sources.Add(Path);
				}
			}
			else if(bRecursive && strcmp(Info.sName, ".") != 0 && strcmp(Info.sName, "..") != 0 && !IsLeftOut(Info.sName) && Path.Length() < APPLICATION_MAX_PATH)
			{
				Directories.Add(Path);
			}
		}
	}
	delete[] pInfo;
	for(uint uDirectory = 0; uDirectory < Directories.Count(); uDirectory++)
	{
		this->AddFiles(Directories[uDirectory], true);
	}
}

bool CodeSession::IsOwn(const String &Path) const
{
	for(uint uSource = 0; uSource < this->Sources.Count(); uSource++)
	{
		if(this->Sources[uSource].IsSameName(Path.Text()))
		{
			return true;
		}
	}
	return false;
}

//The project in a directory: the one that has the file, or else the first one. Empty if there is none.
static String ProjectIn(const String &Directory, const String &File)
{
	uint uPosition = 0, uCount;
	SYSFILEINFO *pInfo = new SYSFILEINFO[32];
	String Found;
	bool bHasFile = false;
	while(!bHasFile && (uCount = FileSystem::ReadDirectory(Directory.Text(), &uPosition, pInfo, 32)) != 0)
	{
		for(uint uFile = 0; uFile < uCount && !bHasFile; uFile++)
		{
			const String Path = ((Directory.Last() == '\\') ? Directory : Directory + "\\") + pInfo[uFile].sName;
			if(!::Files::Extension(Path).IsSameName(PROJECT_EXTENSION))
			{
				continue;
			}
			Project Other;
			String Why;
			bHasFile = Other.Load(Path.Text(), &Why) && Other.FindFile(Other.RelativePath(File));
			Found = (bHasFile || Found.IsEmpty()) ? Path : Found;
		}
	}
	delete[] pInfo;
	return Found;
}

//The directory above, or empty for a drive.
static String Above(const String &Directory)
{
	return (Directory.Length() <= 3) ? String() : ::Files::Directory(Directory);
}

static String WithBackslash(const String &Directory)
{
	return (Directory.Length() == 2) ? Directory + "\\" : Directory;
}

bool CodeSession::Use(ToolCall *pCall, const char *sPath)
{
	SYSFILEINFO Info;
	const bool bDrive = strlen(sPath) <= 3;
	if(!bDrive && !FileSystem::GetFileInfo(sPath, &Info))
	{
		return pCall->Fail("%s: %s", sPath, FileSystem::LastErrorText());
	}
	const bool bDirectory = bDrive || (Info.uAttributes & FILEATTRIB_DIRECTORY);
	const bool bProject = !bDirectory && ::Files::Extension(sPath).IsSameName(PROJECT_EXTENSION);
	const String Given = WithBackslash(bDirectory ? String(sPath) : ::Files::Directory(sPath));

	String NewPath = bProject ? String(sPath) : String();
	for(String In = Given; NewPath.IsEmpty() && !In.IsEmpty(); In = WithBackslash(Above(In)))
	{
		NewPath = ProjectIn(In, sPath);
		const String Flags = ((In.Last() == '\\') ? In : In + "\\") + COMPILE_FLAGS;
		if(NewPath.IsEmpty() && FileSystem::GetFileInfo(Flags.Text(), &Info))
		{
			NewPath = Flags;
		}
	}
	Project New;
	uint uNewCrc = 0;
	if(!NewPath.IsEmpty())
	{
		TextFile Text;
		String Why;
		if(!Text.Load(pCall, NewPath.Text()))
		{
			return false;
		}
		uNewCrc = Crc32(0, (const byte *)Text.Text(), Text.Length());
		if(::Files::Name(NewPath).IsSameName(COMPILE_FLAGS))
		{
			//An application that brings its own C library, like all of TediOS.
			New.Path = NewPath;
			New.Standard = "gnu++98";
			New.CompilerOptions = String("-ffreestanding ") + Text.Text();
		}
		else if(!New.Load(NewPath.Text(), &Why))
		{
			return pCall->Fail("%s: %s", NewPath.Text(), Why.Text());
		}
	}
	if(!NewPath.IsSameName(this->SettingsPath.Text()) || uNewCrc != this->uSettingsCrc)
	{
		this->ForgetAll();
		this->Settings = New;
		this->SettingsPath = NewPath;
		this->uSettingsCrc = uNewCrc;
		this->SetProject(New.IsOpen() ? &this->Settings : NULL);
	}

	//A directory is all that is in it. For a file, its whole project. Without a project, only what is next to it.
	this->Sources.Clear();
	if(bDirectory || !New.IsOpen())
	{
		this->AddFiles(Given, bDirectory);
		return true;
	}
	this->AddFiles(WithBackslash(New.Directory()), true);
	const String Inside = New.Directory() + "\\";
	for(uint uFolder = 0; uFolder < New.Folders.Count(); uFolder++)
	{
		for(uint uFile = 0; uFile < New.Folders[uFolder].Files.Count(); uFile++)
		{
			const String Path = New.FullPath(New.Folders[uFolder].Files[uFile]);
			if(IsSource(Path) && strnicmp(Path.Text(), Inside.Text(), Inside.Length()) != 0)
			{
				this->Sources.Add(Path);
			}
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Telling clangd what is on the disk.

CodeSession::KnownFile *CodeSession::Known(const String &Path, bool bAdd)
{
	for(uint uFile = 0; uFile < this->Files.Count(); uFile++)
	{
		if(this->Files[uFile]->Path.IsSameName(Path.Text()))
		{
			return this->Files[uFile];
		}
	}
	if(!bAdd)
	{
		return NULL;
	}
	KnownFile *pNew = new KnownFile();
	pNew->Path = Path;
	this->Files.Add(pNew);
	return pNew;
}

CodeSession::KnownFile *CodeSession::Open(const String &Path, bool bAgain)
{
	TextFile Text;
	ToolCall Quiet(NULL, NULL);
	if(!Text.Load(&Quiet, Path.Text()))
	{
		return NULL;
	}
	KnownFile *pFile = this->Known(Path, true);
	const uint uCrc = Crc32(0, (const byte *)Text.Text(), Text.Length());
	if(pFile->bOpen && !bAgain && uCrc == pFile->uCrc)
	{
		return pFile;
	}
	if(bAgain)
	{
		this->Close(pFile);		//With the same text it would not look at it again, although a header can have changed.
	}
	pFile->uCrc = uCrc;
	pFile->uVersion++;
	pFile->bOpen = this->Tell(pFile->Path, Project::KindOf(pFile->Path), pFile->uVersion, Text.Text(), Text.Length());
	return pFile->bOpen ? pFile : NULL;
}

void CodeSession::Close(KnownFile *pFile)
{
	if(pFile->bOpen)
	{
		this->Forget(pFile->Path);
		pFile->bOpen = false;
	}
}

//An open file needs memory. What clangd has found in it stays.
void CodeSession::CloseOthers(const KnownFile *pFile)
{
	for(uint uFile = 0; uFile < this->Files.Count(); uFile++)
	{
		if(this->Files[uFile] != pFile)
		{
			this->Close(this->Files[uFile]);
		}
	}
}

//False if the time is up, or if clangd has ended: then it knows nothing any more.
bool CodeSession::WaitFor(const KnownFile *pFile, uint uStart, uint uTime)
{
	while(pFile->uDone != pFile->uVersion)
	{
		if(GetTickCount() - uStart > uTime)
		{
			return false;
		}
		if(!this->Read(READ_TIME))
		{
			this->ForgetAll();
			return false;
		}
	}
	return true;
}

void CodeSession::OnProblems(const String &Path, uint uVersion, const List<CodeProblem> &Problems)
{
	KnownFile *pFile = this->Known(Path, false);
	if(pFile && pFile->bOpen && pFile->uVersion == uVersion)
	{
		pFile->uDone = uVersion;
		pFile->Problems = Problems;
	}
}

static bool IsWordChar(char cChar)
{
	return IsLetterOrDigit(cChar) || cChar == '_';
}

int CodeSession::FindWord(const char *pText, uint uLength, const String &Word, uint uFrom)
{
	const uint uWord = Word.Length();
	for(uint uAt = uFrom; uWord && uAt + uWord <= uLength; uAt++)
	{
		if(pText[uAt] == Word.Text()[0] && strncmp(pText + uAt, Word.Text(), uWord) == 0 && (!uAt || !IsWordChar(pText[uAt - 1]))
			&& (uAt + uWord == uLength || !IsWordChar(pText[uAt + uWord])))
		{
			return (int)uAt;
		}
	}
	return -1;
}

void CodeSession::WordsWith(const String &Text, uint uMax, List<String> *pOut) const
{
	for(uint uSource = 0; uSource < this->Sources.Count(); uSource++)
	{
		TextFile Source;
		ToolCall Quiet(NULL, NULL);
		if(!Source.Load(&Quiet, this->Sources[uSource].Text()) || !ContainsText(Source.Text(), Text.Text()))
		{
			continue;
		}
		const char *pText = Source.Text();
		for(uint uAt = 0; uAt < Source.Length() && pOut->Count() < uMax; )
		{
			uint uEnd = uAt;
			while(uEnd < Source.Length() && IsWordChar(pText[uEnd]))
			{
				uEnd++;
			}
			if(uEnd - uAt >= Text.Length())
			{
				const String Word(pText + uAt, uEnd - uAt);
				bool bNew = ContainsText(Word.Text(), Text.Text());
				for(uint uWord = 0; uWord < pOut->Count() && bNew; uWord++)
				{
					bNew = !(*pOut)[uWord].Is(Word.Text());
				}
				if(bNew)
				{
					pOut->Add(Word);
				}
			}
			uAt = uEnd + 1;
		}
	}
}

uint CodeSession::Index(const String &Text, bool bWord)
{
	const uint uStart = GetTickCount();
	List<String> Wanted;
	bool bHeaders = false;		//One has changed since clangd has read it.
	for(uint uSource = 0; uSource < this->Sources.Count(); uSource++)
	{
		TextFile Source;
		ToolCall Quiet(NULL, NULL);
		if(!Source.Load(&Quiet, this->Sources[uSource].Text()))
		{
			continue;
		}
		const bool bHas = bWord ? FindWord(Source.Text(), Source.Length(), Text, 0) >= 0 : ContainsText(Source.Text(), Text.Text());
		const bool bHeader = Project::KindOf(this->Sources[uSource]) == FILEKIND_HEADER;
		KnownFile *pFile = this->Known(this->Sources[uSource], bHas || bHeader);
		if(pFile)
		{
			const uint uCrc = Crc32(0, (const byte *)Source.Text(), Source.Length());
			if(uCrc != pFile->uCrc)
			{
				bHeaders = bHeaders || (bHeader && pFile->uCrc);
				this->Close(pFile);
				pFile->uCrc = uCrc;
				pFile->uDone = 0;
			}
		}
		if(bHas)
		{
			Wanted.Add(this->Sources[uSource]);
		}
	}
	for(uint uFile = 0; uFile < this->Files.Count() && bHeaders; uFile++)
	{
		this->Close(this->Files[uFile]);
		this->Files[uFile]->uDone = 0;	//Any of them can include it.
	}

	List<KnownFile *> Running;
	uint uNext = 0, uLeft = 0;
	while(uNext < Wanted.Count() || Running.Count())
	{
		while(uNext < Wanted.Count() && Running.Count() < MAX_AT_ONCE)
		{
			KnownFile *pFile = this->Known(Wanted[uNext++], true);
			if(pFile->uDone && pFile->uDone == pFile->uVersion)
			{
				continue;
			}
			pFile = this->Open(pFile->Path, true);
			if(pFile)
			{
				Running.Add(pFile);
			}
		}
		if(!Running.Count())
		{
			break;
		}
		if(!this->Read(READ_TIME))
		{
			this->ForgetAll();
			return Wanted.Count() - uNext + Running.Count();
		}
		const bool bOver = GetTickCount() - uStart > INDEX_TIME;
		List<KnownFile *> Rest;
		for(uint uFile = 0; uFile < Running.Count(); uFile++)
		{
			const bool bDone = Running[uFile]->uDone == Running[uFile]->uVersion;
			if(!bDone && !bOver)
			{
				Rest.Add(Running[uFile]);
				continue;
			}
			uLeft += bDone ? 0 : 1;
			this->Close(Running[uFile]);
		}
		Running = Rest;
		if(bOver)
		{
			return uLeft + Wanted.Count() - uNext;
		}
	}
	return uLeft;
}

void CodeSession::Check(const List<String> &Paths, List<Checked> *pOut)
{
	const uint uStart = GetTickCount();
	for(uint uPath = 0; uPath < Paths.Count(); uPath += MAX_AT_ONCE)
	{
		KnownFile *pFiles[MAX_AT_ONCE];
		const uint uCount = (Paths.Count() - uPath < MAX_AT_ONCE) ? Paths.Count() - uPath : MAX_AT_ONCE;
		const bool bTime = GetTickCount() - uStart < CHECK_TIME;
		for(uint uFile = 0; uFile < uCount; uFile++)
		{
			pFiles[uFile] = bTime ? this->Open(Paths[uPath + uFile], true) : NULL;
		}
		bool bRuns = true;
		for(uint uFile = 0; uFile < uCount; uFile++)
		{
			Checked New;
			New.bDone = bRuns && pFiles[uFile] && this->WaitFor(pFiles[uFile], uStart, CHECK_TIME);
			bRuns = this->IsRunning();
			if(New.bDone)
			{
				New.Problems = pFiles[uFile]->Problems;
			}
			pOut->Add(New);
		}
		this->CloseOthers(bRuns ? pFiles[0] : NULL);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Questions.

bool CodeSession::WaitForAnswer(uint uQuestion)
{
	const uint uStart = GetTickCount();
	this->uAsked = uQuestion;
	this->bAnswered = false;
	this->Places.Clear();
	this->Found.Clear();
	while(!this->bAnswered)
	{
		if(!this->Read(READ_TIME))
		{
			this->ForgetAll();
			return false;
		}
		if(!this->bAnswered && GetTickCount() - uStart > ANSWER_TIME)
		{
			this->CancelQuestion(&this->uAsked);
			return false;
		}
	}
	return true;
}

//"MainForm::" is "MainForm".
static String WithoutColons(const String &Name)
{
	const uint uLength = Name.Length();
	return (uLength > 2 && Name.From(uLength - 2).Is("::")) ? Name.Start(uLength - 2) : Name;
}

//Places, names with their place, or what is at a place: each has other values.
void CodeSession::OnAnswer(uint uQuestion, const DataDocument &Message)
{
	if(uQuestion != this->uAsked)
	{
		return;
	}
	this->uAsked = 0;
	this->bAnswered = true;
	const DataNode *pResult = Message.Find("result");
	for(const DataNode *pItem = pResult ? pResult->First() : NULL; pItem; pItem = pItem->Next())
	{
		CodePlace Place;
		if(pItem->Child("uri"))
		{
			if(ReadPlace(pItem, &Place))
			{
				this->Places.Add(Place);
			}
			continue;
		}
		CodeSymbol New;
		const DataNode *pPlace = pItem->Child("location");
		const DataNode *pDeclared = pItem->Child("declarationRange");
		const DataNode *pDefined = pItem->Child("definitionRange");
		New.Name = FromUTF8(TextOf(pItem->Child("name")));
		New.Container = WithoutColons(FromUTF8(TextOf(pItem->Child("containerName"))));
		New.iKind = atoi(TextOf(pItem->Child("kind")));
		(void)(pDeclared && ReadPlace(pDeclared, &New.Declared));
		pPlace = pPlace ? pPlace : pDefined ? pDefined : pDeclared;
		if(pPlace && ReadPlace(pPlace, &New.Place))
		{
			this->Found.Add(New);
		}
	}
}

bool CodeSession::Symbols(const String &Query, List<CodeSymbol> *pOut, bool bWait)
{
	for(uint uTry = 0; uTry < SYMBOL_TRIES && this->IsRunning(); uTry++)
	{
		if(!this->WaitForAnswer(this->AskSymbols(Query)))
		{
			return false;
		}
		if(this->Found.Count() || !bWait)
		{
			break;
		}
		(void)Sleep(READ_TIME * 2);
	}
	*pOut = this->Found;
	return pOut->Count() > 0;
}

bool CodeSession::SymbolAt(const CodePlace &Place, CodeSymbol *pOut)
{
	KnownFile *pFile = this->Open(Place.Path, false);
	if(!pFile || !this->WaitForAnswer(this->Ask("textDocument/symbolInfo", pFile->Path, Place.iLine, Place.iColumn)))
	{
		return false;
	}
	if(this->Found.Count())
	{
		*pOut = this->Found[0];
		return true;
	}
	//A macro has only a place.
	if(!this->WaitForAnswer(this->Ask("textDocument/definition", pFile->Path, Place.iLine, Place.iColumn)) || !this->Places.Count())
	{
		return false;
	}
	pOut->Place = this->Places[0];
	return true;
}

bool CodeSession::References(const CodePlace &Place, List<CodePlace> *pOut)
{
	KnownFile *pFile = this->Open(Place.Path, false);
	if(!pFile || !this->WaitForAnswer(this->Ask("textDocument/references", pFile->Path, Place.iLine, Place.iColumn, ",\"context\":{\"includeDeclaration\":true}")))
	{
		return false;
	}
	for(uint uPlace = 0; uPlace < this->Places.Count(); uPlace++)
	{
		pOut->Add(this->Places[uPlace]);
	}
	return true;
}

String CodeSession::LineOf(const CodePlace &Place)
{
	if(!this->pLines || !this->LinePath.IsSameName(Place.Path.Text()))
	{
		ToolCall Quiet(NULL, NULL);
		delete this->pLines;
		this->pLines = new TextFile();
		this->LinePath = Place.Path;
		(void)this->pLines->Load(&Quiet, Place.Path.Text());
	}
	const char *pLine = this->pLines->Text() ? this->pLines->Text() : "";
	for(int iLine = 0; iLine < Place.iLine && *pLine; pLine++)
	{
		iLine += (*pLine == '\n') ? 1 : 0;
	}
	while(*pLine == ' ' || *pLine == '\t')
	{
		pLine++;
	}
	uint uEnd = 0;
	while(pLine[uEnd] && pLine[uEnd] != '\n' && pLine[uEnd] != '\r')
	{
		uEnd++;
	}
	return String(pLine, uEnd);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
