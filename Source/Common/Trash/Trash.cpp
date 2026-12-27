////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TRASH_TRASH_CPP_
#define _TRASH_TRASH_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The Trash Bin, see Trash.h.

    What keeps the directories and the database the same:
        - A file moves into its directory, or out of a copy on this disk, in the same transaction that adds its row. Nobody else can write then.
        - A copy from another disk is first made in a directory whose name is not a number, "NEW1234". Nobody looks at those, and Empty() deletes the
          ones that were left when the system stopped in the middle. The original is only deleted when the copy is in the trash.
        - List() compares both. A row without its file goes: somebody has moved or deleted it. A file without a row gets one, like after the
          database was lost. It is not known then where it was, so its place is the directory Restored on the disk of the trash.
        - A damaged database gets another name, and a new one is made in the same way.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"
#include "../SQLite/SQLite.h"

#include "Trash.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define DEFAULT_DIRECTORY	"C:\\Trash"
#define DIRECTORY_SETTING	"trashDirectory"
#define DATABASE_NAME		"Trash.db"
#define DAMAGED_NAME		"Damaged.db"
#define LOST_DIRECTORY		"Restored"
#define COPY_PREFIX			"NEW"
#define SETTING_TIME		1000	//Milliseconds between two looks at the preferences.
#define ITEMS_PER_READ		16
#define ROOM_LEFT			65536	//Bytes that have to stay free, for directories and the database.

static Mutex gLock;					//For these:
static char gDirectory[APPLICATION_MAX_PATH];
static uint gRead;					//When, 0 if it was not read yet.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Paths:

static bool Join(char *sOut, const char *sDirectory, const char *sName)
{
	const uint uLength = strlen(sDirectory);
	if(uLength + 1 + strlen(sName) >= APPLICATION_MAX_PATH)
	{
		sOut[0] = '\0';
		return false;
	}
	memmove(sOut, sDirectory, uLength + 1);
	strcat(sOut, (uLength && sDirectory[uLength - 1] == '\\') ? "" : "\\");
	strcat(sOut, sName);
	return true;
}

static const char *NameOf(const char *sPath)
{
	return sPath + LastIndexOf(sPath, '\\') + 1;
}

static bool Exists(const char *sPath)
{
	SYSFILEINFO Info;
	return FileSystem::GetFileInfo(sPath, &Info);
}

//It is not there. Any other error, like of the disk, says nothing about that.
static bool IsGone(const char *sPath)
{
	if(Exists(sPath))
	{
		return false;
	}
	const uint uError = FileSystem::LastError();
	return uError == SFSERROR_NOT_FOUND || uError == SFSERROR_PATH_NOT_FOUND;
}

//Is it that directory, or something in it?
static bool IsBelow(const char *sPath, const char *sDirectory)
{
	uint uLength = strlen(sDirectory);
	uLength -= (uLength && sDirectory[uLength - 1] == '\\') ? 1 : 0;
	return strnicmp(sPath, sDirectory, uLength) == 0 && (sPath[uLength] == '\0' || sPath[uLength] == '\\');
}

static bool IsSameDisk(const char *sA, const char *sB)
{
	return ToUpper(sA[0]) == ToUpper(sB[0]);
}

//Makes the directories of a path that are not there. Without its last part, unless bAll.
static bool MakeDirectories(const char *sPath, bool bAll)
{
	char sPart[APPLICATION_MAX_PATH];
	for(uint uAt = 3; strlen(sPath) > 3; uAt++)
	{
		const bool bEnd = sPath[uAt] == '\0';
		if((bEnd && bAll) || sPath[uAt] == '\\')
		{
			memcpy(sPart, sPath, uAt);
			sPart[uAt] = '\0';
			if(!Exists(sPart) && !FileSystem::CreateDirectory(sPart) && FileSystem::LastError() != SFSERROR_EXISTS)
			{
				return false;
			}
		}
		if(bEnd)
		{
			break;
		}
	}
	return true;
}

//"C:\Trash\17", of a number.
static bool ItemDirectory(uint uId, char *sOut)
{
	char sTrash[APPLICATION_MAX_PATH];
	char sNumber[16];
	TrashBin::Directory(sTrash);
	snprintf(sNumber, sizeof(sNumber), "%u", uId);
	return Join(sOut, sTrash, sNumber);
}

//The number of a directory of an item, 0 for anything else.
static uint NumberOf(const SYSFILEINFO *pInfo)
{
	uint uNumber = 0;
	const char *sChar = pInfo->sName;
	for(; *sChar >= '0' && *sChar <= '9' && uNumber < 100000000; sChar++)
	{
		uNumber = uNumber * 10 + (*sChar - '0');
	}
	return (*sChar || pInfo->sName[0] == '0' || !(pInfo->uAttributes & FILEATTRIB_DIRECTORY)) ? 0 : uNumber;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Errors. All return false.

static bool Fail(FILEOPERATION *pOperation, const char *sFailed, const char *sPath, uint uError)
{
	pOperation->uError = uError;
	pOperation->sFailed = sFailed;
	strncpy(pOperation->sPath, sPath, sizeof(pOperation->sPath) - 1);
	pOperation->sPath[sizeof(pOperation->sPath) - 1] = '\0';
	return false;
}

//SQLite does not say which error of the file system it was.
static bool FailDatabase(FILEOPERATION *pOperation)
{
	char sTrash[APPLICATION_MAX_PATH];
	char sPath[APPLICATION_MAX_PATH];
	TrashBin::Directory(sTrash);
	(void)Join(sPath, sTrash, DATABASE_NAME);
	const uint uError = FileSystem::LastError();
	return Fail(pOperation, "Could not write", sPath, uError ? uError : SFSERROR_DAMAGED);
}

//The operation of the caller, or one that nobody sees.
static FILEOPERATION *Start(FILEOPERATION *pOperation, FILEOPERATION *pOwn)
{
	if(!pOperation)
	{
		memset(pOwn, 0, sizeof(*pOwn));
		pOperation = pOwn;
	}
	pOperation->uError = SFSERROR_NONE;
	pOperation->sFailed = "";
	pOperation->sPath[0] = '\0';
	return pOperation;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TrashBin::Directory(char *sOut)
{
	MutexGuard Guard(&gLock);
	if(!gRead || GetTickCount() - gRead >= SETTING_TIME)
	{
		Preferences *pPreferences = new Preferences();
		const char *sSetting = pPreferences->Get(DIRECTORY_SETTING, DEFAULT_DIRECTORY);
		//A whole disk can not be the trash, and neither can something that is no complete path.
		const bool bGood = sSetting[0] && sSetting[1] == ':' && sSetting[2] == '\\' && sSetting[3] && sSetting[3] != '\\';
		strcpy(gDirectory, bGood ? sSetting : DEFAULT_DIRECTORY);
		delete pPreferences;
		const uint uLength = strlen(gDirectory);
		gDirectory[uLength - ((gDirectory[uLength - 1] == '\\') ? 1 : 0)] = '\0';
		gRead = GetTickCount() | 1;
	}
	strcpy(sOut, gDirectory);
}

bool TrashBin::Prepare(void)
{
	char sTrash[APPLICATION_MAX_PATH];
	TrashBin::Directory(sTrash);
	return Exists(sTrash) || MakeDirectories(sTrash, true);
}

bool TrashBin::IsTrash(const char *sPath)
{
	char sTrash[APPLICATION_MAX_PATH];
	TrashBin::Directory(sTrash);
	return strcmpi(sPath, sTrash) == 0;
}

bool TrashBin::IsInside(const char *sPath)
{
	char sTrash[APPLICATION_MAX_PATH];
	TrashBin::Directory(sTrash);
	return IsBelow(sPath, sTrash) && strlen(sPath) > strlen(sTrash) + 1;
}

bool TrashBin::CanPut(const char *sPath)
{
	char sTrash[APPLICATION_MAX_PATH];
	TrashBin::Directory(sTrash);
	if(IsBelow(sPath, sTrash) || IsBelow(sTrash, sPath))
	{
		return false;
	}
	SYSDISKINFO Disks[32];
	uint uCount = FileSystem::ListDisks(Disks, 32);
	uCount = (uCount > 32) ? 32 : uCount;
	for(uint uDisk = 0; uDisk < uCount; uDisk++)
	{
		if(Disks[uDisk].cLetter == ToUpper(sTrash[0]))
		{
			return !Disks[uDisk].bReadOnly;
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//TrashList:

TrashList::TrashList(void)
{
	this->pItems = NULL;
	this->uCount = 0;
	this->uSpace = 0;
}

TrashList::~TrashList(void)
{
	free(this->pItems);
}

void TrashList::Clear(void)
{
	this->uCount = 0;
}

TRASHITEM *TrashList::Add(void)
{
	if(this->uCount == this->uSpace)
	{
		const uint uNew = this->uSpace ? this->uSpace * 2 : 16;
		TRASHITEM *pMore = (TRASHITEM *)realloc(this->pItems, uNew * sizeof(TRASHITEM));
		if(!pMore)
		{
			return NULL;
		}
		this->pItems = pMore;
		this->uSpace = uNew;
	}
	TRASHITEM *pItem = &this->pItems[this->uCount++];
	memset(pItem, 0, sizeof(*pItem));
	return pItem;
}

const TRASHITEM *TrashList::Find(const char *sPath) const
{
	for(uint uItem = 0; uItem < this->uCount; uItem++)
	{
		if(strcmpi(this->pItems[uItem].sPath, sPath) == 0)
		{
			return &this->pItems[uItem];
		}
	}
	return NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The database:

//"2026-12-26 17:04:31", which sorts, and which SQL Studio displays as it is.
static void TimeToText(const SYSFILETIME *pTime, char *sOut, uint uSize)
{
	snprintf(sOut, uSize, "%04u-%02u-%02u %02u:%02u:%02u", (uint)pTime->uYear, (uint)pTime->uMonth, (uint)pTime->uDay, (uint)pTime->uHour,
		(uint)pTime->uMinute, (uint)pTime->uSecond);
}

static void TextToTime(const char *sText, SYSFILETIME *pOut)
{
	uint uParts[6];
	memset(uParts, 0, sizeof(uParts));
	for(uint uPart = 0; uPart < 6 && *sText; uPart++)
	{
		for(; *sText >= '0' && *sText <= '9'; sText++)
		{
			uParts[uPart] = uParts[uPart] * 10 + (*sText - '0');
		}
		sText += *sText ? 1 : 0;
	}
	memset(pOut, 0, sizeof(*pOut));
	pOut->uYear = uParts[0];
	pOut->uMonth = uParts[1];
	pOut->uDay = uParts[2];
	pOut->uHour = uParts[3];
	pOut->uMinute = uParts[4];
	pOut->uSecond = uParts[5];
}

static void Now(SYSFILETIME *pOut)
{
	SystemDate Date;
	SystemTime Time;
	GetDate(&Date);
	GetTime(&Time);
	memset(pOut, 0, sizeof(*pOut));
	pOut->uYear = Date.Year;
	pOut->uMonth = Date.Month;
	pOut->uDay = Date.Date;
	pOut->uHour = Time.Hour;
	pOut->uMinute = Time.Minute;
	pOut->uSecond = Time.Second;
}

static bool OpenOnce(SQLite *pDb, const char *sPath)
{
	if(!Exists(sPath))
	{
		//An empty file is a new database. It is hidden before there is anything in it.
		File New(sPath, FILE_WRITE | FILE_CREATE);
		New.Close();
		(void)FileSystem::SetAttributes(sPath, FILEATTRIB_HIDDEN);
	}
	return pDb->Open(sPath) && pDb->ExecuteScript("CREATE TABLE IF NOT EXISTS Items (Id INTEGER PRIMARY KEY AUTOINCREMENT, Original TEXT NOT NULL, "
		"Name TEXT NOT NULL, Directory INTEGER NOT NULL, Size INTEGER NOT NULL, Deleted TEXT NOT NULL);");
}

//Makes the directory and the database if they are not there.
static bool OpenDatabase(SQLite *pDb)
{
	char sTrash[APPLICATION_MAX_PATH];
	char sPath[APPLICATION_MAX_PATH];
	char sDamaged[APPLICATION_MAX_PATH];
	TrashBin::Directory(sTrash);
	if(!TrashBin::Prepare() || !Join(sPath, sTrash, DATABASE_NAME))
	{
		return false;
	}
	if(OpenOnce(pDb, sPath))
	{
		return true;
	}
	const int iError = pDb->Handle() ? sqlite3_errcode(pDb->Handle()) : SQLITE_ERROR;
	pDb->Close();
	if(iError != SQLITE_NOTADB && iError != SQLITE_CORRUPT)
	{
		return false;
	}
	(void)Join(sDamaged, sTrash, DAMAGED_NAME);
	(void)FileSystem::DeleteFile(sDamaged);
	return FileSystem::Rename(sPath, sDamaged) && OpenOnce(pDb, sPath);
}

//Waits until nobody else writes, and keeps it that way.
static bool BeginWriting(SQLite *pDb)
{
	return pDb->Execute("BEGIN IMMEDIATE;");
}

//uId 0 for the next number. The size is that of a file, or of everything in a directory.
static bool AddRow(SQLite *pDb, uint uId, const char *sOriginal, const char *sName, bool bDirectory, ui64 uSize, const SYSFILETIME *pDeleted)
{
	char sTime[32];
	TimeToText(pDeleted, sTime, sizeof(sTime));
	SQLiteParameters Parameters;
	if(uId)
	{
		Parameters.Add("@Id", uId);
	}
	else{
		Parameters.AddNull("@Id");
	}
	Parameters.Add("@Original", sOriginal);
	Parameters.Add("@Name", sName);
	Parameters.Add("@Directory", bDirectory ? 1 : 0);
	Parameters.Add("@Size", uSize);
	Parameters.Add("@Deleted", sTime);
	return pDb->Execute("INSERT INTO Items (Id, Original, Name, Directory, Size, Deleted) VALUES (@Id, @Original, @Name, @Directory, @Size, @Deleted);",
		&Parameters);
}

static bool DeleteRow(SQLite *pDb, uint uId)
{
	SQLiteParameters Parameters;
	Parameters.Add("@Id", uId);
	return pDb->Execute("DELETE FROM Items WHERE Id = @Id;", &Parameters);
}

//All rows, the newest first.
static bool ReadRows(SQLite *pDb, TrashList *pOut)
{
	char sDirectory[APPLICATION_MAX_PATH];
	SQLiteRecordSet Rows;
	pOut->Clear();
	if(!pDb->ExecuteQuery(&Rows, "SELECT Id, Original, Name, Directory, Size, Deleted FROM Items ORDER BY Id DESC;"))
	{
		return false;
	}
	while(Rows.Next())
	{
		TRASHITEM *pItem = pOut->Add();
		if(!pItem)
		{
			return false;
		}
		pItem->uId = (uint)Rows.GetInt64("Id");
		strncpy(pItem->sOriginal, Rows.GetString("Original"), sizeof(pItem->sOriginal) - 1);
		pItem->bDirectory = Rows.GetInt("Directory") != 0;
		pItem->uSize = (ui64)Rows.GetInt64("Size");
		TextToTime(Rows.GetString("Deleted"), &pItem->Deleted);
		(void)(ItemDirectory(pItem->uId, sDirectory) && Join(pItem->sPath, sDirectory, Rows.GetString("Name")));
	}
	return !*Rows.GetError();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The directories:

//Calls pDo for each directory of an item. False if the trash could not be read. No trash is an empty one.
static bool EachDirectory(void (*pDo)(uint uId, const SYSFILEINFO *pInfo, void *pUserData), void *pUserData)
{
	char sTrash[APPLICATION_MAX_PATH];
	SYSFILEINFO Batch[ITEMS_PER_READ];
	uint uPosition = 0;
	uint uCount;
	TrashBin::Directory(sTrash);
	if(IsGone(sTrash))
	{
		return true;
	}
	while((uCount = FileSystem::ReadDirectory(sTrash, &uPosition, Batch, ITEMS_PER_READ)) != 0)
	{
		if(uCount == FILE_ERROR)
		{
			return false;
		}
		for(uint uItem = 0; uItem < uCount; uItem++)
		{
			const uint uId = NumberOf(&Batch[uItem]);
			if(uId)
			{
				pDo(uId, &Batch[uItem], pUserData);
			}
		}
	}
	return true;
}

static void AddToSignature(uint uId, const SYSFILEINFO *pInfo, void *pUserData)
{
	*(uint *)pUserData += (uId ^ (uId >> 15)) * 2654435761u + 1;	//Added up: the order in the directory does not count.
}

uint TrashBin::Signature(void)
{
	uint uSum = 0;
	(void)EachDirectory(AddToSignature, &uSum);
	return uSum;
}

static void CountOne(uint uId, const SYSFILEINFO *pInfo, void *pUserData)
{
	(*(uint *)pUserData)++;
}

bool TrashBin::IsEmpty(void)
{
	uint uCount = 0;
	(void)EachDirectory(CountOne, &uCount);
	return uCount == 0;
}

typedef struct _tag_Found {
	TrashList *pRows;
	TrashList Lost;				//The directories without a row: uId, and when they were made as Deleted.
} FOUND;

static void FindRow(uint uId, const SYSFILEINFO *pInfo, void *pUserData)
{
	FOUND *pFound = (FOUND *)pUserData;
	for(uint uRow = 0; uRow < pFound->pRows->Count(); uRow++)
	{
		if(pFound->pRows->Get(uRow)->uId == uId)
		{
			return;
		}
	}
	TRASHITEM *pLost = pFound->Lost.Add();
	if(pLost)
	{
		pLost->uId = uId;
		pLost->Deleted = pInfo->Created;
	}
}

//What is in a directory without a row gets one. If there is nothing in it, it goes.
static bool AdoptLost(SQLite *pDb, const TRASHITEM *pLost)
{
	char sDirectory[APPLICATION_MAX_PATH];
	char sPath[APPLICATION_MAX_PATH];
	char sOriginal[APPLICATION_MAX_PATH];
	SYSFILEINFO Info;
	uint uPosition = 0;
	(void)ItemDirectory(pLost->uId, sDirectory);
	const uint uCount = FileSystem::ReadDirectory(sDirectory, &uPosition, &Info, 1);
	if(uCount == FILE_ERROR)
	{
		return true;	//The next time, perhaps.
	}
	if(uCount == 0)
	{
		(void)FileSystem::DeleteDirectory(sDirectory);
		return true;
	}
	FILEOPERATION Size;
	memset(&Size, 0, sizeof(Size));
	(void)(Join(sPath, sDirectory, Info.sName) && FileSystem::CountTree(sPath, &Size));
	snprintf(sOriginal, sizeof(sOriginal), "%c:\\" LOST_DIRECTORY "\\%s", sDirectory[0], Info.sName);
	return AddRow(pDb, pLost->uId, sOriginal, Info.sName, (Info.uAttributes & FILEATTRIB_DIRECTORY) != 0, Size.uTotal, &pLost->Deleted);
}

//Makes the rows and the directories the same, and gives the rows. It only writes when they are not.
static bool Synchronize(SQLite *pDb, TrashList *pRows)
{
	for(uint uWriting = 0; uWriting < 2; uWriting++)
	{
		//The first look is without a transaction, and can be in the middle of what another application does. What it finds only counts when
		//	nobody else writes.
		if(uWriting && !BeginWriting(pDb))
		{
			return false;
		}
		FOUND Found;
		Found.pRows = pRows;
		bool bGood = ReadRows(pDb, pRows) && EachDirectory(FindRow, &Found);
		uint uGone = 0;
		for(uint uRow = 0; uRow < pRows->Count() && bGood; uRow++)
		{
			const TRASHITEM *pItem = pRows->Get(uRow);
			if(IsGone(pItem->sPath))
			{
				uGone++;
				if(uWriting)
				{
					char sDirectory[APPLICATION_MAX_PATH];
					bGood = DeleteRow(pDb, pItem->uId);
					(void)(ItemDirectory(pItem->uId, sDirectory) && FileSystem::DeleteDirectory(sDirectory));	//Only works when it is empty.
				}
			}
		}
		if(!uWriting)
		{
			if(!bGood || (!uGone && !Found.Lost.Count()))
			{
				return bGood;
			}
			continue;
		}
		for(uint uLost = 0; uLost < Found.Lost.Count() && bGood; uLost++)
		{
			bGood = AdoptLost(pDb, Found.Lost.Get(uLost));
		}
		if(!bGood || !pDb->Commit())
		{
			(void)pDb->Rollback();
			return false;
		}
	}
	return ReadRows(pDb, pRows);
}

bool TrashBin::List(TrashList *pOut)
{
	char sTrash[APPLICATION_MAX_PATH];
	pOut->Clear();
	TrashBin::Directory(sTrash);
	if(IsGone(sTrash))
	{
		return true;	//Nothing was deleted yet.
	}
	SQLite Db;
	return OpenDatabase(&Db) && Synchronize(&Db, pOut);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Moves sFrom, which is on the disk of the trash, to a new directory in it.
static bool Keep(SQLite *pDb, const char *sFrom, const char *sOriginal, const SYSFILEINFO *pInfo, ui64 uSize, FILEOPERATION *pOperation)
{
	char sDirectory[APPLICATION_MAX_PATH];
	char sTo[APPLICATION_MAX_PATH];
	SYSFILETIME Time;
	Now(&Time);
	for(uint uTry = 0; ; uTry++)
	{
		if(!BeginWriting(pDb))
		{
			return FailDatabase(pOperation);
		}
		const char *sName = NameOf(sOriginal);
		if(!AddRow(pDb, 0, sOriginal, sName, (pInfo->uAttributes & FILEATTRIB_DIRECTORY) != 0, uSize, &Time))
		{
			(void)FailDatabase(pOperation);
			(void)pDb->Rollback();
			return false;
		}
		if(!ItemDirectory((uint)pDb->GetLastInsertId(), sDirectory) || !Join(sTo, sDirectory, sName))
		{
			(void)pDb->Rollback();
			return Fail(pOperation, "The path is too long for", sOriginal, SFSERROR_INVALID_NAME);
		}
		if(FileSystem::CreateDirectory(sDirectory))
		{
			break;
		}
		const uint uError = FileSystem::LastError();
		(void)pDb->Rollback();
		TrashList Rows;
		if(uError != SFSERROR_EXISTS || uTry || !Synchronize(pDb, &Rows))	//The database was lost: after this it knows the numbers that are used.
		{
			return Fail(pOperation, "Could not create", sDirectory, uError);
		}
	}
	if(!FileSystem::Rename(sFrom, sTo))
	{
		(void)Fail(pOperation, "Could not delete", sOriginal, FileSystem::LastError());
		(void)FileSystem::DeleteDirectory(sDirectory);
		(void)pDb->Rollback();
		return false;
	}
	if(!pDb->Commit())
	{
		(void)FailDatabase(pOperation);
		(void)pDb->Rollback();
		(void)FileSystem::Rename(sTo, sFrom);
		(void)FileSystem::DeleteDirectory(sDirectory);
		return false;
	}
	return true;
}

//A directory in the trash for a copy that is not complete yet.
static bool MakeCopyDirectory(char *sOut)
{
	char sTrash[APPLICATION_MAX_PATH];
	char sName[24];
	TrashBin::Directory(sTrash);
	uint uNumber = GetTickCount();
	do {
		snprintf(sName, sizeof(sName), COPY_PREFIX "%u", uNumber++);
		if(!Join(sOut, sTrash, sName))
		{
			return false;
		}
		if(FileSystem::CreateDirectory(sOut))
		{
			return true;
		}
	} while(FileSystem::LastError() == SFSERROR_EXISTS);
	return false;
}

//The copy takes the place of the original.
static bool PutFromOtherDisk(SQLite *pDb, const char *sOriginal, const SYSFILEINFO *pInfo, ui64 uSize, FILEOPERATION *pOperation)
{
	char sTrash[APPLICATION_MAX_PATH];
	char sDirectory[APPLICATION_MAX_PATH];
	char sCopy[APPLICATION_MAX_PATH];
	ui64 uFree = 0;
	TrashBin::Directory(sTrash);
	if(!FileSystem::GetFreeSpace(sTrash, &uFree) || uFree < uSize + ROOM_LEFT)
	{
		return Fail(pOperation, "There is no room in the Trash Bin for", sOriginal, SFSERROR_DISK_FULL);
	}
	if(!MakeCopyDirectory(sDirectory) || !Join(sCopy, sDirectory, NameOf(sOriginal)))
	{
		return Fail(pOperation, "Could not write", sTrash, FileSystem::LastError());
	}
	const bool bKeepTimes = pOperation->bKeepTimes;
	pOperation->bKeepTimes = true;
	pOperation->uTotal += uSize;
	const bool bKept = FileSystem::CopyTree(sOriginal, sCopy, pOperation) && Keep(pDb, sCopy, sOriginal, pInfo, uSize, pOperation);
	pOperation->bKeepTimes = bKeepTimes;
	(void)FileSystem::DeleteTree(sDirectory);	//Also what was copied when it failed. The original is still complete then.
	return bKept && FileSystem::DeleteTree(sOriginal, pOperation);
}

bool TrashBin::Put(const char *sPath, FILEOPERATION *pOperation)
{
	FILEOPERATION Own;
	char sOriginal[APPLICATION_MAX_PATH];
	char sTrash[APPLICATION_MAX_PATH];
	SYSFILEINFO Info;
	pOperation = Start(pOperation, &Own);
	if(strlen(sPath) <= 3 || strlen(sPath) >= APPLICATION_MAX_PATH)
	{
		return Fail(pOperation, "Could not delete", sPath, SFSERROR_INVALID_NAME);
	}
	strcpy(sOriginal, sPath);
	FileSystem::RealCase(sOriginal);
	TrashBin::Directory(sTrash);
	if(IsBelow(sOriginal, sTrash) || IsBelow(sTrash, sOriginal))
	{
		return Fail(pOperation, "Could not delete", sOriginal, SFSERROR_INTO_ITSELF);
	}
	if(!FileSystem::GetFileInfo(sOriginal, &Info))
	{
		return Fail(pOperation, "Could not find", sOriginal, FileSystem::LastError());
	}
	if(Info.uAttributes & FILEATTRIB_READONLY)
	{
		return Fail(pOperation, "Could not delete", sOriginal, SFSERROR_READ_ONLY);	//Before a copy of it is made.
	}

	//The size, with the callback of the caller but not in what it counts.
	FILEOPERATION Count;
	memset(&Count, 0, sizeof(Count));
	Count.OnProgress = pOperation->OnProgress;
	Count.pUserData = pOperation->pUserData;
	if(!FileSystem::CountTree(sOriginal, &Count))
	{
		return Fail(pOperation, Count.sFailed, Count.sPath, Count.uError);
	}
	SQLite Db;
	if(!OpenDatabase(&Db))
	{
		return FailDatabase(pOperation);
	}
	return IsSameDisk(sOriginal, sTrash) ? Keep(&Db, sOriginal, sOriginal, &Info, Count.uTotal, pOperation)
		: PutFromOtherDisk(&Db, sOriginal, &Info, Count.uTotal, pOperation);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//After its file is gone. If this fails, the next List() does it.
static void Forget(uint uId)
{
	char sDirectory[APPLICATION_MAX_PATH];
	SQLite Db;
	(void)(ItemDirectory(uId, sDirectory) && FileSystem::DeleteDirectory(sDirectory));
	(void)(OpenDatabase(&Db) && DeleteRow(&Db, uId));
}

bool TrashBin::Restore(const TRASHITEM *pItem, const char *sTo, FILEOPERATION *pOperation)
{
	FILEOPERATION Own;
	char sTarget[APPLICATION_MAX_PATH];
	pOperation = Start(pOperation, &Own);
	sTo = sTo ? sTo : pItem->sOriginal;
	if(strlen(sTo) <= 3 || strlen(sTo) >= APPLICATION_MAX_PATH)
	{
		return Fail(pOperation, "Could not restore", sTo, SFSERROR_INVALID_NAME);
	}
	strcpy(sTarget, sTo);
	if(!Exists(pItem->sPath))
	{
		return Fail(pOperation, "Could not find", pItem->sPath, FileSystem::LastError());
	}
	if(Exists(sTarget))
	{
		return Fail(pOperation, "Could not restore", sTarget, SFSERROR_EXISTS);
	}
	if(!MakeDirectories(sTarget, false))
	{
		return Fail(pOperation, "Could not create the directory of", sTarget, FileSystem::LastError());
	}
	if(!IsSameDisk(pItem->sPath, sTarget))
	{
		pOperation->uTotal += pItem->uSize;	//It is copied.
	}
	if(!FileSystem::Move(pItem->sPath, sTarget, pOperation))
	{
		return false;
	}
	Forget(pItem->uId);
	return true;
}

bool TrashBin::FreePath(const char *sPath, char *sOut)
{
	const int iName = LastIndexOf(sPath, '\\') + 1;
	const int iDot = LastIndexOf(sPath, '.');
	const int iBase = (iDot > iName) ? iDot : (int)strlen(sPath);
	char sEnd[FILE_MAX_NAME + 16];
	if(strlen(sPath) >= APPLICATION_MAX_PATH)
	{
		return false;
	}
	memmove(sOut, sPath, strlen(sPath) + 1);
	char sExtension[FILE_MAX_NAME];
	strncpy(sExtension, sPath + iBase, sizeof(sExtension) - 1);
	sExtension[sizeof(sExtension) - 1] = '\0';
	for(uint uNumber = 2; Exists(sOut); uNumber++)
	{
		snprintf(sEnd, sizeof(sEnd), " (%u)%s", uNumber, sExtension);
		if(iBase + strlen(sEnd) >= APPLICATION_MAX_PATH || iBase - iName + strlen(sEnd) >= FILE_MAX_NAME)
		{
			return false;
		}
		strcpy(sOut + iBase, sEnd);
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool TrashBin::Delete(const TRASHITEM *pItem, FILEOPERATION *pOperation)
{
	if(!FileSystem::DeleteTree(pItem->sPath, pOperation))
	{
		return false;
	}
	Forget(pItem->uId);
	return true;
}

//Everything in the trash but the databases. The callback gets every file.
bool TrashBin::Empty(FILEOPERATION *pOperation)
{
	FILEOPERATION Own;
	char sTrash[APPLICATION_MAX_PATH];
	char sPath[APPLICATION_MAX_PATH];
	SYSFILEINFO Batch[ITEMS_PER_READ];
	pOperation = Start(pOperation, &Own);
	TrashBin::Directory(sTrash);
	if(IsGone(sTrash))
	{
		return true;
	}
	bool bGood = true;
	uint uPosition = 0;
	uint uCount;
	while(bGood && (uCount = FileSystem::ReadDirectory(sTrash, &uPosition, Batch, ITEMS_PER_READ)) != 0)
	{
		if(uCount == FILE_ERROR)
		{
			bGood = Fail(pOperation, "Could not read", sTrash, FileSystem::LastError());
			break;
		}
		for(uint uItem = 0; uItem < uCount && bGood; uItem++)
		{
			const bool bCopy = strnicmp(Batch[uItem].sName, COPY_PREFIX, strlen(COPY_PREFIX)) == 0 && (Batch[uItem].uAttributes & FILEATTRIB_DIRECTORY);
			if((NumberOf(&Batch[uItem]) || bCopy) && Join(sPath, sTrash, Batch[uItem].sName))
			{
				bGood = FileSystem::DeleteTree(sPath, pOperation);
			}
		}
	}
	SQLite Db;
	TrashList Rows;
	(void)(OpenDatabase(&Db) && Synchronize(&Db, &Rows));	//Without the rows of what is gone. Also when it was stopped.
	return bGood;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
