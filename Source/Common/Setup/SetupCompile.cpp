////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SETUP_SETUPCOMPILE_CPP_
#define _SETUP_SETUPCOMPILE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Compiling a script into a setup file, see Setup.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"
#include "../Text/Text.h"
#include "../Zip/ZipWriter.h"
#include "../Elf.h"
#include "../Imaging/ApplicationIcon.h"

#include "SetupFiles.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SETUP_MAX_DEPTH		16
#define SETUP_COPY_SIZE		(64 * 1024)
#define SETUP_STUB_MAX		(32 * 1024 * 1024)
#define SETUP_ICON_MAX		(1024 * 1024)		//Of all sizes together.

typedef struct _tag_Compiler {
	ZipWriter Zip;
	SetupActions Targets;		//The paths in the application's directory, to find one that is there twice.
	DataText Keep;				//The lines of "keep:" of the manifest.
	SETUPMESSAGE Message;
	void *pUser;
	char *sWhy;
} COMPILER;

static bool Fail(COMPILER *pCompiler, const char *sWhat, const char *sAbout)
{
	snprintf(pCompiler->sWhy, SETUP_WHY_SIZE, "%s: %s.", sAbout, sWhat);
	return false;
}

static const char *TextOf(const DataNode *pItem, const char *sName)
{
	const DataNode *pNode = pItem ? pItem->Child(sName) : NULL;
	return pNode ? pNode->Text() : NULL;
}

static bool IsTrue(const char *sValue)
{
	return sValue && (strcmpi(sValue, "true") == 0 || strcmpi(sValue, "yes") == 0);
}

//Each key of the node is one of these.
static bool OnlyKeys(COMPILER *pCompiler, const DataNode *pNode, const char *const *psKeys, const char *sWhere)
{
	for(const DataNode *pChild = pNode ? pNode->First() : NULL; pChild; pChild = pChild->Next())
	{
		uint uKey = 0;
		while(psKeys[uKey] && strcmp(psKeys[uKey], pChild->Name()) != 0)
		{
			uKey++;
		}
		if(!psKeys[uKey])
		{
			snprintf(pCompiler->sWhy, SETUP_WHY_SIZE, "Line %u: \"%s\" is not a key of %s.", pChild->Line(), pChild->Name(), sWhere);
			return false;
		}
	}
	return true;
}

//sSource is a file, sTarget its path in the directory of the application.
static bool AddFile(COMPILER *pCompiler, const char *sSource, const char *sTarget, bool bKeep)
{
	if(!SetupFiles::ValidTarget(sTarget) || strcmpi(sTarget, SETUP_MANIFEST) == 0 || strcmpi(sTarget, SETUP_LICENSE) == 0 || strcmpi(sTarget, SETUP_UNINSTALL_FILE) == 0)
	{
		return Fail(pCompiler, "a file can not be installed there", sTarget);
	}
	if(pCompiler->Targets.Find(sTarget) >= 0)
	{
		return Fail(pCompiler, "two files are installed there", sTarget);
	}
	if(pCompiler->Message)
	{
		pCompiler->Message(pCompiler->pUser, sTarget);
	}
	if(pCompiler->Zip.AddAs(sSource, sTarget) != ZIP_OK)
	{
		return Fail(pCompiler, pCompiler->Zip.ErrorText(), sSource);
	}
	if(!pCompiler->Targets.Add(SETUP_FILE, sTarget) || (bKeep && !(SetupFiles::AddText(&pCompiler->Keep, "  - ")
		&& SetupFiles::AddQuoted(&pCompiler->Keep, sTarget) && SetupFiles::AddText(&pCompiler->Keep, "\r\n"))))
	{
		return Fail(pCompiler, "there is not enough memory", sTarget);
	}
	return true;
}

//Every file in sSource that fits sPattern, NULL for all of them and those in its directories. sTarget can be "".
static bool AddDirectory(COMPILER *pCompiler, const char *sSource, const char *sTarget, const char *sPattern, bool bKeep, uint uDepth)
{
	if(uDepth > SETUP_MAX_DEPTH)
	{
		return Fail(pCompiler, "the directories are too deep", sSource);
	}
	SYSFILEINFO Info;
	uint uPosition = 0;
	uint uRead;
	while((uRead = FileSystem::ReadDirectory(sSource, &uPosition, &Info, 1)) == 1)
	{
		char sFrom[APPLICATION_MAX_PATH];
		char sTo[APPLICATION_MAX_PATH];
		if(strcmp(Info.sName, ".") == 0 || strcmp(Info.sName, "..") == 0)
		{
			continue;
		}
		snprintf(sFrom, sizeof(sFrom), "%s\\%s", sSource, Info.sName);
		snprintf(sTo, sizeof(sTo), "%s%s%s", sTarget, sTarget[0] ? "\\" : "", Info.sName);
		if(Info.uAttributes & FILEATTRIB_DIRECTORY)
		{
			if(!sPattern && !AddDirectory(pCompiler, sFrom, sTo, NULL, bKeep, uDepth + 1))
			{
				return false;
			}
		}
		else if((!sPattern || FileSystem::MatchesPattern(Info.sName, sPattern)) && !AddFile(pCompiler, sFrom, sTo, bKeep))
		{
			return false;
		}
	}
	return true;
}

//A path of the script: complete, or relative to it.
static void SourcePath(const char *sScriptDirectory, const char *sPath, char *sOut)
{
	if(sPath[0] && sPath[1] == ':')
	{
		snprintf(sOut, APPLICATION_MAX_PATH, "%s", sPath);
	}
	else{
		snprintf(sOut, APPLICATION_MAX_PATH, "%s\\%s", sScriptDirectory, sPath);
	}
}

//One item of "files:".
static bool AddFiles(COMPILER *pCompiler, const DataNode *pItem, const char *sScriptDirectory)
{
	static const char *const sKeys[] = { "from", "to", "keep", NULL };
	const char *sFrom = TextOf(pItem, "from");
	const char *sTo = TextOf(pItem, "to");
	const bool bKeep = IsTrue(TextOf(pItem, "keep"));
	if(!OnlyKeys(pCompiler, pItem, sKeys, "files"))
	{
		return false;
	}
	if(!sFrom || !sFrom[0])
	{
		snprintf(pCompiler->sWhy, SETUP_WHY_SIZE, "Line %u: an item of files has no \"from\".", pItem->Line());
		return false;
	}

	//A pattern at the end is not part of the path.
	char sPath[APPLICATION_MAX_PATH];
	SourcePath(sScriptDirectory, sFrom, sPath);
	char sPattern[FILE_MAX_NAME] = "";
	const int iName = LastIndexOf(sPath, '\\');
	if(iName > 0 && FileSystem::HasPattern(sPath + iName + 1))
	{
		snprintf(sPattern, sizeof(sPattern), "%s", sPath + iName + 1);
		sPath[iName] = '\0';
	}
	if(!SetupFiles::Exists(sPath))
	{
		return Fail(pCompiler, "it is not there", sFrom);
	}

	char sTarget[APPLICATION_MAX_PATH];
	snprintf(sTarget, sizeof(sTarget), "%s", sTo ? sTo : "");
	uint uLength = strlen(sTarget);
	if(uLength && sTarget[uLength - 1] == '\\')
	{
		sTarget[--uLength] = '\0';
	}
	if(SetupFiles::IsDirectory(sPath))
	{
		return AddDirectory(pCompiler, sPath, sTarget, (sPattern[0] && strcmp(sPattern, "*") != 0) ? sPattern : NULL, bKeep, 0);
	}
	//One file: "to" is its directory.
	char sFile[APPLICATION_MAX_PATH];
	snprintf(sFile, sizeof(sFile), "%s%s%s", sTarget, uLength ? "\\" : "", sPath + LastIndexOf(sPath, '\\') + 1);
	return AddFile(pCompiler, sPath, sFile, bKeep);
}

//"readme:" is installed next to the application, unless "files:" has it already. "license:" only goes into the setup file.
static bool AddTexts(COMPILER *pCompiler, const char *sReadme, const char *sLicense, const char *sScriptDirectory, DataText *pManifest)
{
	char sPath[APPLICATION_MAX_PATH];
	if(sReadme && sReadme[0])
	{
		SourcePath(sScriptDirectory, sReadme, sPath);
		const char *sName = sPath + LastIndexOf(sPath, '\\') + 1;
		if(!SetupFiles::Exists(sPath) || SetupFiles::IsDirectory(sPath))
		{
			return Fail(pCompiler, "it is not there", sReadme);
		}
		if(pCompiler->Targets.Find(sName) < 0 && !AddFile(pCompiler, sPath, sName, false))
		{
			return false;
		}
		if(!SetupFiles::AddKey(pManifest, "readme: ", sName))
		{
			return Fail(pCompiler, "there is not enough memory", sReadme);
		}
	}
	if(sLicense && sLicense[0])
	{
		SourcePath(sScriptDirectory, sLicense, sPath);
		SYSFILEINFO Info;
		if(!FileSystem::GetFileInfo(sPath, &Info) || (Info.uAttributes & FILEATTRIB_DIRECTORY))
		{
			return Fail(pCompiler, "it is not there", sLicense);
		}
		if(Info.uSize > SETUP_LICENSE_MAX)
		{
			return Fail(pCompiler, "a license can have 256 KB at most", sLicense);
		}
		if(pCompiler->Zip.AddAs(sPath, SETUP_LICENSE) != ZIP_OK)
		{
			return Fail(pCompiler, pCompiler->Zip.ErrorText(), sLicense);
		}
	}
	return true;
}

//"shortcuts:" as it goes into the manifest.
static bool AddShortcuts(COMPILER *pCompiler, const DataNode *pShortcuts, DataText *pOut)
{
	static const char *const sPlaces[] = { "task_menu", "taskbar", "desktop", NULL };
	static const char *const sKeys[] = { "name", "application", "arguments", "menu", "icon", "optional", NULL };
	if(!pShortcuts)
	{
		return true;
	}
	if(!OnlyKeys(pCompiler, pShortcuts, sPlaces, "shortcuts") || !SetupFiles::AddText(pOut, "shortcuts:\r\n"))
	{
		return false;
	}
	for(const DataNode *pPlace = pShortcuts->First(); pPlace; pPlace = pPlace->Next())
	{
		for(const DataNode *pItem = pPlace->First(); pItem; pItem = pItem->Next())
		{
			const char *sName = TextOf(pItem, "name");
			const char *sApplication = TextOf(pItem, "application");
			const char *sMenu = TextOf(pItem, "menu");
			if(!OnlyKeys(pCompiler, pItem, sKeys, "a shortcut"))
			{
				return false;
			}
			if(!sName || !sApplication || !SetupFiles::ValidName(sName) || (sMenu && sMenu[0] && !SetupFiles::ValidTarget(sMenu)))
			{
				snprintf(pCompiler->sWhy, SETUP_WHY_SIZE, "Line %u: a shortcut needs a \"name\" that a file can have, and an "
					"\"application\". \"menu\" is a directory.", pItem->Line());
				return false;
			}
			if(!(SetupFiles::AddText(pOut, "  - place: ") && SetupFiles::AddQuoted(pOut, pPlace->Name()) && SetupFiles::AddText(pOut, "\r\n")
				&& SetupFiles::AddKey(pOut, "    name: ", sName) && SetupFiles::AddKey(pOut, "    application: ", sApplication)
				&& SetupFiles::AddKey(pOut, "    arguments: ", TextOf(pItem, "arguments")) && SetupFiles::AddKey(pOut, "    menu: ", sMenu) && SetupFiles::AddKey(pOut, "    icon: ", TextOf(pItem, "icon"))
				&& (!IsTrue(TextOf(pItem, "optional")) || SetupFiles::AddText(pOut, "    optional: true\r\n"))))
			{
				return Fail(pCompiler, "there is not enough memory", sName);
			}
		}
	}
	return true;
}

//The whole file, for free(). NULL if it can not be read, or is larger than uMaximum.
static byte *ReadWhole(const char *sPath, uint *pBytes, uint uMaximum)
{
	File Input(sPath, FILE_READ);
	if(!Input.IsOpen() || !Input.Size() || Input.Size() > uMaximum)
	{
		return NULL;
	}
	const uint uBytes = (uint)Input.Size();
	byte *pData = (byte *)malloc(uBytes);
	if(pData && Input.Read(pData, uBytes) != uBytes)
	{
		free(pData);
		return NULL;
	}
	*pBytes = uBytes;
	return pData;
}

//Adds one PNG file to the icons as the section of an application has them.
static bool AddIcon(COMPILER *pCompiler, const char *sIcon, const char *sScriptDirectory, byte *pIcons, uint *pBytes)
{
	static const byte uSignature[8] = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A };
	char sPath[APPLICATION_MAX_PATH];
	SourcePath(sScriptDirectory, sIcon, sPath);
	uint uSize = 0;
	byte *pData = ReadWhole(sPath, &uSize, SETUP_ICON_MAX);
	const uint uNeeded = (sizeof(uint) + uSize + APPLICATIONICON_ALIGNMENT - 1) & ~(APPLICATIONICON_ALIGNMENT - 1);
	const bool bOk = pData && uSize > sizeof(uSignature) && memcmp(pData, (void *)uSignature, sizeof(uSignature)) == 0
		&& *pBytes + uNeeded <= SETUP_ICON_MAX;
	if(bOk)
	{
		memcpy(pIcons + *pBytes, &uSize, sizeof(uint));
		memcpy(pIcons + *pBytes + sizeof(uint), pData, uSize);
		*pBytes += uNeeded;
	}
	free(pData);
	return bOk || Fail(pCompiler, "it is not a PNG file, or the icons are more than 1 MB", sIcon);
}

//Puts other icons into the application in *ppStub: at its end, where the header of the section then points to.
static bool SetIcons(byte **ppStub, uint *pStubBytes, const byte *pIcons, uint uIconBytes)
{
	const uint uStub = *pStubBytes;
	const uint uPlace = (uStub + APPLICATIONICON_ALIGNMENT - 1) & ~(APPLICATIONICON_ALIGNMENT - 1);
	byte *pStub = (byte *)realloc(*ppStub, uPlace + uIconBytes);
	if(!pStub)
	{
		return false;
	}
	*ppStub = pStub;
	memset(pStub + uStub, 0, uPlace - uStub);
	memcpy(pStub + uPlace, pIcons, uIconBytes);
	const ELFHEADER *pHeader = (const ELFHEADER *)pStub;
	if(uStub < sizeof(ELFHEADER) || memcmp((void *)pHeader->Magic, (void *)ELF_MAGIC, sizeof(pHeader->Magic)) != 0
		|| pHeader->uSectionBytes != sizeof(ELFSECTION) || pHeader->uSectionNames >= pHeader->uSections
		|| pHeader->uSectionOffset + (ui64)pHeader->uSections * sizeof(ELFSECTION) > uStub)
	{
		return false;
	}
	ELFSECTION *pSections = (ELFSECTION *)(pStub + pHeader->uSectionOffset);
	const ELFSECTION *pNames = &pSections[pHeader->uSectionNames];
	const uint uLength = strlen(APPLICATIONICON_SECTION) + 1;
	for(uint uSection = 0; uSection < pHeader->uSections; uSection++)
	{
		const ui64 uName = pNames->uOffset + pSections[uSection].uName;
		if(uName + uLength <= uStub && memcmp(pStub + uName, (void *)APPLICATIONICON_SECTION, uLength) == 0)
		{
			pSections[uSection].uOffset = uPlace;
			pSections[uSection].uBytes = uIconBytes;
			*pStubBytes = uPlace + uIconBytes;
			return true;
		}
	}
	return false;
}

//The stub, with the icons of "icon:" if there is one, which is a PNG file or a list of them.
static byte *MakeStub(COMPILER *pCompiler, const char *sStub, const DataNode *pIcon, const char *sScriptDirectory, uint *pBytes)
{
	byte *pStub = ReadWhole(sStub, pBytes, SETUP_STUB_MAX);
	if(!pStub)
	{
		(void)Fail(pCompiler, "it can not be read", sStub);
		return NULL;
	}
	if(!pIcon)
	{
		return pStub;
	}
	byte *pIcons = (byte *)calloc(1, SETUP_ICON_MAX);
	uint uBytes = 0;
	bool bOk = pIcons != NULL;
	if(pIcon->Kind() == DATA_VALUE)
	{
		bOk = bOk && AddIcon(pCompiler, pIcon->Text(), sScriptDirectory, pIcons, &uBytes);
	}
	else{
		for(const DataNode *pItem = pIcon->First(); pItem && bOk; pItem = pItem->Next())
		{
			bOk = AddIcon(pCompiler, pItem->Text() ? pItem->Text() : "", sScriptDirectory, pIcons, &uBytes);
		}
	}
	if(bOk && uBytes && !SetIcons(&pStub, pBytes, pIcons, uBytes))
	{
		bOk = Fail(pCompiler, "its icons can not be replaced", sStub);
	}
	free(pIcons);
	if(!bOk)
	{
		free(pStub);
		return NULL;
	}
	return pStub;
}

//The stub, then the zip file.
static bool Join(const byte *pStub, uint uStubBytes, const char *sZip, const char *sOutput)
{
	char sTemporary[APPLICATION_MAX_PATH];
	File Output;
	byte *pBuffer = (byte *)malloc(SETUP_COPY_SIZE);
	bool bOk = pBuffer && FileSystem::MakeTemporary(sOutput, sTemporary) && Output.Open(sTemporary, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE)
		&& Output.Write((void *)pStub, uStubBytes) == uStubBytes;
	if(bOk)
	{
		File Input(sZip, FILE_READ);
		bOk = Input.IsOpen();
		uint uRead = 1;
		while(bOk && uRead)
		{
			uRead = Input.Read(pBuffer, SETUP_COPY_SIZE);
			bOk = uRead != FILE_ERROR && (!uRead || Output.Write(pBuffer, uRead) == uRead);
		}
	}
	free(pBuffer);
	if(Output.IsOpen())
	{
		Output.Close();
		bOk = bOk && FileSystem::Replace(sTemporary, sOutput);
		if(!bOk)
		{
			FileSystem::DeleteFile(sTemporary);
		}
	}
	return bOk;
}

static void Warn(COMPILER *pCompiler, const char *sWhat, const char *sAbout)
{
	char sText[APPLICATION_MAX_PATH + 96];
	snprintf(sText, sizeof(sText), "Warning: %s: %s.", sAbout, sWhat);
	if(pCompiler->Message)
	{
		pCompiler->Message(pCompiler->pUser, sText);
	}
}

//What the script names and nothing installs.
static void CheckNames(COMPILER *pCompiler, const DataNode *pRoot)
{
	const char *sRun = TextOf(pRoot, "run_after");
	if(sRun && pCompiler->Targets.Find(sRun) < 0)
	{
		Warn(pCompiler, "\"run_after\" is not one of the files, so the setup will not offer to run it", sRun);
	}
	const DataNode *pShortcuts = pRoot->Child("shortcuts");
	for(const DataNode *pPlace = pShortcuts ? pShortcuts->First() : NULL; pPlace; pPlace = pPlace->Next())
	{
		for(const DataNode *pItem = pPlace->First(); pItem; pItem = pItem->Next())
		{
			char sFound[APPLICATION_MAX_PATH];
			const char *sApplication = TextOf(pItem, "application");
			const char *sIcon = TextOf(pItem, "icon");
			if(sApplication && pCompiler->Targets.Find(sApplication) < 0 && !FindInstalledApplication(sApplication, sFound))
			{
				Warn(pCompiler, "a shortcut starts it, but it is not one of the files and not installed here", sApplication);
			}
			if(sIcon && pCompiler->Targets.Find(sIcon) < 0 && !SetupFiles::Exists(sIcon))
			{
				Warn(pCompiler, "a shortcut has this icon, but it is not one of the files", sIcon);
			}
		}
	}
}

static bool CompileScript(COMPILER *pCompiler, const DataDocument *pDocument, const char *sScript, const char *sStub, char *sOutput)
{
	static const char *const sKeys[] = { "name", "version", "publisher", "website", "files", "shortcuts", "run_after", "readme", "license", "icon", NULL };
	static const char *const sLater[] = { "associations", "context_menu", "path", "startup", "after_install", "before_uninstall", "requires", NULL };
	const DataNode *pRoot = pDocument->Root();
	for(uint uKey = 0; sLater[uKey]; uKey++)
	{
		if(pRoot && pRoot->Child(sLater[uKey]))
		{
			return Fail(pCompiler, "it is not supported yet", sLater[uKey]);
		}
	}
	if(!OnlyKeys(pCompiler, pRoot, sKeys, "a setup script"))
	{
		return false;
	}
	const char *sName = TextOf(pRoot, "name");
	const char *sVersion = TextOf(pRoot, "version");
	const DataNode *pFiles = pRoot ? pRoot->Child("files") : NULL;
	if(!sName || !SetupFiles::ValidName(sName))
	{
		return Fail(pCompiler, "it needs a \"name\" that a directory can have", sScript);
	}
	if(!sVersion || !sVersion[0] || !pFiles || !pFiles->First())
	{
		return Fail(pCompiler, "it needs a \"version\" and \"files\"", sScript);
	}

	char sDirectory[APPLICATION_MAX_PATH];
	snprintf(sDirectory, sizeof(sDirectory), "%s", sScript);
	sDirectory[LastIndexOf(sDirectory, '\\')] = '\0';
	if(!sOutput[0])
	{
		snprintf(sOutput, APPLICATION_MAX_PATH, "%s\\%s-Setup.bxe", sDirectory, sName);
	}
	char sZip[APPLICATION_MAX_PATH];
	char sManifest[APPLICATION_MAX_PATH];
	char sBeside[APPLICATION_MAX_PATH];
	snprintf(sBeside, sizeof(sBeside), "%s.zip", sOutput);
	if(!FileSystem::MakeTemporary(sBeside, sZip) || pCompiler->Zip.Create(sZip) != ZIP_OK)
	{
		return Fail(pCompiler, "it can not be written", sOutput);
	}

	bool bOk = true;
	for(const DataNode *pItem = pFiles->First(); pItem && bOk; pItem = pItem->Next())
	{
		bOk = AddFiles(pCompiler, pItem, sDirectory);
	}

	DataText Manifest;
	Manifest.Init();
	if(bOk)
	{
		CheckNames(pCompiler, pRoot);
	}
	bOk = bOk && SetupFiles::AddKey(&Manifest, "name: ", sName) && SetupFiles::AddKey(&Manifest, "version: ", sVersion)
		&& SetupFiles::AddKey(&Manifest, "publisher: ", TextOf(pRoot, "publisher"))
		&& SetupFiles::AddKey(&Manifest, "website: ", TextOf(pRoot, "website"))
		&& SetupFiles::AddKey(&Manifest, "run_after: ", TextOf(pRoot, "run_after"))
		&& AddShortcuts(pCompiler, pRoot->Child("shortcuts"), &Manifest)
		&& AddTexts(pCompiler, TextOf(pRoot, "readme"), TextOf(pRoot, "license"), sDirectory, &Manifest);
	if(bOk && pCompiler->Keep.uLength)
	{
		bOk = SetupFiles::AddText(&Manifest, "keep:\r\n") && Manifest.Add(pCompiler->Keep.sText, pCompiler->Keep.uLength);
	}
	bOk = bOk && FileSystem::MakeTemporary(sBeside, sManifest) && SetupFiles::WriteText(sManifest, &Manifest);
	Manifest.Free();
	if(bOk)
	{
		bOk = pCompiler->Zip.AddAs(sManifest, SETUP_MANIFEST) == ZIP_OK && pCompiler->Zip.Finish() == ZIP_OK;
		if(!bOk)
		{
			(void)Fail(pCompiler, pCompiler->Zip.ErrorText(), sOutput);
		}
		(void)FileSystem::DeleteFile(sManifest);
	}
	if(bOk)
	{
		uint uStubBytes = 0;
		byte *pStub = MakeStub(pCompiler, sStub, pRoot->Child("icon"), sDirectory, &uStubBytes);
		bOk = pStub != NULL;
		if(bOk && !Join(pStub, uStubBytes, sZip, sOutput))
		{
			bOk = Fail(pCompiler, "it can not be written", sOutput);
		}
		free(pStub);
	}
	(void)FileSystem::DeleteFile(sZip);
	return bOk;
}

bool Setup::Compile(const char *sScript, const char *sStub, char *sOutput, SETUPMESSAGE Message, void *pUser, char *sWhy)
{
	sWhy[0] = '\0';
	char sFound[APPLICATION_MAX_PATH];
	if(!sStub)
	{
		if(!FindSystemApplication(SETUP_STUB, sFound))
		{
			snprintf(sWhy, SETUP_WHY_SIZE, "The application " SETUP_STUB " is not there.");
			return false;
		}
		sStub = sFound;
	}
	DataDocument Document;
	if(!Document.Load(sScript, DATA_FORMAT_YAML))
	{
		snprintf(sWhy, SETUP_WHY_SIZE, "%s: %s, line %u.", sScript, Document.ErrorText(), Document.ErrorLine());
		return false;
	}
	COMPILER *pCompiler = new COMPILER();
	pCompiler->Keep.Init();
	pCompiler->Message = Message;
	pCompiler->pUser = pUser;
	pCompiler->sWhy = sWhy;
	const bool bOk = CompileScript(pCompiler, &Document, sScript, sStub, sOutput);
	if(!bOk && !sWhy[0])
	{
		snprintf(sWhy, SETUP_WHY_SIZE, "It could not be compiled: there is not enough memory, or the disk is full.");
	}
	pCompiler->Keep.Free();
	delete pCompiler;
	return bOk;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
