////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _HOST_H_
#define _HOST_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What Api.cpp needs of Windows. windows.h and the headers of TightOS have the same names for different things, so no file can include both: Host.cpp has
        windows.h, and Api.cpp the headers of TightOS. Texts are UTF-8. A function that fails leaves the reason for HostError().
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//One file of a directory, or what HostGetInfo() finds. The times are UTC.
typedef struct _tag_Host_File {
	char sName[1024];
	unsigned long long uSize;
	bool bDirectory;
	unsigned short Created[6];		//Year, month, day, hour, minute, second.
	unsigned short Modified[6];
} HOSTFILE;

unsigned int HostError(void);						//Of this thread, a number of Windows.
void HostErrorText(unsigned int uError, char *sOut, unsigned int uSize);	//Without the dot at the end.
bool HostIsInUse(unsigned int uError);				//Somebody else has the file.

const char *HostModulePath(void);					//The complete path of this application.
const char *HostArguments(void);					//After the name of the application, as they were typed.
char *HostVariable(const char *sName);				//Of the environment, for HostFree(). NULL if there is none.
bool HostFindInPath(const char *sName, char *sOut, unsigned int uSize);	//The complete path of a file, which can also be a complete one.
bool HostFullPath(const char *sPath, char *sOut, unsigned int uSize);
bool HostSetDirectory(const char *sPath);
void HostUtcTime(unsigned short Time[6]);
unsigned int HostTicks(void);						//Milliseconds.
void HostSleep(unsigned int uMilliseconds);
unsigned int HostProcessors(void);
void HostPrint(const char *sText);
void HostExit(int iExitCode) __attribute__((noreturn));

void *HostAllocate(unsigned long long uBytes);
void *HostReallocate(void *pMemory, unsigned long long uBytes);
void HostFree(void *pMemory);

//Handles are the numbers of Windows, which only uses 32 bits of them. 0 is none.
unsigned int HostOpen(const char *sPath, bool bWrite, bool bCreate, bool bTruncate);
bool HostRead(unsigned int uHandle, void *pOut, unsigned int uBytes, unsigned int *pRead);
bool HostWrite(unsigned int uHandle, const void *pIn, unsigned int uBytes);
bool HostSeek(unsigned int uHandle, unsigned long long uPosition);
bool HostSize(unsigned int uHandle, unsigned long long *pSize);
void HostClose(unsigned int uHandle);
bool HostGetInfo(const char *sPath, HOSTFILE *pOut);
bool HostSetTime(const char *sPath, const unsigned short Time[6]);
bool HostCopy(const char *sFrom, const char *sTo);
bool HostDelete(const char *sPath);
bool HostMakeDirectory(const char *sPath);
void *HostFindFirst(const char *sDirectory, HOSTFILE *pOut);	//NULL if the directory can not be read.
bool HostFindNext(void *pFind, HOSTFILE *pOut);					//False after the last one.
void HostFindClose(void *pFind);

unsigned int HostStartThread(int (*pProc)(void *pArgument), void *pArgument, unsigned int uStackSize);	//Its handle. 0 if it failed.
int HostJoinThread(unsigned int uHandle);			//Waits until it ends, and closes it. Returns what pProc did.

//An application whose output this one reads.
typedef struct _tag_Host_Process HOSTPROCESS;
HOSTPROCESS *HostStart(const char *sPath, const char *sArguments, const char *sDirectory);	//NULL if it failed. NULL for the current directory.
unsigned int HostReadOutput(HOSTPROCESS *pProcess, void *pOut, unsigned int uBytes);	//0 at the end.
int HostEnd(HOSTPROCESS *pProcess);					//Waits until it ends, and frees it. Returns its exit code.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
