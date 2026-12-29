////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CODETOOLS_CODECLIENT_CPP_
#define _CODETOOLS_CODECLIENT_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    CodeClient, see CodeClient.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"
#include "../Application/API.h"

#include "../BuildTools/Files.h"
#include "CodeClient.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CLANGD				"Development\\Compilers\\clang\\bin\\Clangd" APPLICATION_EXTENSION
#define INPUT_SIZE			(1024 * 1024)
#define READ_SIZE			16384
#define MAX_SERVER_CRASHES	3		//After that many without an answer, it is not started again until Stop().
#define FIRST_QUESTION		1		//The number of the first message.
#define MEMORY_FOR_HEADERS	((ui64)1024 * 1024 * 1024)	//With this much free, it keeps what it knows of the headers in memory. That is faster.
#define SIZE_TEXT			"Content-Length: "
#define SIZE_END			"\r\n\r\n"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static bool StartsWith(const char *sText, const char *sStart)
{
	return strncmp(sText, sStart, strlen(sStart)) == 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Writing JSON.

//The text between quotes. Code page 437 becomes Unicode.
static void AddText(TextBuffer *pOut, const char *pText, uint uLength)
{
	pOut->Reserve(uLength + 2);
	pOut->Add('"');
	for(uint uAt = 0; uAt < uLength; uAt++)
	{
		const byte uChar = (byte)pText[uAt];
		char sCode[8];
		switch(uChar)
		{
			case '"':	pOut->Add("\\\""); break;
			case '\\':	pOut->Add("\\\\"); break;
			case '\n':	pOut->Add("\\n"); break;
			case '\r':	pOut->Add("\\r"); break;
			case '\t':	pOut->Add("\\t"); break;
			default:
				if(uChar >= ' ' && uChar != 127) //Also the bytes of UTF-8.
				{
					pOut->Add((char)uChar);
					break;
				}
				snprintf(sCode, sizeof(sCode), "\\u%04x", uChar);
				pOut->Add(sCode);
				break;
		}
	}
	pOut->Add('"');
}

static void AddText(TextBuffer *pOut, const String &Text)
{
	AddText(pOut, Text.Text(), Text.Length());
}

//C:\My files\A.cpp is file:///C:/My%20files/A.cpp.
static void AddAddress(TextBuffer *pOut, const String &Path)
{
	TextBuffer Name;
	Name.Add(Path.Text());
	pOut->Add("\"file:///");
	for(uint uAt = 0; uAt < Name.Length(); uAt++)
	{
		const char cChar = Name.Text()[uAt];
		if(IsLetterOrDigit(cChar) || IndexOf("-._~/:", cChar) >= 0)
		{
			pOut->Add(cChar);
		}
		else if(cChar == '\\')
		{
			pOut->Add('/');
		}
		else{
			char sCode[4];
			snprintf(sCode, sizeof(sCode), "%%%02X", (byte)cChar);
			pOut->Add(sCode);
		}
	}
	pOut->Add('"');
}

static void AddList(TextBuffer *pOut, const List<String> &Texts)
{
	pOut->Add('[');
	for(uint uText = 0; uText < Texts.Count(); uText++)
	{
		if(uText)
		{
			pOut->Add(',');
		}
		AddText(pOut, Texts[uText]);
	}
	pOut->Add(']');
}

static void StartMessage(TextBuffer *pOut, const char *sMethod, uint uId = 0)
{
	pOut->Add("{\"jsonrpc\":\"2.0\",");
	if(uId)
	{
		pOut->Add("\"id\":");
		pOut->AddNumber(uId);
		pOut->Add(',');
	}
	pOut->Add("\"method\":\"");
	pOut->Add(sMethod);
	pOut->Add("\",\"params\":{");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//What the compiler would get.

static String WithSlashes(const String &Path)
{
	String Out;
	for(const char *sText = Path.Text(); *sText; sText++)
	{
		Out += (*sText == '\\') ? '/' : *sText;
	}
	return Out;
}

//What gcc has inside: the SDK is there without any option.
static void AddSDK(List<String> *pOut, const String &Development, bool bCpp)
{
	static const char * const gDirectories[] = { "/Includes/c++", "/Includes/c++/x86_64-tedios", "/Includes/Newlib", "/Includes" };
	const String Start = String("-isystem") + WithSlashes(Development);
	pOut->Add("--target=x86_64-elf");
	pOut->Add("-D__TediOS__");
	//What only gcc knows is not wrong: that is what builds it.
	pOut->Add("-Wno-unknown-warning-option");
	pOut->Add("-Wno-unknown-attributes");
	pOut->Add("-Wno-ignored-attributes");
	pOut->Add("-Wno-c23-extensions"); //#embed, which Resources.cpp has.
	pOut->Add("-Wno-nonportable-include-path"); //Capitals do not matter.
	pOut->Add("-ferror-limit=0"); //It would stop after 20, and say so in the first line.
	if(bCpp)
	{
		pOut->Add("-D_GNU_SOURCE");
		pOut->Add("-nostdinc++");
	}
	for(uint uDirectory = bCpp ? 0 : 2; uDirectory < sizeof(gDirectories) / sizeof(gDirectories[0]); uDirectory++)
	{
		pOut->Add(Start + gDirectories[uDirectory]);
	}
}

//The options that were typed for gcc, as far as they change what the source means. The others are different for clang.
static void AddTypedOptions(List<String> *pOut, const char *sText)
{
	static const char * const gUseful[] = { "-I", "-D", "-U", "-std=", "-isystem", "-iquote", "-idirafter", "-include", "-fexceptions", "-fno-exceptions", "-frtti",
		"-fno-rtti", "-funsigned-char", "-fsigned-char", "-ffreestanding", "-W", "-w" };
	static const char * const gOther[] = { "-Wl,", "-Wa,", "-Wp," };	//For the linker and the others, not warnings.
	static const char * const gWithNext[] = { "-I", "-D", "-U", "-isystem", "-iquote", "-idirafter", "-include" };
	bool bNext = false;
	while(*sText)
	{
		while(IsSpace(*sText))
		{
			sText++;
		}
		String Word;
		for(bool bQuoted = false; *sText && (bQuoted || !IsSpace(*sText)); sText++)
		{
			if(*sText == '"')
			{
				bQuoted = !bQuoted;
				continue;
			}
			sText += (sText[0] == '\\' && sText[1] == '"') ? 1 : 0;
			Word += *sText;
		}
		bool bUse = bNext;
		for(uint uOption = 0; uOption < sizeof(gUseful) / sizeof(gUseful[0]) && !bUse; uOption++)
		{
			bUse = StartsWith(Word.Text(), gUseful[uOption]);
		}
		for(uint uOption = 0; uOption < sizeof(gOther) / sizeof(gOther[0]); uOption++)
		{
			bUse = bUse && !StartsWith(Word.Text(), gOther[uOption]);
		}
		if(bUse && !Word.IsEmpty())
		{
			pOut->Add(Word);
		}
		bool bAlone = false;	//Its value is the next word.
		for(uint uOption = 0; uOption < sizeof(gWithNext) / sizeof(gWithNext[0]) && !bNext; uOption++)
		{
			bAlone = bAlone || Word.Is(gWithNext[uOption]);
		}
		bNext = bAlone;
	}
}

//A header is C if the project has nothing else.
static bool IsCpp(const Project *pProject, FILEKIND eKind)
{
	bool bC = false;
	const List<String> &Names = pProject->Files();
	for(uint uFile = 0; uFile < Names.Count() && eKind != FILEKIND_C; uFile++)
	{
		const FILEKIND eOther = Project::KindOf(Names[uFile]);
		if(eOther == FILEKIND_CPP)
		{
			return true;
		}
		bC = bC || eOther == FILEKIND_C;
	}
	return eKind != FILEKIND_C && !bC;
}

//For "compilationDatabaseChanges". The same as ProjectBuilder::CompilerOptions(), without what does not matter here.
void CodeClient::AddCommand(TextBuffer *pOut, const Project *pFrom, const String &Development, const String &Path, FILEKIND eKind)
{
	const bool bCpp = eKind == FILEKIND_CPP || IsCpp(pFrom, eKind);
	List<String> Words;
	Words.Add(bCpp ? "clang++" : "clang");
	AddSDK(&Words, Development, bCpp);
	Words.Add(!bCpp ? String("-std=gnu23") : String("-std=") + (pFrom->Standard.IsEmpty() ? "gnu++17" : pFrom->Standard.Text()));
	if(bCpp)
	{
		Words.Add("-fno-rtti");
	}
	if(pFrom->bSystem)
	{
		AddTypedOptions(&Words, "-ffreestanding -fno-exceptions -Wno-write-strings");
	}
	if(pFrom->bWarnings)
	{
		Words.Add("-Wall");
	}
	const List<String> Defines = pFrom->AllDefines();
	for(uint uDefine = 0; uDefine < Defines.Count(); uDefine++)
	{
		Words.Add(String("-D") + Defines[uDefine]);
	}
	const List<String> Headers = pFrom->AllHeaders();
	for(uint uHeaders = 0; uHeaders < Headers.Count(); uHeaders++)
	{
		Words.Add(String("-I") + WithSlashes(Headers[uHeaders]));
	}
	AddTypedOptions(&Words, pFrom->AllCompilerOptions().Text());
	if(eKind != FILEKIND_CPP && eKind != FILEKIND_C)
	{
		Words.Add(bCpp ? "-xc++-header" : "-xc-header");
		Words.Add("-Wno-unused-function"); //They are for the files that include it.
		Words.Add("-Wno-unused-const-variable");
	}
	Words.Add(WithSlashes(Path));

	AddText(pOut, WithSlashes(Path));
	pOut->Add(":{\"workingDirectory\":");
	AddText(pOut, WithSlashes(pFrom->Directory()));
	pOut->Add(",\"compilationCommand\":");
	AddList(pOut, Words);
	pOut->Add('}');
}

const Project *CodeClient::ProjectOf(const String &Path) const
{
	if(this->pSolution)
	{
		return this->pSolution->ProjectOf(Path);
	}
	if(!this->pProject || !this->pProject->IsOpen())
	{
		return NULL;
	}
	const String Start = this->pProject->Directory() + "\\";
	const bool bIn = Path.Start((Path.Length() < Start.Length()) ? Path.Length() : Start.Length()).IsSameName(Start.Text());
	return (bIn || this->pProject->FindFile(this->pProject->RelativePath(Path))) ? this->pProject : NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

CodeClient::CodeClient(void)
{
	this->pProject = NULL;
	this->pSolution = NULL;
	this->pProcess = NULL;
	this->pInput = NULL;
	this->bReady = false;
	this->uQuestion = FIRST_QUESTION;
	this->uCrashes = 0;
}

CodeClient::~CodeClient(void)
{
	this->CodeClient::Stop();
}

bool CodeClient::IsInstalled(void)
{
	char sPath[APPLICATION_MAX_PATH];
	return FindSystemFile(CLANGD, sPath);
}

void CodeClient::Stop(void)
{
	delete this->pProcess; //Terminates it. It has nothing to save.
	delete this->pInput;
	this->pProcess = NULL;
	this->pInput = NULL;
	this->bReady = false;
	this->Waiting.Clear();
	this->Received.Clear();
	this->Files.Clear();
	this->uCrashes = 0;
}

bool CodeClient::Start(void)
{
	char sPath[APPLICATION_MAX_PATH];
	if(!FindSystemFile(CLANGD, sPath))
	{
		this->Reason = "clangd is not installed in \\Development\\Compilers\\clang.";
		return false;
	}
	if(this->uCrashes >= MAX_SERVER_CRASHES)
	{
		return false; //The reason is that of the last time.
	}
	this->Reason = "clangd has terminated several times.";
	this->Development = ::Files::Directory(::Files::Directory(::Files::Directory(::Files::Directory(sPath))));

	SYSMEMORYINFO Info;
	GetMemoryInfo(&Info);
	//Without its index: that would read all of the project, and write files into it.
	String Options("--log=error --background-index=0 --header-insertion=never --completion-style=bundled --completion-parse=always --use-dirty-headers --pch-storage=");
	Options += (Info.Status.uBytesFree >= MEMORY_FOR_HEADERS) ? "memory" : "disk";
	this->pInput = new ProcessInput();
	this->pProcess = new PipedProcess();
	const uint uResult = this->pInput->Create(INPUT_SIZE) ? this->pProcess->StartWithInput(sPath, Options.Text(), this->pInput->Id()) : PROCESS_NO_MEMORY;
	if(uResult != PROCESS_EXITED)
	{
		this->Reason = String("clangd ") + StartErrorText(uResult) + ".";
		this->HasEnded();
		return false;
	}

	TextBuffer Message;
	List<String> Default;	//For a file that is in no project.
	AddSDK(&Default, this->Development, true);
	Default.Add("-fno-rtti");
	StartMessage(&Message, "initialize", FIRST_QUESTION);
	Message.Add("\"processId\":null,\"rootUri\":null,\"capabilities\":{\"general\":{\"positionEncodings\":[\"utf-8\"]},\"textDocument\":{\"completion\":{\"editsNearCursor\":true,"
		"\"completionItem\":{\"labelDetailsSupport\":true}},"
		"\"hover\":{\"contentFormat\":[\"markdown\"]},"
		"\"signatureHelp\":{\"signatureInformation\":{\"parameterInformation\":{\"labelOffsetSupport\":true}}}}},\"initializationOptions\":{\"fallbackFlags\":");
	AddList(&Message, Default);
	Message.Add("}}}");
	this->bReady = true;	//Only for this one.
	this->Send(Message);
	this->bReady = false;
	this->OnStarted();
	return true;
}

//It has crashed, or did not start. What it was told is gone, so the next Tell() does it again.
void CodeClient::HasEnded(void)
{
	const uint uBefore = this->uCrashes;
	this->Stop();
	this->uCrashes = uBefore + 1;
}

void CodeClient::Send(const TextBuffer &Message)
{
	TextBuffer Out;
	Out.Add(SIZE_TEXT);
	Out.AddNumber(Message.Length());
	Out.Add(SIZE_END);
	Out.Add(Message.Text(), Message.Length());
	if(!this->bReady)
	{
		this->Waiting.Add(Out.Text(), Out.Length());
	}
	else if(this->pInput)
	{
		(void)this->pInput->Write(Out.Text(), Out.Length()); //If it has ended, Read() finds out.
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int CodeClient::IndexOfFile(const String &Path) const
{
	for(uint uFile = 0; uFile < this->Files.Count(); uFile++)
	{
		if(this->Files[uFile].Path.IsSameName(Path.Text()))
		{
			return (int)uFile;
		}
	}
	return -1;
}

bool CodeClient::Tell(const String &Path, FILEKIND eKind, uint uVersion, const char *pText, uint uLength)
{
	if(!this->pProcess && !this->Start())
	{
		return false;
	}
	const int iFile = this->IndexOfFile(Path);
	if(iFile >= 0 && this->Files[iFile].uVersion == uVersion)
	{
		return true;
	}
	const Project *pFrom = (iFile < 0) ? this->ProjectOf(Path) : NULL;
	if(pFrom)
	{
		TextBuffer Command;
		StartMessage(&Command, "workspace/didChangeConfiguration");
		Command.Add("\"settings\":{\"compilationDatabaseChanges\":{");
		AddCommand(&Command, pFrom, this->Development, Path, eKind);
		Command.Add("}}}}");
		this->Send(Command);
	}
	TextBuffer Message;
	StartMessage(&Message, (iFile < 0) ? "textDocument/didOpen" : "textDocument/didChange");
	Message.Add("\"textDocument\":{\"uri\":");
	AddAddress(&Message, Path);
	Message.Add(",\"version\":");
	Message.AddNumber(uVersion);
	if(iFile < 0)
	{
		Message.Add((eKind == FILEKIND_C) ? ",\"languageId\":\"c\",\"text\":" : ",\"languageId\":\"cpp\",\"text\":");
		AddText(&Message, pText, uLength);
		Message.Add("}}}");
		OpenFile New;
		New.Path = Path;
		New.uVersion = uVersion;
		this->Files.Add(New);
	}
	else{
		//All of it: it only takes longer than a part when the file is very large, and it can not go wrong.
		Message.Add("},\"contentChanges\":[{\"text\":");
		AddText(&Message, pText, uLength);
		Message.Add("}]}}");
		this->Files[iFile].uVersion = uVersion;
	}
	this->Send(Message);
	return true;
}

void CodeClient::Forget(const String &Path)
{
	const int iFile = this->IndexOfFile(Path);
	if(iFile < 0)
	{
		return;
	}
	List<OpenFile> Rest;
	for(uint uFile = 0; uFile < this->Files.Count(); uFile++)
	{
		if((int)uFile != iFile)
		{
			Rest.Add(this->Files[uFile]);
		}
	}
	this->Files = Rest;
	TextBuffer Message;
	StartMessage(&Message, "textDocument/didClose");
	Message.Add("\"textDocument\":{\"uri\":");
	AddAddress(&Message, Path);
	Message.Add("}}}");
	this->Send(Message);
}

//For clangd, one of its files was saved.
void CodeClient::Recheck(const String &Path)
{
	TextBuffer Message;
	StartMessage(&Message, "textDocument/didSave");
	Message.Add("\"textDocument\":{\"uri\":");
	AddAddress(&Message, Path);
	Message.Add("}}}");
	this->Send(Message);
}

uint CodeClient::Ask(const char *sMethod, const String &Path, int iLine, int iColumn, const char *sMore)
{
	TextBuffer Message;
	StartMessage(&Message, sMethod, ++this->uQuestion);
	Message.Add("\"textDocument\":{\"uri\":");
	AddAddress(&Message, Path);
	Message.Add("},\"position\":{\"line\":");
	Message.AddNumber(iLine);
	Message.Add(",\"character\":");
	Message.AddNumber(iColumn);
	Message.Add('}');
	Message.Add(sMore ? sMore : "");
	Message.Add("}}");
	this->Send(Message);
	return this->uQuestion;
}

uint CodeClient::AskSymbols(const String &Query)
{
	TextBuffer Message;
	StartMessage(&Message, "workspace/symbol", ++this->uQuestion);
	Message.Add("\"query\":");
	AddText(&Message, Query);
	Message.Add("}}");
	this->Send(Message);
	return this->uQuestion;
}

void CodeClient::CancelQuestion(uint *puAsked)
{
	if(*puAsked)
	{
		TextBuffer Message;
		StartMessage(&Message, "$/cancelRequest");
		Message.Add("\"id\":");
		Message.AddNumber(*puAsked);
		Message.Add("}}");
		this->Send(Message);
		*puAsked = 0;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The answers.

bool CodeClient::Read(uint uTimeout)
{
	//A complete message can be left from the last time.
	bool bAny = this->pProcess && this->ReadMessage();
	while(this->pProcess)
	{
		if(!this->Received.Reserve(READ_SIZE))
		{
			this->HasEnded();
			return false;
		}
		const uint uBytes = this->pProcess->Read(this->Received.Data() + this->Received.Length(), READ_SIZE, bAny ? 0 : uTimeout);
		if(uBytes == PIPE_TIMEOUT)
		{
			break;
		}
		if(uBytes == 0 || uBytes == PIPE_ERROR)
		{
			this->HasEnded();
			return false;
		}
		this->Received.SetLength(this->Received.Length() + uBytes);
		bAny = true;
	}
	while(this->pProcess && this->ReadMessage())
	{
	}
	return this->pProcess != NULL;
}

uint CodeClient::FindText(const char *pText, uint uLength, uint uFrom, const char *sFind)
{
	const uint uFind = strlen(sFind);
	for(uint uAt = uFrom; uAt + uFind <= uLength; uAt++)
	{
		if(pText[uAt] == sFind[0] && strncmp(pText + uAt, sFind, uFind) == 0)
		{
			return uAt;
		}
	}
	return uLength;
}

//Takes one out of Received. What clangd writes to its log is between them.
bool CodeClient::ReadMessage(void)
{
	const char *pText = this->Received.Text();
	const uint uLength = this->Received.Length();
	const uint uSize = FindText(pText, uLength, 0, SIZE_TEXT);
	const uint uEnd = FindText(pText, uLength, uSize, SIZE_END);
	if(uEnd == uLength)
	{
		return false;
	}
	const uint uStart = uEnd + strlen(SIZE_END);
	const uint uBytes = (uint)atoi(pText + uSize + strlen(SIZE_TEXT));
	if(uBytes > uLength - uStart)
	{
		return false;
	}
	//A copy: who gets it can ask again, or stop it.
	TextBuffer Message;
	Message.Add(pText + uStart, uBytes);
	const uint uRest = uLength - uStart - uBytes;
	memmove(this->Received.Data(), pText + uStart + uBytes, uRest);
	this->Received.SetLength(uRest);
	this->Handle(Message.Text(), Message.Length());
	return true;
}

const char *CodeClient::TextOf(const DataNode *pNode)
{
	return (pNode && pNode->Text()) ? pNode->Text() : "";
}

//Line by line: a line break would become a space.
String CodeClient::FromUTF8(const char *sText)
{
	String Out;
	while(*sText)
	{
		const int iBreak = IndexOf(sText, '\n');
		TextBuffer Line;
		Charset::ToText(&Line, ((iBreak < 0) ? String(sText) : String(sText, iBreak)).Text());
		Out += Line.Text();
		sText += (iBreak < 0) ? strlen(sText) : iBreak + 1;
		Out += (iBreak < 0) ? "" : "\n";
	}
	return Out;
}

void CodeClient::Handle(const char *pText, uint uLength)
{
	DataDocument Message;
	if(!Message.Parse(pText, uLength, DATA_FORMAT_JSON))
	{
		return;
	}
	const uint uId = (uint)Message.GetInt("id", 0);
	if(uId == FIRST_QUESTION && !this->bReady)
	{
		this->bReady = true;
		TextBuffer Initialized;
		StartMessage(&Initialized, "initialized");
		Initialized.Add("}}");
		this->Send(Initialized);
		if(this->Waiting.Length())
		{
			(void)this->pInput->Write(this->Waiting.Text(), this->Waiting.Length());
			this->Waiting.Clear();
		}
	}
	else if(uId)
	{
		this->uCrashes = 0;
		this->OnAnswer(uId, Message);
	}
	else if(StartsWith(TextOf(Message.Find("method")), "textDocument/publishDiagnostics"))
	{
		//It has the address as it was sent.
		const char *sAddress = TextOf(Message.Find("params.uri"));
		for(uint uFile = 0; uFile < this->Files.Count(); uFile++)
		{
			TextBuffer Address;
			AddAddress(&Address, this->Files[uFile].Path);
			if(String(Address.Text() + 1, Address.Length() - 2).IsSameName(sAddress)) //Without the quotes.
			{
				List<CodeProblem> Problems;
				this->ReadProblems(Message.Find("params.diagnostics"), &Problems);
				this->OnProblems(String(this->Files[uFile].Path), (uint)Message.GetInt("params.version", 0), Problems);
				return;
			}
		}
	}
}

static int HexDigit(char cChar)
{
	const char cLower = ToLower(cChar);
	return (cLower >= '0' && cLower <= '9') ? cLower - '0' : (cLower >= 'a' && cLower <= 'f') ? cLower - 'a' + 10 : -1;
}

//The opposite of AddAddress(). Empty if it is not one of a file.
String CodeClient::PathOf(const char *sAddress)
{
	String Name;
	if(!StartsWith(sAddress, "file:///"))
	{
		return Name;
	}
	for(const char *sText = sAddress + strlen("file:///"); *sText; sText++)
	{
		const int iHigh = (*sText == '%') ? HexDigit(sText[1]) : -1;
		const int iLow = (iHigh >= 0) ? HexDigit(sText[2]) : -1;
		Name += (iLow >= 0) ? (char)(iHigh * 16 + iLow) : (*sText == '/') ? '\\' : *sText;
		sText += (iLow >= 0) ? 2 : 0;
	}
	return FromUTF8(Name.Text());
}

bool CodeClient::ReadPlace(const DataNode *pPlace, CodePlace *pOut)
{
	const DataNode *pAddress = pPlace->Child("uri");
	pOut->Path = PathOf(TextOf(pAddress));
	pOut->iLine = atoi(TextOf(pPlace->Find("range.start.line")));
	pOut->iColumn = atoi(TextOf(pPlace->Find("range.start.character")));
	return !pOut->Path.IsEmpty();
}

//The first line of the text says what is wrong. The notes are after it, with empty lines between them.
void CodeClient::ReadProblems(const DataNode *pProblems, List<CodeProblem> *pOut)
{
	static const char * const gFixes[] = { " (fix available)", " (fixes available)" };
	for(const DataNode *pProblem = pProblems ? pProblems->First() : NULL; pProblem; pProblem = pProblem->Next())
	{
		const int iSeverity = atoi(TextOf(pProblem->Child("severity")));	//1 is an error, 2 a warning. The others are only ideas.
		const char *sCode = TextOf(pProblem->Child("code"));
		//A header that only includes others, like Forms.h, would be one that is not used.
		if(iSeverity < 1 || iSeverity > 2 || StartsWith(sCode, "unused-includes") || StartsWith(sCode, "missing-includes"))
		{
			continue;
		}
		CodeProblem New;
		const String All = FromUTF8(TextOf(pProblem->Child("message")));
		const uint uEnd = FindText(All.Text(), All.Length(), 0, "\n");
		New.Text = All.Start(uEnd);
		for(uint uFix = 0; uFix < sizeof(gFixes) / sizeof(gFixes[0]); uFix++)
		{
			const uint uFixLength = strlen(gFixes[uFix]);
			if(New.Text.Length() > uFixLength && New.Text.From(New.Text.Length() - uFixLength).Is(gFixes[uFix]))
			{
				New.Text = New.Text.Start(New.Text.Length() - uFixLength);
			}
		}
		for(uint uAt = uEnd; uAt < All.Length(); uAt++)
		{
			const char cChar = All.Text()[uAt];
			if(cChar != '\n' || (!New.Note.IsEmpty() && New.Note.Last() != '\n'))
			{
				New.Note += cChar;
			}
		}
		New.bError = iSeverity == 1;
		New.iLine = atoi(TextOf(pProblem->Find("range.start.line")));
		New.iColumn = atoi(TextOf(pProblem->Find("range.start.character")));
		New.iEndLine = atoi(TextOf(pProblem->Find("range.end.line")));
		New.iEndColumn = atoi(TextOf(pProblem->Find("range.end.character")));
		if(!New.Text.IsEmpty())
		{
			pOut->Add(New);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Spare virtual functions, so that applications that derive from these classes keep running when one is added.
void CodeClient::ReservedCodeClient1(void) {}
void CodeClient::ReservedCodeClient2(void) {}
void CodeClient::ReservedCodeClient3(void) {}
void CodeClient::ReservedCodeClient4(void) {}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
