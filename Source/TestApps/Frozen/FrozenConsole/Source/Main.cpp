////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    FrozenConsole: the console: files, directories, memory, time and text.
    Built once, for the version in Source\Common\Version.h, and then never again: it shows that applications keep running, see
        Documentation\Kernel\Compatibility.md. FrozenTest runs it. Do not add it to a build. To freeze it again after a new Major version:
        Source\Common\BuildApplication.bat Source\TestApps\Frozen\FrozenConsole\FrozenConsole.vdproj
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/Application/API.h"
#include "Common/String.H"
#include "Common/STDLib.H"
#include "Common/sprintf.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static int iFailed = 0;

static void Check(bool bOk, const char *sWhat)
{
	if(!bOk)
	{
		printf("  FAILED: %s\n", sWhat);
		iFailed++;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
extern "C" int ApplicationMain(void)
{
	Check(GetSystemVersion() >= TIGHTOS_VERSION(1, 0), "system version");

	char sText[64];
	snprintf(sText, sizeof(sText), "%s %u %d", "value", 12u, -3);
	Check(strcmp(sText, "value 12 -3") == 0, "snprintf");

	char *pBlock = (char *)malloc(100000);
	Check(pBlock != NULL, "malloc");
	memset(pBlock, 7, 100000);
	pBlock = (char *)realloc(pBlock, 200000);
	Check(pBlock && pBlock[99999] == 7, "realloc");
	free(pBlock);

	const char *sPath = GetApplicationPath();
	Check(strlen(sPath) > 2 && sPath[1] == ':', "application path");
	//Not on the stack: if the system writes more into a structure there than this application has room for, the path that is deleted below
	//	must stay what it is.
	static char sDirectory[APPLICATION_MAX_PATH], sFile[APPLICATION_MAX_PATH];
	snprintf(sDirectory, sizeof(sDirectory), "%c:\\FrozenTest.tmp", sPath[0]);
	snprintf(sFile, sizeof(sFile), "%s\\Data.txt", sDirectory);
	FileSystem::DeleteTree(sDirectory);
	const bool bMade = FileSystem::CreateDirectory(sDirectory);
	if(bMade)	//Not on a CD.
	{
		{
			File Out(sFile, FILE_WRITE | FILE_CREATE);
			Check(Out.IsOpen() && Out.Write("0123456789", 10) == 10, "write a file");
		}
		File In(sFile, FILE_READ);
		char sRead[16] = "";
		Check(In.IsOpen() && In.Size() == 10 && In.Seek(4) && In.Read(sRead, 6) == 6 && memcmp(sRead, "456789", 6) == 0, "read a file");
		In.Close();
		SYSFILEINFO Info;
		Check(FileSystem::GetFileInfo(sFile, &Info), "file information");
		uint uPosition = 0;
		Check(FileSystem::ReadDirectory(sDirectory, &uPosition, &Info, 1) == 1 && strcmp(Info.sName, "Data.txt") == 0, "read a directory");
		Check(FileSystem::DeleteTree(sDirectory), "delete a tree");
	}

	SystemDate Date;
	GetDate(&Date);
	Check(Date.Year >= 2024 && Date.Month >= 1 && Date.Month <= 12, "date");
	SystemTime Time;
	GetTime(&Time);
	Check(Time.Hour < 24 && Time.Minute < 60, "time");
	const ui64 uStart = GetTickCount64();
	Sleep(50);
	Check(GetTickCount64() - uStart >= 45, "sleep and tick count");

	SYSMEMORYINFO Memory;
	GetMemoryInfo(&Memory);
	Check(Memory.uPageSize && Memory.uUsedPages && Memory.uUsedPages < Memory.uPageCount, "memory information");

	Check(SetEnv("FROZEN", "yes") && GetEnv("FROZEN", sText, sizeof(sText)) && strcmp(sText, "yes") == 0, "environment");

	printf("FrozenConsole: %s\n", iFailed ? "failed" : "passed");
	return iFailed;
}
