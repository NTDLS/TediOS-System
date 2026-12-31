////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _WINDOWSAPI_CPP_
#define _WINDOWSAPI_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The part of the API of TightOS that ApplicationBuilder and ImageBuilder use, on Windows. So BuildTools.bat makes these two for Windows from the same source
        as those of TightOS, in Source\Apps. The headers are those of TightOS, and say what each function does. What is missing here is missing when the
        tools are linked. Paths and texts have the same limits as in TightOS.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../Source/Common/STDLib.H"
#include "../../Source/Common/String.H"
#include "../../Source/Common/sprintf.H"
#include "../../Source/Common/Application/API.h"

#include "Host.h"

#define MAX_PROCESSES	256		//That run at the same time.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Memory and text:

void *malloc(size_t uBytes)
{
	return HostAllocate(uBytes);
}

void *calloc(size_t uElementCount, size_t uElementSize)
{
	void *pMemory = HostAllocate(uElementCount * uElementSize);
	memset(pMemory, 0, uElementCount * uElementSize);
	return pMemory;
}

void *realloc(void *pAddress, size_t uTotalBytes)
{
	return HostReallocate(pAddress, uTotalBytes);
}

void free(void *pAddress)
{
	HostFree(pAddress);
}

void *operator new(__SIZE_TYPE__ uBytes)
{
	return HostAllocate(uBytes);
}

void *operator new[](__SIZE_TYPE__ uBytes)
{
	return HostAllocate(uBytes);
}

void operator delete(void *pMemory)
{
	HostFree(pMemory);
}

void operator delete[](void *pMemory)
{
	HostFree(pMemory);
}

char *DuplicateText(const char *sText)
{
	char *sCopy = (char *)HostAllocate(strlen(sText) + 1);
	return strcpy(sCopy, sText);
}

static void PrintPiece(const char *sText, void *)
{
	HostPrint(sText);
}

void printf(const char *sFormat, ...)
{
	va_list Arguments;
	va_start(Arguments, sFormat);
	FormatText(PrintPiece, NULL, sFormat, Arguments);
	va_end(Arguments);
}

extern "C" void Exit(int iExitCode)
{
	HostExit(iExitCode);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The application, and others:

const char *GetArguments(void)
{
	return HostArguments();
}

//As in TightOS: a word with spaces is in double quotes, and a \ is only a \. That is also right for "C:\TightOS\", which applications of Windows read as a
//	word that has not ended.
bool NextArgument(const char **sArguments, char *sOut, uint uMaxSize)
{
	const char *sNext = *sArguments;
	while(*sNext == ' ' || *sNext == '\t')
	{
		sNext++;
	}
	if(!*sNext)
	{
		return false;
	}
	uint uLength = 0;
	for(bool bQuotes = false; *sNext && (bQuotes || (*sNext != ' ' && *sNext != '\t')); sNext++)
	{
		if(*sNext == '"')
		{
			bQuotes = !bQuotes;
		}
		else if(uLength + 1 < uMaxSize)
		{
			sOut[uLength++] = *sNext;
		}
	}
	sOut[uLength] = '\0';
	*sArguments = sNext;
	return true;
}

//As applications of Windows read them: \" is a quote, and a \ before it is written twice.
char *JoinArguments(uint uCount, const char *const *psWords)
{
	uint uSize = 1;
	for(uint uWord = 0; uWord < uCount; uWord++)
	{
		uSize += strlen(psWords[uWord]) * 2 + 3;
	}
	char *sResult = (char *)HostAllocate(uSize);
	char *sOut = sResult;
	for(uint uWord = 0; uWord < uCount; uWord++)
	{
		const char *sWord = psWords[uWord];
		const bool bQuotes = !*sWord || IndexOf(sWord, ' ') >= 0 || IndexOf(sWord, '\t') >= 0;
		if(uWord)
		{
			*sOut++ = ' ';
		}
		if(bQuotes)
		{
			*sOut++ = '"';
		}
		uint uSlashes = 0;
		for(; *sWord; sWord++)
		{
			for(uint uSlash = 0; *sWord == '"' && uSlash <= uSlashes; uSlash++)
			{
				*sOut++ = '\\';
			}
			uSlashes = (*sWord == '\\') ? uSlashes + 1 : 0;
			*sOut++ = *sWord;
		}
		if(bQuotes)
		{
			for(; uSlashes; uSlashes--)
			{
				*sOut++ = '\\';
			}
			*sOut++ = '"';
		}
	}
	*sOut = '\0';
	return sResult;
}

char *GetEnv(const char *sName)
{
	return HostVariable(sName);
}

bool FindApplication(const char *sName, char *sOut)
{
	return HostFindInPath(sName, sOut, APPLICATION_MAX_PATH);
}

bool FullPath(const char *sPath, char *sOut)
{
	if(!HostFullPath(sPath, sOut, APPLICATION_MAX_PATH))
	{
		return false;
	}
	const uint uLength = strlen(sOut);
	if(uLength > 3 && sOut[uLength - 1] == '\\')
	{
		sOut[uLength - 1] = '\0';
	}
	if(sOut[1] == ':')
	{
		sOut[0] = ToUpper(sOut[0]);
	}
	return true;
}

bool SetCurrentDirectory(const char *sPath)
{
	return HostSetDirectory(sPath);
}

const char *StartErrorText(uint)
{
	static char sText[600]; //Only one starts at a time, see Job.cpp.
	char sReason[512];
	HostErrorText(HostError(), sReason, sizeof(sReason));
	snprintf(sText, sizeof(sText), "could not be started: %s", sReason);
	return sText;
}

static HOSTPROCESS *Processes[MAX_PROCESSES];	//By their ids, from 1.
static Mutex ProcessMutex;

PipedProcess::PipedProcess(void)
{
	this->uId = 0;
}

PipedProcess::~PipedProcess(void)
{
	if(this->uId)
	{
		(void)this->Close();
	}
}

//None of the applications that these tools start reads its input.
uint PipedProcess::Start(const char *sPath, const char *sArguments, const void *, uint, const char *sDirectory)
{
	HOSTPROCESS *pProcess = HostStart(sPath, sArguments, sDirectory);
	if(!pProcess)
	{
		return PROCESS_INVALID;
	}
	ProcessMutex.Lock();
	for(uint uProcess = 0; uProcess < MAX_PROCESSES && !this->uId; uProcess++)
	{
		if(!Processes[uProcess])
		{
			Processes[uProcess] = pProcess;
			this->uId = uProcess + 1;
		}
	}
	ProcessMutex.Unlock();
	if(!this->uId)
	{
		(void)HostEnd(pProcess);
		return PROCESS_NO_MEMORY;
	}
	return PROCESS_EXITED;
}

uint PipedProcess::Read(void *pOut, uint uBytes, uint)
{
	return this->uId ? HostReadOutput(Processes[this->uId - 1], pOut, uBytes) : PIPE_ERROR;
}

uint PipedProcess::Close(int *pExitCode)
{
	if(!this->uId)
	{
		return PROCESS_NOT_FOUND;
	}
	const int iExitCode = HostEnd(Processes[this->uId - 1]);
	ProcessMutex.Lock();
	Processes[this->uId - 1] = NULL;
	ProcessMutex.Unlock();
	this->uId = 0;
	if(pExitCode)
	{
		*pExitCode = iExitCode;
	}
	return PROCESS_EXITED;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Threads and time:

bool CreateThread(THREADPROC pProc, void *pArgument, uint *pId, uint uStackSize)
{
	*pId = HostStartThread(pProc, pArgument, uStackSize);
	return *pId != 0;
}

//Always until it ends. Ctrl+C ends all of the application on Windows.
uint WaitThread(uint uId, uint, int *pExitCode)
{
	const int iExitCode = HostJoinThread(uId);
	if(pExitCode)
	{
		*pExitCode = iExitCode;
	}
	return PROCESS_EXITED;
}

//All but two, so that Windows can still be used during a build.
uint GetCpuCount(void)
{
	const uint uProcessors = HostProcessors();
	return (uProcessors > 3) ? uProcessors - 2 : 1;
}

void Mutex::Lock(void)
{
	while(AtomicSwap(&this->uState, 1))
	{
		HostSleep(1);
	}
}

void Mutex::Unlock(void)
{
	AtomicSwap(&this->uState, 0);
}

bool Sleep(uint uMilliseconds)
{
	HostSleep(uMilliseconds);
	return true;
}

uint GetTickCount(void)
{
	return HostTicks();
}

//These two and the times of files are UTC: files that were changed before and after the clocks go back are still in their order.
void GetDate(SystemDate *pOut)
{
	ushort Now[6];
	HostUtcTime(Now);
	pOut->Year = Now[0];
	pOut->Month = Now[1];
	pOut->Date = Now[2];
	pOut->Day = 0; //Nothing here asks for it.
}

static void SetTime(SYSFILETIME *pOut, const ushort Time[6]);

void GetUtcTime(SYSFILETIME *pOut)
{
	unsigned short Time[6];
	HostUtcTime(Time);
	SetTime(pOut, Time);
}

void GetTime(SystemTime *pOut)
{
	ushort Now[6];
	HostUtcTime(Now);
	pOut->Hour = Now[3];
	pOut->Minute = Now[4];
	pOut->Second = Now[5];
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Files:

File::File(void)
{
	this->uHandle = 0;
}

File::~File(void)
{
	this->Close();
}

bool File::Open(const char *sPath, uint uMode)
{
	this->Close();
	this->uHandle = HostOpen(sPath, (uMode & FILE_WRITE) != 0, (uMode & FILE_CREATE) != 0, (uMode & FILE_TRUNCATE) != 0);
	return this->uHandle != 0;
}

void File::Close(void)
{
	if(this->uHandle)
	{
		HostClose(this->uHandle);
		this->uHandle = 0;
	}
}

uint File::Read(void *pOut, uint uBytes)
{
	uint uRead;
	return HostRead(this->uHandle, pOut, uBytes, &uRead) ? uRead : FILE_ERROR;
}

uint File::Write(const void *pIn, uint uBytes)
{
	return HostWrite(this->uHandle, pIn, uBytes) ? uBytes : FILE_ERROR;
}

bool File::Seek(ui64 uPosition)
{
	return HostSeek(this->uHandle, uPosition);
}

ui64 File::Size(void)
{
	unsigned long long uSize;
	return HostSize(this->uHandle, &uSize) ? uSize : FILE_NO_SIZE;
}

//Only what somebody asks for: the others are for LastErrorText().
uint FileSystem::LastError(void)
{
	return HostIsInUse(HostError()) ? SFSERROR_IN_USE : SFSERROR_DISK_ERROR;
}

//Says more than the texts of TightOS do. Finding a variable of a thread (__thread) makes the error of Windows 0, so that comes after getting it.
const char *FileSystem::LastErrorText(void)
{
	static __thread char sText[512];
	const uint uError = HostError();
	HostErrorText(uError, sText, sizeof(sText));
	return sText;
}

//Of the last CopyFile() of this thread.
const char *FileSystem::ErrorText(uint)
{
	return LastErrorText();
}

static void SetTime(SYSFILETIME *pOut, const ushort Time[6])
{
	pOut->uYear = Time[0];
	pOut->uMonth = (byte)Time[1];
	pOut->uDay = (byte)Time[2];
	pOut->uHour = (byte)Time[3];
	pOut->uMinute = (byte)Time[4];
	pOut->uSecond = (byte)Time[5];
}

//False if the name is too long for TightOS.
static bool SetInfo(SYSFILEINFO *pOut, const HOSTFILE *pFile)
{
	memset(pOut, 0, sizeof(SYSFILEINFO));
	if(strlen(pFile->sName) >= FILE_MAX_NAME)
	{
		return false;
	}
	strcpy(pOut->sName, pFile->sName);
	pOut->uAttributes = pFile->bDirectory ? FILEATTRIB_DIRECTORY : 0;
	pOut->uSize = pFile->uSize;
	SetTime(&pOut->Created, pFile->Created);
	SetTime(&pOut->Modified, pFile->Modified);
	return true;
}

bool FileSystem::GetFileInfo(const char *sPath, SYSFILEINFO *pOut)
{
	HOSTFILE Found;
	return HostGetInfo(sPath, &Found) && SetInfo(pOut, &Found);
}

//As in TightOS, *uPosition says where to go on. A thread has one listing open: when a call is for another place, like after the directories below this
//	one, it is opened again and read up to there.
uint FileSystem::ReadDirectory(const char *sPath, uint *uPosition, SYSFILEINFO *pOut, uint uMaxCount)
{
	static __thread void *pFind = NULL;
	static __thread HOSTFILE Next;
	static __thread char sOpen[APPLICATION_MAX_PATH];
	static __thread uint uOpen = 0;	//The place of Next in the listing of sOpen.
	if(*uPosition == 0 || !pFind || uOpen != *uPosition || strcmp(sOpen, sPath) != 0)
	{
		if(pFind)
		{
			HostFindClose(pFind);
		}
		pFind = HostFindFirst(sPath, &Next);
		if(!pFind)
		{
			return *uPosition ? 0 : FILE_ERROR;
		}
		snprintf(sOpen, sizeof(sOpen), "%s", sPath);
		for(uOpen = 0; pFind && uOpen < *uPosition; uOpen++)
		{
			if(!HostFindNext(pFind, &Next))
			{
				HostFindClose(pFind);
				pFind = NULL;
			}
		}
	}
	uint uCount = 0;
	while(pFind && uCount < uMaxCount)
	{
		if(!SetInfo(&pOut[uCount++], &Next))
		{
			printf("The name is too long for TightOS: %s\\%s\n", sPath, Next.sName);
			HostExit(1);
		}
		if(!HostFindNext(pFind, &Next))
		{
			HostFindClose(pFind);
			pFind = NULL;
		}
	}
	*uPosition += uCount;
	uOpen = *uPosition;
	return uCount;
}

bool FileSystem::CreateDirectory(const char *sPath)
{
	return HostMakeDirectory(sPath);
}

bool FileSystem::DeleteFile(const char *sPath)
{
	return HostDelete(sPath);
}

bool FileSystem::CopyFile(const char *sFrom, const char *sTo, FILEOPERATION *pOperation)
{
	if(HostCopy(sFrom, sTo))
	{
		return true;
	}
	if(pOperation)
	{
		strncpy(pOperation->sPath, sTo, sizeof(pOperation->sPath));
	}
	return false;
}

//Only ListMatches() needs these two, which is next to MatchesPattern(), and the tools do not call it.
uint FileSystem::ListDisks(SYSDISKINFO *, uint)
{
	return 0;
}

const char *GetCurrentDirectory(void)
{
	return NULL;
}

//A name of its own on each call, as in TightOS.
bool FileSystem::MakeTemporary(const char *sPath, char *sOut)
{
	static uint uCount;
	static Mutex CountMutex;
	CountMutex.Lock();
	const uint uNumber = ++uCount;
	CountMutex.Unlock();
	return snprintf(sOut, APPLICATION_MAX_PATH, "%s.%u.new", sPath, uNumber) < APPLICATION_MAX_PATH;
}

bool FileSystem::Replace(const char *sTemporary, const char *sPath)
{
	return FileSystem::CopyFile(sTemporary, sPath, NULL) && FileSystem::DeleteFile(sTemporary);
}

bool FileSystem::SetFileTime(const char *sPath, const SYSFILETIME *pModified)
{
	const ushort Time[6] = { pModified->uYear, pModified->uMonth, pModified->uDay, pModified->uHour, pModified->uMinute, pModified->uSecond };
	return HostSetTime(sPath, Time);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
