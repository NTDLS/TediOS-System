////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MCPSERV_SYMBOLS_CPP_
#define _MCPSERV_SYMBOLS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See Symbols.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/sprintf.H"

#include "Symbols.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_DRIVERS		64
#define MAX_FUNCTION		0x10000		//Something without a size, like the end of the kernel, is not the name of all that is after it.

typedef struct _tag_Symbol_File {
	String Path;
	SYSFILETIME Modified;
	ui64 uSize;
	DebugFile *pFile;
} SYMBOLFILE;

//A part of the memory that belongs to a file.
typedef struct _tag_Symbol_Module {
	String Name;
	String Path;
	ui64 uBase;				//What an address in the file needs.
	ui64 uStart;
	ui64 uEnd;
} SYMBOLMODULE;

static List<SYMBOLFILE> *gFiles;
static Mutex gFilesLock;		//Also for what is in them.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Symbols::Start(void)
{
	gFiles = new List<SYMBOLFILE>();
}

bool Symbols::FindProcessPath(uint uProcess, char *sOut)
{
	const uint uRoom = ListProcesses(NULL, 0) + 16;
	PROCESSINFO *pProcesses = new PROCESSINFO[uRoom];
	const uint uCount = ListProcesses(pProcesses, uRoom);
	bool bFound = false;
	for(uint uIndex = 0; uIndex < uCount && uIndex < uRoom && !bFound; uIndex++)
	{
		bFound = pProcesses[uIndex].uId == uProcess;
		if(bFound)
		{
			strcpy(sOut, pProcesses[uIndex].sPath);
		}
	}
	delete[] pProcesses;
	return bFound;
}

//The file as it is on the disk now. NULL if it has no symbols. With gFilesLock.
static const DebugFile *Load(const char *sPath)
{
	SYSFILEINFO Info;
	if(!FileSystem::GetFileInfo(sPath, &Info))
	{
		return NULL;
	}
	for(uint uFile = 0; uFile < gFiles->Count(); uFile++)
	{
		SYMBOLFILE &Known = (*gFiles)[uFile];
		if(Known.Path.IsSameName(sPath))
		{
			if(Known.uSize == Info.uSize && memcmp(&Known.Modified, &Info.Modified, sizeof(Info.Modified)) == 0)
			{
				return Known.pFile;
			}
			delete Known.pFile;
			Known.pFile = new DebugFile();
			Known.uSize = Info.uSize;
			Known.Modified = Info.Modified;
			(void)Known.pFile->Load(sPath, 0);
			return Known.pFile;
		}
	}
	SYMBOLFILE File;
	File.Path = sPath;
	File.Modified = Info.Modified;
	File.uSize = Info.uSize;
	File.pFile = new DebugFile();
	(void)File.pFile->Load(sPath, 0);
	gFiles->Add(File);
	return File.pFile;
}

//Where a library of an application is: next to it, or in the system.
static String LibraryPath(const char *sApplication, const char *sName)
{
	const String Next = String(sApplication, LastIndexOf(sApplication, '\\') + 1) + sName;
	SYSFILEINFO Info;
	char sSystem[APPLICATION_MAX_PATH];
	if(!FileSystem::GetFileInfo(Next.Text(), &Info) && FindSystemFile((String(LIBRARY_DIRECTORY "\\") + sName).Text(), sSystem))
	{
		return String(sSystem);
	}
	return Next;
}

//Everything that has code in this space: the kernel and its drivers, or a process.
static List<SYMBOLMODULE> ModulesOf(uint uProcess)
{
	List<SYMBOLMODULE> Modules;
	char sPath[APPLICATION_MAX_PATH];
	SYMBOLMODULE Module;
	if(!uProcess)
	{
		if(FindSystemFile(KERNEL_SYMBOLS, sPath))
		{
			Module.Name = "the kernel";
			Module.Path = sPath;
			Module.uBase = 0;
			Module.uStart = 0;
			Module.uEnd = 0;	//Only its symbols know.
			Modules.Add(Module);
		}
		DRIVERLISTITEM *pDrivers = new DRIVERLISTITEM[MAX_DRIVERS];
		const uint uCount = ListDrivers(pDrivers, MAX_DRIVERS);
		for(uint uDriver = 0; uDriver < uCount && uDriver < MAX_DRIVERS; uDriver++)
		{
			if(pDrivers[uDriver].uAddress && FindSystemFile((String(DRIVER_DIRECTORY "\\") + pDrivers[uDriver].sName).Text(), sPath))
			{
				Module.Name = pDrivers[uDriver].sName;
				Module.Path = sPath;
				Module.uBase = pDrivers[uDriver].uAddress;
				Module.uStart = Module.uBase;
				Module.uEnd = Module.uBase + pDrivers[uDriver].uBytes;
				Modules.Add(Module);
			}
		}
		delete[] pDrivers;
		return Modules;
	}
	char sApplication[PROCESSINFO_PATH];
	if(!Symbols::FindProcessPath(uProcess, sApplication))
	{
		return Modules;
	}
	DEBUGMODULE *pModules = new DEBUGMODULE[BINARY_MAX_LIBRARIES + 1];
	const uint uCount = Diagnostics::ListModules(uProcess, pModules, BINARY_MAX_LIBRARIES + 1);
	for(uint uModule = 0; uModule < uCount && uModule < BINARY_MAX_LIBRARIES + 1; uModule++)
	{
		const DEBUGMODULE &Item = pModules[uModule];
		Module.Name = uModule ? Item.sName : sApplication + LastIndexOf(sApplication, '\\') + 1;
		Module.Path = uModule ? LibraryPath(sApplication, Item.sName) : String(sApplication);
		Module.uBase = Item.uAddress;
		Module.uStart = Item.uStart;
		Module.uEnd = Item.uStart + Item.uBytes;
		Modules.Add(Module);
	}
	delete[] pModules;
	return Modules;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//uOffset is an address in the file. Empty if it is in no function.
static String DescribeIn(const char *sPath, const char *sModule, ui64 uOffset)
{
	MutexGuard Guard(&gFilesLock);
	const DebugFile *pFile = Load(sPath);
	uint uInFunction = 0;
	String Text = pFile ? pFile->DataName(uOffset, &uInFunction) : String();
	if(pFile && Text.IsEmpty())
	{
		Text = pFile->FunctionName(uOffset, &uInFunction);
	}
	if(Text.IsEmpty() || uInFunction >= MAX_FUNCTION)
	{
		return String();
	}
	char sText[APPLICATION_MAX_PATH + 40];
	snprintf(sText, sizeof(sText), "+0x%X in %s", uInFunction, sModule);
	Text += sText;
	LINEINFO Line;
	if(pFile->FindOwnLine(uOffset, &Line) && Line.uLine)
	{
		snprintf(sText, sizeof(sText), ", %s:%u", pFile->FilePath(Line.uFile), Line.uLine);
		Text += sText;
	}
	return Text;
}

static String WithAddress(ui64 uAddress, const String &Name)
{
	char sAddress[24];
	snprintf(sAddress, sizeof(sAddress), "0x%llX", uAddress);
	return Name.IsEmpty() ? String(sAddress) : String(sAddress) + " " + Name;
}

String Symbols::Describe(uint uProcess, ui64 uAddress)
{
	const List<SYMBOLMODULE> Modules = ModulesOf((uAddress >= PROCESS_IMAGE_ADDRESS) ? uProcess : 0);
	for(uint uModule = Modules.Count(); uModule > 0; uModule--)	//The drivers before the kernel.
	{
		const SYMBOLMODULE &Module = Modules[uModule - 1];
		if((uAddress >= Module.uStart && uAddress < Module.uEnd) || !Module.uEnd)
		{
			return WithAddress(uAddress, DescribeIn(Module.Path.Text(), Module.Name.Text(), uAddress - Module.uBase));
		}
	}
	return WithAddress(uAddress, String());
}

String Symbols::DescribeInFile(const char *sApplication, const char *sModule, ui64 uOffset)
{
	const String Path = *sModule ? LibraryPath(sApplication, sModule) : String(sApplication);
	const char *sName = *sModule ? sModule : sApplication + LastIndexOf(sApplication, '\\') + 1;
	return DescribeIn(Path.Text(), sName, uOffset);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Symbols::Resolve(ToolCall *pCall, uint uSpace, const char *sText, ui64 *pAddress)
{
	if(ParseNumber(sText, pAddress))
	{
		return true;
	}
	if(uSpace == MEMORYSPACE_DEVICE)
	{
		return pCall->Fail("A device has no symbols: give the physical address, like 0xFEE00000.");
	}
	String Name(sText);
	ui64 uMore = 0;
	const int iPlus = LastIndexOf(sText, '+');
	if(iPlus > 0 && ParseNumber(sText + iPlus + 1, &uMore))
	{
		Name = String(sText, iPlus);
	}
	const List<SYMBOLMODULE> Modules = ModulesOf(uSpace);
	MutexGuard Guard(&gFilesLock);
	for(uint uModule = 0; uModule < Modules.Count(); uModule++)
	{
		const DebugFile *pFile = Load(Modules[uModule].Path.Text());
		if(pFile && pFile->FindSymbol(Name.Text(), pAddress))
		{
			*pAddress += Modules[uModule].uBase + uMore;
			return true;
		}
	}
	return pCall->Fail(Modules.Count() ? "There is no symbol \"%s\". find_symbols searches for a part of a name." : "There is no such process, so no \"%s\".", Name.Text());
}

void Symbols::Search(ToolCall *pCall, uint uSpace, const char *sPart, uint uMaxCount)
{
	const List<SYMBOLMODULE> Modules = ModulesOf(uSpace);
	MutexGuard Guard(&gFilesLock);
	uint uFound = 0;
	for(uint uModule = 0; uModule < Modules.Count(); uModule++)
	{
		const DebugFile *pFile = Load(Modules[uModule].Path.Text());
		for(uint uSymbol = 0; pFile && uSymbol < pFile->SymbolCount(); uSymbol++)
		{
			ui64 uAddress;
			uint uBytes;
			bool bVariable;
			const String Name = pFile->SymbolAt(uSymbol, &uAddress, &uBytes, &bVariable);
			if(ContainsText(Name.Text(), sPart) && uFound++ < uMaxCount)
			{
				pCall->Print("0x%llX %s %u bytes  %s  (%s)\n", uAddress + Modules[uModule].uBase, bVariable ? "variable" : "function", uBytes, Name.Text(),
					Modules[uModule].Name.Text());
			}
		}
	}
	if(!uFound)
	{
		pCall->Print("No symbol has \"%s\" in its name.\n", sPart);
	}
	else if(uFound > uMaxCount)
	{
		pCall->Print("[%u more: use a longer part of the name]\n", uFound - uMaxCount);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
