////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _HOST_CPP_
#define _HOST_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See Host.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define WIN32_LEAN_AND_MEAN
#define UNICODE
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <process.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "Host.h"

//Windows allows 32,767 characters for the application and its arguments.
#define MAX_COMMAND		30000

extern "C" int ApplicationMain(void);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Both are for free(). There is never not enough memory for so little.
static wchar_t *Wide(const char *sText)
{
	const int iLength = MultiByteToWideChar(CP_UTF8, 0, sText, -1, NULL, 0);
	wchar_t *sWide = (wchar_t *)HostAllocate(iLength * sizeof(wchar_t));
	MultiByteToWideChar(CP_UTF8, 0, sText, -1, sWide, iLength);
	return sWide;
}

static char *Narrow(const wchar_t *sWide)
{
	const int iLength = WideCharToMultiByte(CP_UTF8, 0, sWide, -1, NULL, 0, NULL, NULL);
	char *sText = (char *)HostAllocate(iLength);
	WideCharToMultiByte(CP_UTF8, 0, sWide, -1, sText, iLength, NULL, NULL);
	return sText;
}

//False with an error if it does not fit.
static bool CopyNarrow(const wchar_t *sWide, char *sOut, unsigned int uSize)
{
	if(!WideCharToMultiByte(CP_UTF8, 0, sWide, -1, sOut, (int)uSize, NULL, NULL))
	{
		SetLastError(ERROR_FILENAME_EXCED_RANGE);
		return false;
	}
	return true;
}

//A path for a function of Windows. Freeing it does not change the reason why that function failed.
class WidePath {
public:
	WidePath(const char *sPath) : sWide(Wide(sPath)) { }
	~WidePath(void)
	{
		const DWORD uError = GetLastError();
		free(this->sWide);
		SetLastError(uError);
	}
	operator const wchar_t *(void) const { return this->sWide; }

private:
	WidePath(const WidePath &);
	WidePath &operator=(const WidePath &);
	wchar_t *sWide;
};

static HANDLE HandleOf(unsigned int uHandle)
{
	return (HANDLE)(ULONG_PTR)uHandle;
}

static unsigned int NumberOf(HANDLE hHandle)
{
	return (hHandle == INVALID_HANDLE_VALUE) ? 0 : (unsigned int)(ULONG_PTR)hHandle;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int main(void)
{
	const int iExitCode = ApplicationMain();
	fflush(stdout);
	return iExitCode;
}

unsigned int HostError(void)
{
	return GetLastError();
}

void HostErrorText(unsigned int uError, char *sOut, unsigned int uSize)
{
	wchar_t sWide[512];
	DWORD uLength = FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, uError, 0, sWide, 512, NULL);
	while(uLength && (sWide[uLength - 1] <= L' ' || sWide[uLength - 1] == L'.'))
	{
		sWide[--uLength] = L'\0';
	}
	if(!uLength || !CopyNarrow(sWide, sOut, uSize))
	{
		snprintf(sOut, uSize, "Error %u", uError);
	}
}

bool HostIsInUse(unsigned int uError)
{
	return uError == ERROR_SHARING_VIOLATION || uError == ERROR_LOCK_VIOLATION;
}

//The name can be in quotes, and nothing else of it matters.
const char *HostModulePath(void)
{
	static char *sPath = NULL;
	if(!sPath)
	{
		wchar_t sWide[MAX_PATH];
		const DWORD uLength = GetModuleFileNameW(NULL, sWide, MAX_PATH);
		sPath = Narrow((uLength && uLength < MAX_PATH) ? sWide : L"");
	}
	return sPath;
}

const char *HostArguments(void)
{
	static char *sArguments = NULL;
	if(!sArguments)
	{
		const wchar_t *sLine = GetCommandLineW();
		for(bool bQuotes = false; *sLine && (bQuotes || (*sLine != L' ' && *sLine != L'\t')); sLine++)
		{
			bQuotes = (*sLine == L'"') ? !bQuotes : bQuotes;
		}
		sArguments = Narrow(sLine);
	}
	return sArguments;
}

char *HostVariable(const char *sName)
{
	const WidePath Name(sName);
	const DWORD uSize = GetEnvironmentVariableW(Name, NULL, 0);
	if(!uSize)
	{
		return NULL;
	}
	wchar_t *sWide = (wchar_t *)HostAllocate(uSize * sizeof(wchar_t));
	sWide[0] = L'\0';
	GetEnvironmentVariableW(Name, sWide, uSize);
	char *sValue = Narrow(sWide);
	free(sWide);
	return sValue;
}

bool HostFindInPath(const char *sName, char *sOut, unsigned int uSize)
{
	char *sPath = HostVariable("PATH");
	if(!sPath)
	{
		return false;
	}
	wchar_t sFound[MAX_PATH];
	const DWORD uLength = SearchPathW(WidePath(sPath), WidePath(sName), NULL, MAX_PATH, sFound, NULL);
	free(sPath);
	return uLength && uLength < MAX_PATH && CopyNarrow(sFound, sOut, uSize);
}

bool HostFullPath(const char *sPath, char *sOut, unsigned int uSize)
{
	wchar_t sFull[4096];
	const DWORD uLength = GetFullPathNameW(WidePath(sPath), 4096, sFull, NULL);
	return uLength && uLength < 4096 && CopyNarrow(sFull, sOut, uSize);
}

bool HostSetDirectory(const char *sPath)
{
	return SetCurrentDirectoryW(WidePath(sPath)) != 0;
}

static void FromSystemTime(const SYSTEMTIME *pTime, unsigned short Out[6])
{
	Out[0] = pTime->wYear;
	Out[1] = pTime->wMonth;
	Out[2] = pTime->wDay;
	Out[3] = pTime->wHour;
	Out[4] = pTime->wMinute;
	Out[5] = pTime->wSecond;
}

void HostUtcTime(unsigned short Time[6])
{
	SYSTEMTIME Now;
	GetSystemTime(&Now);
	FromSystemTime(&Now, Time);
}

unsigned int HostTicks(void)
{
	return (unsigned int)GetTickCount64();
}

void HostSleep(unsigned int uMilliseconds)
{
	Sleep(uMilliseconds);
}

unsigned int HostProcessors(void)
{
	return GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
}

void HostPrint(const char *sText)
{
	fputs(sText, stdout);
	fflush(stdout); //Also visible at once when it goes to a file.
}

void HostExit(int iExitCode)
{
	fflush(stdout);
	ExitProcess((UINT)iExitCode);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//new and malloc() of TightOS never get this far with NULL either, see Runtime.cpp there.
static void *Checked(void *pMemory)
{
	if(!pMemory)
	{
		HostPrint("There is not enough memory.\n");
		HostExit(1);
	}
	return pMemory;
}

void *HostAllocate(unsigned long long uBytes)
{
	return Checked(malloc(uBytes ? uBytes : 1));
}

void *HostReallocate(void *pMemory, unsigned long long uBytes)
{
	return Checked(realloc(pMemory, uBytes ? uBytes : 1));
}

void HostFree(void *pMemory)
{
	free(pMemory);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//While this writes a file, nobody else can. Another one can read it, or delete it while this one only reads it.
unsigned int HostOpen(const char *sPath, bool bWrite, bool bCreate, bool bTruncate)
{
	const DWORD uShare = bWrite ? FILE_SHARE_READ : FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;
	const DWORD uHow = !bCreate ? (bTruncate ? TRUNCATE_EXISTING : OPEN_EXISTING) : bTruncate ? CREATE_ALWAYS : OPEN_ALWAYS;
	return NumberOf(CreateFileW(WidePath(sPath), bWrite ? GENERIC_WRITE : GENERIC_READ, uShare, NULL, uHow, FILE_ATTRIBUTE_NORMAL, NULL));
}

bool HostRead(unsigned int uHandle, void *pOut, unsigned int uBytes, unsigned int *pRead)
{
	DWORD uRead = 0;
	const bool bOK = ReadFile(HandleOf(uHandle), pOut, uBytes, &uRead, NULL) != 0;
	*pRead = uRead;
	return bOK;
}

bool HostWrite(unsigned int uHandle, const void *pIn, unsigned int uBytes)
{
	DWORD uWritten = 0;
	return WriteFile(HandleOf(uHandle), pIn, uBytes, &uWritten, NULL) && uWritten == uBytes;
}

bool HostSeek(unsigned int uHandle, unsigned long long uPosition)
{
	LARGE_INTEGER Position;
	Position.QuadPart = (LONGLONG)uPosition;
	return SetFilePointerEx(HandleOf(uHandle), Position, NULL, FILE_BEGIN) != 0;
}

bool HostSize(unsigned int uHandle, unsigned long long *pSize)
{
	LARGE_INTEGER Size;
	const bool bOK = GetFileSizeEx(HandleOf(uHandle), &Size) != 0;
	*pSize = bOK ? (unsigned long long)Size.QuadPart : 0;
	return bOK;
}

void HostClose(unsigned int uHandle)
{
	CloseHandle(HandleOf(uHandle));
}

static void SetInfo(HOSTFILE *pOut, DWORD uAttributes, DWORD uHigh, DWORD uLow, const FILETIME *pCreated, const FILETIME *pModified)
{
	SYSTEMTIME Time;
	pOut->bDirectory = (uAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
	pOut->uSize = pOut->bDirectory ? 0 : ((unsigned long long)uHigh << 32) | uLow;
	FileTimeToSystemTime(pCreated, &Time);
	FromSystemTime(&Time, pOut->Created);
	FileTimeToSystemTime(pModified, &Time);
	FromSystemTime(&Time, pOut->Modified);
}

bool HostGetInfo(const char *sPath, HOSTFILE *pOut)
{
	WIN32_FILE_ATTRIBUTE_DATA Data;
	if(!GetFileAttributesExW(WidePath(sPath), GetFileExInfoStandard, &Data))
	{
		return false;
	}
	pOut->sName[0] = '\0';
	SetInfo(pOut, Data.dwFileAttributes, Data.nFileSizeHigh, Data.nFileSizeLow, &Data.ftCreationTime, &Data.ftLastWriteTime);
	return true;
}

bool HostSetTime(const char *sPath, const unsigned short Time[6])
{
	SYSTEMTIME New = { };
	FILETIME File;
	New.wYear = Time[0];
	New.wMonth = Time[1];
	New.wDay = Time[2];
	New.wHour = Time[3];
	New.wMinute = Time[4];
	New.wSecond = Time[5];
	const HANDLE hFile = CreateFileW(WidePath(sPath), FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
	if(hFile == INVALID_HANDLE_VALUE)
	{
		return false;
	}
	const bool bOK = SystemTimeToFileTime(&New, &File) && SetFileTime(hFile, NULL, NULL, &File);
	CloseHandle(hFile);
	return bOK;
}

bool HostCopy(const char *sFrom, const char *sTo)
{
	return CopyFileW(WidePath(sFrom), WidePath(sTo), FALSE) != 0;
}

bool HostDelete(const char *sPath)
{
	return DeleteFileW(WidePath(sPath)) != 0;
}

bool HostMakeDirectory(const char *sPath)
{
	return CreateDirectoryW(WidePath(sPath), NULL) != 0;
}

static bool SetFound(HOSTFILE *pOut, const WIN32_FIND_DATAW *pData)
{
	SetInfo(pOut, pData->dwFileAttributes, pData->nFileSizeHigh, pData->nFileSizeLow, &pData->ftCreationTime, &pData->ftLastWriteTime);
	return CopyNarrow(pData->cFileName, pOut->sName, sizeof(pOut->sName));
}

void *HostFindFirst(const char *sDirectory, HOSTFILE *pOut)
{
	const size_t uSize = strlen(sDirectory) + 3;
	char *sPattern = (char *)HostAllocate(uSize);
	snprintf(sPattern, uSize, "%s\\*", sDirectory);
	WIN32_FIND_DATAW Data;
	const HANDLE hFind = FindFirstFileExW(WidePath(sPattern), FindExInfoBasic, &Data, FindExSearchNameMatch, NULL, FIND_FIRST_EX_LARGE_FETCH);
	const DWORD uError = GetLastError();
	free(sPattern);
	SetLastError(uError);
	return (hFind != INVALID_HANDLE_VALUE && SetFound(pOut, &Data)) ? (void *)hFind : NULL;
}

bool HostFindNext(void *pFind, HOSTFILE *pOut)
{
	WIN32_FIND_DATAW Data;
	return FindNextFileW((HANDLE)pFind, &Data) && SetFound(pOut, &Data);
}

void HostFindClose(void *pFind)
{
	FindClose((HANDLE)pFind);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Thread_Start {
	int (*pProc)(void *pArgument);
	void *pArgument;
} THREADSTART;

static unsigned __stdcall RunThread(void *pStart)
{
	const THREADSTART Start = *(THREADSTART *)pStart;
	free(pStart);
	return (unsigned)Start.pProc(Start.pArgument);
}

unsigned int HostStartThread(int (*pProc)(void *pArgument), void *pArgument, unsigned int uStackSize)
{
	THREADSTART *pStart = (THREADSTART *)HostAllocate(sizeof(THREADSTART));
	pStart->pProc = pProc;
	pStart->pArgument = pArgument;
	const uintptr_t uThread = _beginthreadex(NULL, uStackSize, RunThread, pStart, 0, NULL);
	if(!uThread)
	{
		free(pStart);
	}
	return (unsigned int)uThread;
}

int HostJoinThread(unsigned int uHandle)
{
	DWORD uExitCode = 0;
	WaitForSingleObject(HandleOf(uHandle), INFINITE);
	GetExitCodeThread(HandleOf(uHandle), &uExitCode);
	CloseHandle(HandleOf(uHandle));
	return (int)uExitCode;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

struct _tag_Host_Process {
	HANDLE hProcess;
	HANDLE hOutput;
	char *sArgumentsFile;	//NULL if the arguments were short enough.
};

//Arguments that are too long for Windows go into a file, as with the many files of a large library: the compiler, the linker and ar all read @file.
//	In such a file, a backslash is for the character after it, so the ones of paths become slashes. Returns the path of the file, for free(). NULL if
//	it could not be written.
static char *WriteArguments(const char *sArguments)
{
	wchar_t sDirectory[MAX_PATH + 1], sFile[MAX_PATH + 1];
	if(!GetTempPathW(MAX_PATH + 1, sDirectory) || !GetTempFileNameW(sDirectory, L"TOS", 0, sFile))
	{
		return NULL;
	}
	const size_t uLength = strlen(sArguments);
	char *sText = (char *)HostAllocate(uLength + 1);
	for(size_t uChar = 0; uChar <= uLength; uChar++)
	{
		sText[uChar] = (sArguments[uChar] == '\\' && sArguments[uChar + 1] != '"') ? '/' : sArguments[uChar];
	}
	char *sPath = Narrow(sFile);
	const unsigned int uFile = HostOpen(sPath, true, true, true);
	const bool bOK = uFile && HostWrite(uFile, sText, (unsigned int)uLength);
	if(uFile)
	{
		HostClose(uFile);
	}
	free(sText);
	if(!bOK)
	{
		DeleteFileW(sFile);
		free(sPath);
		return NULL;
	}
	return sPath;
}

//What the application writes as an error comes at the same place as its other output.
static bool StartProcess(HOSTPROCESS *pProcess, const char *sPath, const char *sArguments, const char *sDirectory)
{
	SECURITY_ATTRIBUTES Inherit = { sizeof(Inherit), NULL, TRUE };
	HANDLE hWrite;
	if(!CreatePipe(&pProcess->hOutput, &hWrite, &Inherit, 65536))
	{
		return false;
	}
	SetHandleInformation(pProcess->hOutput, HANDLE_FLAG_INHERIT, 0);
	const HANDLE hInput = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &Inherit, OPEN_EXISTING, 0, NULL);

	STARTUPINFOW Start = { };
	Start.cb = sizeof(Start);
	Start.dwFlags = STARTF_USESTDHANDLES;
	Start.hStdInput = hInput;
	Start.hStdOutput = hWrite;
	Start.hStdError = hWrite;
	PROCESS_INFORMATION Info;
	const size_t uSize = strlen(sPath) + strlen(sArguments) + 4;
	char *sLine = (char *)HostAllocate(uSize);
	snprintf(sLine, uSize, "\"%s\" %s", sPath, sArguments);
	wchar_t *sWide = Wide(sLine);
	wchar_t *sIn = sDirectory ? Wide(sDirectory) : NULL;
	const bool bOK = CreateProcessW(WidePath(sPath), sWide, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, sIn, &Start, &Info) != 0;
	const DWORD uError = GetLastError();
	free(sIn);
	free(sWide);
	free(sLine);
	CloseHandle(hInput);
	CloseHandle(hWrite); //Otherwise the pipe never ends.
	if(bOK)
	{
		CloseHandle(Info.hThread);
		pProcess->hProcess = Info.hProcess;
	}
	else{
		CloseHandle(pProcess->hOutput);
		SetLastError(uError);
	}
	return bOK;
}

static void FreeProcess(HOSTPROCESS *pProcess)
{
	const DWORD uError = GetLastError();
	if(pProcess->sArgumentsFile)
	{
		HostDelete(pProcess->sArgumentsFile);
	}
	free(pProcess->sArgumentsFile);
	free(pProcess);
	SetLastError(uError);
}

HOSTPROCESS *HostStart(const char *sPath, const char *sArguments, const char *sDirectory)
{
	HOSTPROCESS *pProcess = (HOSTPROCESS *)HostAllocate(sizeof(HOSTPROCESS));
	pProcess->sArgumentsFile = NULL;
	bool bOK;
	if(strlen(sPath) + strlen(sArguments) > MAX_COMMAND)
	{
		pProcess->sArgumentsFile = WriteArguments(sArguments);
		char sFile[1024];
		snprintf(sFile, sizeof(sFile), "\"@%s\"", pProcess->sArgumentsFile ? pProcess->sArgumentsFile : "");
		bOK = pProcess->sArgumentsFile && StartProcess(pProcess, sPath, sFile, sDirectory);
	}
	else{
		bOK = StartProcess(pProcess, sPath, sArguments, sDirectory);
	}
	if(!bOK)
	{
		FreeProcess(pProcess);
		return NULL;
	}
	return pProcess;
}

//Lines end with "\n" in TightOS, and HostPrint() makes "\r\n" of that again.
unsigned int HostReadOutput(HOSTPROCESS *pProcess, void *pOut, unsigned int uBytes)
{
	char *pText = (char *)pOut;
	DWORD uRead;
	while(ReadFile(pProcess->hOutput, pText, uBytes, &uRead, NULL) && uRead)
	{
		unsigned int uKept = 0;
		for(DWORD uByte = 0; uByte < uRead; uByte++)
		{
			if(pText[uByte] != '\r')
			{
				pText[uKept++] = pText[uByte];
			}
		}
		if(uKept)
		{
			return uKept;
		}
	}
	return 0;
}

int HostEnd(HOSTPROCESS *pProcess)
{
	DWORD uExitCode = 1;
	WaitForSingleObject(pProcess->hProcess, INFINITE);
	GetExitCodeProcess(pProcess->hProcess, &uExitCode);
	CloseHandle(pProcess->hProcess);
	CloseHandle(pProcess->hOutput);
	FreeProcess(pProcess);
	return (int)uExitCode;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
