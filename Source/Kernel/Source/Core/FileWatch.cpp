////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILEWATCH_CPP_
#define _FILEWATCH_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"

#include "FileWatch.h"
#include "Ipc.h"
#include "Loader.H"
#include "Locks.h"
#include "MemoryManager.h"
#include "../FileSystems/Drives.h"
#include "../FileSystems/FileManager.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A file that is open for writing, to know its path when it is written to. Kept also while nothing is watched: a watch can
//	start while it is open.
typedef struct _tag_Written {
	struct _tag_Written *pNext;
	uint uHandle;
	uint uProcess;
	char sPath[];
} WRITTEN;

static MUTEX gWrittenLock;
static WRITTEN *gWritten;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//"c:/A//B\" as "C:\A\B". "" for a path without a drive letter, or a too long one.
static void Normalize(const char *sIn, char *sOut)
{
	sOut[0] = '\0';
	if(!sIn || !sIn[0] || sIn[1] != ':')
	{
		return;
	}
	uint uLength = 0;
	sOut[uLength++] = (sIn[0] >= 'a' && sIn[0] <= 'z') ? sIn[0] - 'a' + 'A' : sIn[0];
	sOut[uLength++] = ':';
	sOut[uLength++] = '\\';
	bool bSeparator = false;
	for(sIn += 2; *sIn; sIn++)
	{
		if(*sIn == '\\' || *sIn == '/')
		{
			bSeparator = uLength > 3;
			continue;
		}
		if(uLength + 2 >= APPLICATION_MAX_PATH)
		{
			sOut[0] = '\0';
			return;
		}
		if(bSeparator)
		{
			sOut[uLength++] = '\\';
			bSeparator = false;
		}
		sOut[uLength++] = *sIn;
	}
	sOut[uLength] = '\0';
}

//Removes the handle from the list, and returns it. With gWrittenLock.
static WRITTEN *Take(uint uHandle)
{
	for(WRITTEN **ppLink = &gWritten; *ppLink; ppLink = &(*ppLink)->pNext)
	{
		WRITTEN *pFile = *ppLink;
		if(pFile->uHandle == uHandle)
		{
			*ppLink = pFile->pNext;
			return pFile;
		}
	}
	return NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileWatch::Before(CHANGE *pChange, uint uCall, uintptr_t uFirstParameter, uintptr_t uSecondParameter, const char *sFirst,
	const char *sSecond)
{
	pChange->uCall = uCall;
	pChange->uHandle = (uint)uFirstParameter;
	pChange->uMode = (uint)uSecondParameter;
	pChange->bExisted = true;
	Normalize(sFirst, pChange->sPath);
	Normalize(sSecond, pChange->sNewPath);

	//Before it is opened: was it there? Only asked when somebody would be told.
	if(uCall == SYS_FILE_OPEN && (uSecondParameter & FILE_CREATE) && pChange->sPath[0] && Ipc::HasWatches())
	{
		SYSFILEINFO *pInfo = (SYSFILEINFO *)malloc(sizeof(SYSFILEINFO));
		if(pInfo)
		{
			if(Drives::Has(pChange->sPath))
			{
				pChange->bExisted = Drives::GetFileInfo(pChange->sPath, pInfo);
			}
			else{
				MutexGuard Guard(&gStorageLock);
				pChange->bExisted = Files->GetFileInfo(pChange->sPath, pInfo);
			}
			free(pInfo);
		}
	}
}

void FileWatch::After(const CHANGE *pChange, uintptr_t uResult)
{
	switch(pChange->uCall)
	{
		case SYS_FILE_OPEN:
		{
			if(!uResult || !pChange->sPath[0])
			{
				return;
			}
			if(pChange->uMode & (FILE_WRITE | FILE_APPEND))
			{
				WRITTEN *pFile = (WRITTEN *)malloc(sizeof(WRITTEN) + strlen(pChange->sPath) + 1);
				if(pFile)
				{
					pFile->uHandle = (uint)uResult;
					pFile->uProcess = CurrentProcessId();
					strcpy(pFile->sPath, pChange->sPath);
					MutexGuard Guard(&gWrittenLock);
					pFile->pNext = gWritten;
					gWritten = pFile;
				}
			}
			if(Ipc::HasWatches())
			{
				if(!pChange->bExisted)
				{
					Ipc::PostFileEvent(FILEEVENT_ADDED, pChange->sPath);
				}
				else if(pChange->uMode & FILE_TRUNCATE)
				{
					Ipc::PostFileEvent(FILEEVENT_CHANGED, pChange->sPath);
				}
			}
			return;
		}
		case SYS_FILE_CLOSE:
		{
			if(uResult)
			{
				MutexGuard Guard(&gWrittenLock);
				WRITTEN *pFile = Take(pChange->uHandle);
				if(pFile)
				{
					free(pFile);
				}
			}
			return;
		}
		case SYS_FILE_WRITE:
		case SYS_FILE_SETSIZE:
		{
			if(!uResult || (uint)uResult == FILE_ERROR || !Ipc::HasWatches())
			{
				return;
			}
			MutexGuard Guard(&gWrittenLock);
			for(const WRITTEN *pFile = gWritten; pFile; pFile = pFile->pNext)
			{
				if(pFile->uHandle == pChange->uHandle)
				{
					Ipc::PostFileEvent(FILEEVENT_CHANGED, pFile->sPath);
					return;
				}
			}
			return;
		}
	}

	if(!uResult || !pChange->sPath[0] || !Ipc::HasWatches())
	{
		return;
	}
	switch(pChange->uCall)
	{
		case SYS_DIR_CREATE:
			Ipc::PostFileEvent(FILEEVENT_ADDED, pChange->sPath);
			break;
		case SYS_FILE_DELETE:
		case SYS_DIR_DELETE:
			Ipc::PostFileEvent(FILEEVENT_REMOVED, pChange->sPath);
			break;
		case SYS_FILE_SETTIME:
		case SYS_FILE_SETATTRIBUTES:
			Ipc::PostFileEvent(FILEEVENT_CHANGED, pChange->sPath);
			break;
		case SYS_FILE_RENAME:
			Ipc::PostFileEvent(FILEEVENT_RENAMED_FROM, pChange->sPath);
			if(pChange->sNewPath[0])
			{
				Ipc::PostFileEvent(FILEEVENT_RENAMED_TO, pChange->sNewPath);
			}
			break;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint FileWatch::Create(const char *sPath, uint uFlags)
{
	char sNormalized[APPLICATION_MAX_PATH];
	Normalize(sPath, sNormalized);
	return sNormalized[0] ? Ipc::CreateWatch(sNormalized, uFlags) : 0;
}

void FileWatch::CloseProcess(uint uProcessId)
{
	MutexGuard Guard(&gWrittenLock);
	for(WRITTEN **ppLink = &gWritten; *ppLink; )
	{
		WRITTEN *pFile = *ppLink;
		if(pFile->uProcess == uProcessId)
		{
			*ppLink = pFile->pNext;
			free(pFile);
		}
		else{
			ppLink = &pFile->pNext;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
