////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BUILDER_CPP_
#define _BUILDER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See Builder.h. The jobs and libraries are only freed when the application ends: until then, something can still need them.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/sprintf.H"
#include "Common/Crypto/Sha256.h"

#include "Builder.h"
#include "AbiGuard.h"
#include "ElfFile.h"
#include "Common/BuildTools/Files.h"
#include "Common/BuildTools/ObjectState.h"
#include "Common/FormFiles/FormFile.h"
#include "Common/FormFiles/ResourceFile.h"
#include "Common/CodeTools/Project.h"

static const char *const KernelDirectories[] = { "Core", "Drivers", "FileSystems", "HyperV", "Network", "Desktop", "USB", "Sound" };
static const char *const KernelLibraries[] = { "", "Crypto", "SHA1", "Wifi", "Uacpi\\Original\\source" };
#define UACPI_INCLUDES		"Uacpi\\Original\\include"	//In Common. The kernel and uACPI itself need them.
static const char *const KernelAssemblies[] = { "Start", "BIOS", "ApStart" };	//The start comes first: it has the header.

#define COUNT(List)	(sizeof(List) / sizeof(List[0]))

//From FileSystem:
#define LIBRARIES_DIRECTORY	"System\\Libraries"
#define KERNEL_SYMBOLS		"System\\Kernel.sym"
#define HEADERS_DIRECTORY	"Development\\Includes"
//The SDK and the compilers: what goes here is next to FileSystem, in the repository, and on no image. The setup of Visual Dev installs it.
#define SDK_DIRECTORY		"Development"

//For the linker. The kernel only has to put addresses in tables and data (-z text). The file gets the names of the libraries that it really uses
//	(--as-needed).
#define LOAD_OPTIONS	"-z text -z now -z nocopyreloc -z noexecstack --as-needed --no-dynamic-linker --hash-style=sysv --build-id=sha1"
//Everything that a file needs must be in it or in its libraries (-z defs).
#define SHARED_OPTIONS	"-z defs " LOAD_OPTIONS
#define LINKER_TABLE	"_GLOBAL_OFFSET_TABLE_"		//The linker makes it: where the addresses are that the kernel fills in.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Where a path of a copy or an output is: in FileSystem, which is what is on the disk, or for what starts with SDK_DIRECTORY next to it.
static String PlaceOf(const String &FileSystem, const String &Path)
{
	const uint uLength = sizeof(SDK_DIRECTORY) - 1;
	const bool bSDK = Path.Length() >= uLength && (Path.Length() == uLength || Path.Text()[uLength] == '\\' || Path.Text()[uLength] == '/')
		&& Path.Start(uLength).IsSameName(SDK_DIRECTORY);
	return Files::Combine(bSDK ? Files::Directory(FileSystem) : FileSystem, Path);
}

Builder::Builder(const String &Root, bool bDebug)
	: bDebug(bDebug), ApplicationTools("CFLAGS"), KernelTools("KERNEL_CFLAGS", "KERNEL_C_FLAGS"), DriverTools("DRIVER_CFLAGS"), CompileOutputs(true)
{
	this->SourceDirectory = Root + "\\Source";
	this->CommonDirectory = this->SourceDirectory + "\\Common";
	this->SharedDirectory = Root + "\\Obj";
	this->ObjectsDirectory = bDebug ? this->SharedDirectory + "\\Debug" : this->SharedDirectory;
	this->SystemOptions = Toolchain::GetSystemOptions(bDebug);
	this->SystemDirectory = this->GetFileSystem(this->SourceDirectory);
	this->DriverSourcesDirectory = Root + "\\Source\\Drivers";
	this->DriversDirectory = this->SystemDirectory + "\\" DRIVER_DIRECTORY;
	this->VersionsDirectory = this->ObjectsDirectory + "\\Libraries";
	this->ArchivesDirectory = this->SharedDirectory + "\\Libraries";
	this->DevelopmentDirectory = PlaceOf(this->SystemDirectory, SDK_DIRECTORY "\\Libraries");
	this->StartObject = this->ObjectsDirectory + "\\start.obj";
	this->LinkerScript = this->CommonDirectory + "\\Application\\link.ld";
}

static String Quoted(const String &Text)
{
	return String("\"") + Text + "\"";
}

static int CompareFileNames(const String &First, const String &Second)
{
	return CompareNames(First.Text() + LastIndexOf(First.Text(), '\\') + 1, Second.Text() + LastIndexOf(Second.Text(), '\\') + 1);
}

static int ComparePaths(const String &First, const String &Second)
{
	return CompareNames(First.Text(), Second.Text());
}

static bool IsSource(const String &Path)
{
	const String Extension = Files::Extension(Path);
	return Extension.IsSameName(".cpp") || Extension.Is(".cc") || Extension.Is(".cxx") || Extension.Is(".S") || Extension.Is(".c");
}

static SourcesFile *GetSourcesFile(const BuildTarget *pTarget)
{
	return new SourcesFile(Files::Directory(pTarget->Directory), Files::Name(pTarget->Directory), "Application.txt");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Builder::Build(List<BuildTarget *> &AllTargets, bool bAll, bool bClean)
{
	const uint uStart = GetTickCount();
	bool bApplications = false;
	this->FindCommonDirectories(AllTargets);
	List<BuildTarget *> Targets, OnDemand;
	for(uint uTarget = 0; uTarget < AllTargets.Count(); uTarget++)
	{
		List<BuildTarget *> &Part = (bAll && this->UsesOnDemand(AllTargets[uTarget])) ? OnDemand : Targets;
		Part.Add(AllTargets[uTarget]);
	}
	for(uint uTarget = 0; uTarget < AllTargets.Count(); uTarget++)
	{
		bApplications = bApplications || !AllTargets[uTarget]->IsKernel();
		if(AllTargets[uTarget]->pProject)
		{
			const String Options = AllTargets[uTarget]->pProject->AllLinkerOptions();
			AllTargets[uTarget]->LinkerOptions = Options.IsEmpty() ? Options : String(" ") + Options;
		}
		else if(!AllTargets[uTarget]->IsKernel())
		{
			SourcesFile *pFile = GetSourcesFile(AllTargets[uTarget]);
			if(!pFile->OutputDirectory.IsEmpty())
			{
				AllTargets[uTarget]->OutputDirectory = pFile->OutputDirectory;
			}
			AllTargets[uTarget]->LinkerOptions = pFile->LinkerOptions;
			delete pFile;
		}
	}
	this->DeleteApplications(Targets, bAll ? AllTargets : List<BuildTarget *>());

	if(bApplications)
	{
		this->AddLibraries(Targets);
		this->AddAssembly(this->ApplicationTools, this->StartObject, this->CommonDirectory + "\\Application\\Start.asm");
		this->NoteObjects.Add(this->AddCommon(this->ApplicationTools, "Common", "Application"));
	}
	for(uint uTarget = 0; uTarget < Targets.Count(); uTarget++)
	{
		this->AddTarget(Targets[uTarget]);
	}
	this->Compile(bClean ? AllTargets : List<BuildTarget *>());

	printf("Linking...\n");
	this->LinkLibraries();
	if(bApplications && !this->bDebug)
	{
		this->CheckInterfaces();
	}
	List<Job *> LinkJobs;
	for(uint uTarget = 0; uTarget < Targets.Count(); uTarget++)
	{
		if(Targets[uTarget]->IsKernel())
		{
			this->AddSymbols(Targets[uTarget]);
			LinkJobs.Add(this->GetSymbolsJob(Targets[uTarget]));
		}
		LinkJobs.Add(this->GetLinkJob(Targets[uTarget]));
	}
	for(uint uDriver = 0; uDriver < this->Drivers.Count(); uDriver++)
	{
		LinkJobs.Add(this->GetLinkJob(this->Drivers[uDriver]));
	}
	Job::RunAll(LinkJobs);
	for(uint uDriver = 0; uDriver < this->Drivers.Count(); uDriver++)
	{
		this->CheckConstructors(this->Drivers[uDriver]->Name, this->GetOutput(this->Drivers[uDriver]));
	}
	for(uint uTarget = 0; uTarget < Targets.Count(); uTarget++)
	{
		if(!Targets[uTarget]->IsKernel() && this->GetUserObjects(Targets[uTarget]).Count() == 0)
		{
			this->CheckConstructors(Targets[uTarget]->Name, this->GetOutput(Targets[uTarget]));
		}
	}
	if(bApplications)
	{
		this->WriteDevelopmentFiles();
	}

	const char *sWhat = this->bDebug ? "Debug build" : "Build";
	const uint uTenths = (GetTickCount() - uStart) / 100;
	if(Targets.Count() == 1)
	{
		printf("%s succeeded: %s, %u.%u seconds\n", sWhat, Files::Name(this->GetOutput(Targets[0])).Text(), uTenths / 10, uTenths % 10);
	}
	else{
		uint uApplications = Targets.Count();
		printf("%s succeeded: ", sWhat);
		for(uint uTarget = 0; uTarget < Targets.Count(); uTarget++)
		{
			if(Targets[uTarget]->IsKernel())
			{
				printf("the kernel, %u drivers, ", this->Drivers.Count());
				uApplications--;
			}
		}
		printf("%u applications and %u libraries, %u.%u seconds\n", uApplications, this->Libraries.Count(), uTenths / 10, uTenths % 10);
	}
	for(uint uTarget = 0; uTarget < OnDemand.Count(); uTarget++)
	{
		this->CheckOnDemand(OnDemand[uTarget]);
	}
}

//Applications outside of TightOS can bring libraries of their own, in the Source\Common next to their applications.
void Builder::FindCommonDirectories(const List<BuildTarget *> &Targets)
{
	List<String> Others;
	for(uint uTarget = 0; uTarget < Targets.Count(); uTarget++)
	{
		const String Common = Targets[uTarget]->SourceRoot() + "\\Common";
		bool bKnown = Common.IsSameName(this->CommonDirectory.Text()) || !Files::DirectoryExists(Common);
		for(uint uOther = 0; uOther < Others.Count() && !bKnown; uOther++)
		{
			bKnown = Common.IsSameName(Others[uOther].Text());
		}
		if(!bKnown)
		{
			Others.Add(Common);
		}
	}
	Others.Sort(ComparePaths);
	this->CommonDirectories.Add(this->CommonDirectory);
	this->CommonDirectories.Add(Others);
}

//Where an application finds "Common/STDLib.H": first in its own Source, then in that of TightOS. Outside of TightOS, a header in Common can also use one of
//	TightOS as if they were next to each other: "../Forms/Forms.h". For that, any directory in Common of TightOS will do.
String Builder::GetSourceOptions(const String &SourceRoot)
{
	const String System = String(" -I") + Quoted(this->SourceDirectory);
	return SourceRoot.IsSameName(this->SourceDirectory.Text()) ? System : String(" -I") + Quoted(SourceRoot) + System + this->GetNeighborOption();
}

String Builder::GetNeighborOption(void)
{
	return String(" -I") + Quoted(this->CommonDirectory + "\\Application");
}

//The name of a library that only the Build.bat of an application that uses it builds, see SourcesFile.
bool Builder::IsOnDemand(const String &Name)
{
	bool bOnDemand = false;
	for(uint uCommon = 0; uCommon < this->CommonDirectories.Count(); uCommon++)
	{
		SourcesFile *pFile = new SourcesFile(this->CommonDirectories[uCommon], Name, "Library.txt");
		bOnDemand = bOnDemand || pFile->bOnDemand;
		delete pFile;
	}
	return bOnDemand;
}

bool Builder::UsesOnDemand(const BuildTarget *pTarget)
{
	for(uint uName = 0; uName < pTarget->Libraries.Count(); uName++)
	{
		if(this->IsOnDemand(pTarget->Libraries[uName]))
		{
			return true;
		}
	}
	return false;
}

static bool HasText(byte *pData, uint uBytes, const String &Text)
{
	const byte bFirst = (byte)Text.Text()[0];
	for(uint uStart = 0; uStart + Text.Length() <= uBytes; uStart++)
	{
		if(pData[uStart] == bFirst && memcmp(pData + uStart, (void *)Text.Text(), Text.Length()) == 0)
		{
			return true;
		}
	}
	return false;
}

//The kernel does not start an application that was linked with another version of a library. The images of Debug have that of Release when there is no other.
void Builder::CheckOnDemand(BuildTarget *pTarget)
{
	bool bFromDebug = this->bDebug;
	String Output = this->GetOutput(pTarget);
	if(this->bDebug && !Files::Exists(Output))
	{
		//The same place from the directory that FileSystem is in.
		Output = Files::Directory(FileSystemOf(pTarget->SourceRoot(), false)) + Output.From(Files::Directory(this->GetFileSystem(pTarget->SourceRoot())).Length());
		bFromDebug = false;
	}
	if(!Files::Exists(Output))
	{
		return;
	}
	uint uBytes;
	byte *pData = Files::ReadAll(Output, &uBytes);
	List<String> Names = pTarget->Libraries;
	Names.Add(SYSTEM_LIBRARY);
	bool bCurrent = true;
	for(uint uName = 0; uName < Names.Count(); uName++)
	{
		const Library *pLibrary = this->FindLibrary(Names[uName]);
		bCurrent = bCurrent && (!pLibrary || pLibrary->bArchive || HasText(pData, uBytes, pLibrary->Interface));
	}
	free(pData);
	if(!bCurrent)
	{
		pTarget->bDebug = bFromDebug;
		this->Old.Add(pTarget);
	}
}

//Roots: directories, with the "\" at the end.
static bool IsInOneOf(const StringSet &Roots, const String &Directory)
{
	for(uint uRoot = 0; uRoot < Roots.Count(); uRoot++)
	{
		const uint uLength = strlen(Roots.Text(uRoot));
		if(Directory.Length() >= uLength && Directory.Start(uLength).IsSameName(Roots.Text(uRoot)))
		{
			return true;
		}
	}
	return false;
}

//Cleaned: everything in their repositories is compiled again.
void Builder::Compile(const List<BuildTarget *> &Cleaned)
{
	ObjectState State;
	StringSet Roots(true);
	for(uint uTarget = 0; uTarget < Cleaned.Count(); uTarget++)
	{
		(void)Roots.Add((Cleaned[uTarget]->SourceRoot() + "\\").Text());
	}
	List<Job *> Changed;
	for(uint uJob = 0; uJob < this->CompileJobs.Count(); uJob++)
	{
		if(IsInOneOf(Roots, this->CompileJobs[uJob]->Directory) || !State.IsCurrent(this->CompileJobs[uJob]))
		{
			Changed.Add(this->CompileJobs[uJob]);
		}
	}
	if(Changed.Count())
	{
		printf("Compiling %u of %u files...\n", Changed.Count(), this->CompileJobs.Count());
	}
	for(uint uJob = 0; uJob < Changed.Count(); uJob++)
	{
		ObjectState::Remove(Changed[uJob]);
	}
	Job::RunAll(Changed, ObjectState::Save);
	Job::RunAll(this->AssembleJobs);
}

//Of the build that this makes, see FileSystemOf().
String Builder::GetFileSystem(const String &SourceDirectory)
{
	return FileSystemOf(SourceDirectory, this->bDebug);
}

String Builder::GetFileSystem(const Library *pLibrary)
{
	return this->GetFileSystem(Files::Directory(pLibrary->CommonDirectory));
}

static void DeleteFiles(const String &Directory, const char *sExtension)
{
	const List<String> Old = Files::DirectoryExists(Directory) ? Files::InDirectory(Directory) : List<String>();
	for(uint uFile = 0; uFile < Old.Count(); uFile++)
	{
		if(Files::Extension(Old[uFile]).IsSameName(sExtension))
		{
			Files::Delete(Old[uFile]);
		}
	}
}

//In all directories of Apps. What the applications come with stays.
static void DeleteApplicationsIn(const String &Directory)
{
	const List<String> Old = Files::DirectoryExists(Directory) ? Files::InTree(Directory) : List<String>();
	for(uint uFile = 0; uFile < Old.Count(); uFile++)
	{
		if(Files::Extension(Old[uFile]).IsSameName(APPLICATION_EXTENSION))
		{
			Files::Delete(Old[uFile]);
		}
	}
}

//Never leaves a stale application behind to be mistaken for a good build. Complete: all applications of their repositories. Others there do not exist any more.
void Builder::DeleteApplications(const List<BuildTarget *> &Targets, const List<BuildTarget *> &Complete)
{
	Files::MakeDirectory(this->VersionsDirectory);
	Files::MakeDirectory(this->ArchivesDirectory);
	StringSet Done(true);
	for(uint uTarget = 0; uTarget < Complete.Count(); uTarget++)
	{
		const String FileSystem = this->GetFileSystem(Complete[uTarget]->SourceRoot());
		if(Done.Add(FileSystem.Text()))
		{
			DeleteApplicationsIn(FileSystem + "\\" APPS_DIRECTORY);
			DeleteApplicationsIn(FileSystem + "\\" SERVICES_DIRECTORY);
			DeleteFiles(FileSystem + "\\" LIBRARIES_DIRECTORY, LIBRARY_EXTENSION);
		}
	}
	for(uint uTarget = 0; uTarget < Targets.Count(); uTarget++)
	{
		if(Targets[uTarget]->IsKernel())
		{
			Files::MakeDirectory(this->DriversDirectory);
			DeleteFiles(this->DriversDirectory, DRIVER_EXTENSION);
		}
		const String Output = this->GetOutput(Targets[uTarget]);
		Files::MakeDirectory(Files::Directory(Output));
		Files::Delete(Output);
	}
}

String Builder::GetOutput(const BuildTarget *pTarget)
{
	return pTarget->pProject ? pTarget->Output : pTarget->IsKernel() ? this->SystemDirectory + "\\KERNEL.BIN"
		: PlaceOf(this->GetFileSystem(pTarget->SourceRoot()), pTarget->OutputDirectory + "\\" + pTarget->Name + APPLICATION_EXTENSION);
}

//The file for the kernel, and also for the linker, when something uses the library.
String Builder::GetOutput(const Library *pLibrary)
{
	return pLibrary->bArchive ? this->ArchivesDirectory + "\\" + pLibrary->Name + ".a"
		: this->GetFileSystem(pLibrary) + "\\" LIBRARIES_DIRECTORY "\\" + pLibrary->Name + LIBRARY_EXTENSION;
}

String Builder::GetOutput(const Driver *pDriver)
{
	return this->DriversDirectory + "\\" + pDriver->Name + DRIVER_EXTENSION;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Libraries:

static SOURCEPATH NewSourcePath(const char *sPath)
{
	SOURCEPATH Source;
	Source.Path = sPath;
	return Source;
}

//Each directory in Common with sources is a library. The files in Common itself and the application library are one. Library.txt in the directory can add
//	more, see SourcesFile. One that is on demand is only added when one of the targets names it. Applications outside of TightOS can bring more
//	libraries.
void Builder::AddLibraries(const List<BuildTarget *> &Targets)
{
	Library *pSystem = new Library();
	pSystem->Name = SYSTEM_LIBRARY;
	pSystem->CommonDirectory = this->CommonDirectory;
	pSystem->Directories.Add(NewSourcePath(""));
	pSystem->Directories.Add(NewSourcePath("Application\\API"));
	pSystem->HeaderDirectories.Add("");
	pSystem->HeaderDirectories.Add("Application");
	pSystem->HeaderDirectories.Add("Application\\API");
	this->Libraries.Add(pSystem);

	for(uint uCommon = 0; uCommon < this->CommonDirectories.Count(); uCommon++)
	{
		const List<String> Directories = Files::InDirectory(this->CommonDirectories[uCommon], true);
		for(uint uDirectory = 0; uDirectory < Directories.Count(); uDirectory++)
		{
			this->AddLibrary(this->CommonDirectories[uCommon], Files::Name(Directories[uDirectory]), Targets);
		}
	}
	this->AddNeighborLibraries(Targets);
	for(uint uLibrary = 0; uLibrary < this->Libraries.Count(); uLibrary++)
	{
		this->AddLibrarySources(this->Libraries[uLibrary]);
	}
}

//A library that is used, but that none of the directories in Common has, can be in another repository next to TightOS: TightOS-Graphics has OpenGL.
//	Only what is used comes from there, not all that such a repository has.
void Builder::AddNeighborLibraries(const List<BuildTarget *> &Targets)
{
	const List<String> Neighbors = Files::InDirectory(Files::Directory(Files::Directory(this->SourceDirectory)), true);
	List<String> Used;
	for(uint uTarget = 0; uTarget < Targets.Count(); uTarget++)
	{
		Used.Add(Targets[uTarget]->Libraries);
	}
	for(uint uLibrary = 0; uLibrary < this->Libraries.Count(); uLibrary++)
	{
		Used.Add(this->Libraries[uLibrary]->NamedLibraries);
	}
	//What an added library uses comes to the end of the list.
	for(uint uName = 0; uName < Used.Count(); uName++)
	{
		const String Name = Used[uName];
		for(uint uNeighbor = 0; uNeighbor < Neighbors.Count() && !this->FindLibrary(Name); uNeighbor++)
		{
			const String Common = Neighbors[uNeighbor] + "\\Source\\Common";
			if(!Files::Name(Neighbors[uNeighbor]).Start(8).IsSameName("TightOS-") || !Files::DirectoryExists(Common + "\\" + Name))
			{
				continue;
			}
			bool bKnown = false;
			for(uint uCommon = 0; uCommon < this->CommonDirectories.Count() && !bKnown; uCommon++)
			{
				bKnown = Common.IsSameName(this->CommonDirectories[uCommon].Text());
			}
			if(!bKnown)
			{
				this->CommonDirectories.Add(Common);
			}
			this->AddLibrary(Common, Name, Targets);
			const Library *pAdded = this->FindLibrary(Name);
			if(pAdded)
			{
				Used.Add(pAdded->NamedLibraries);
			}
		}
	}
}

//Nothing if the directory has no sources.
void Builder::AddLibrary(const String &Common, const String &Name, const List<BuildTarget *> &Targets)
{
	SourcesFile *pFile = new SourcesFile(Common, Name, "Library.txt");
	bool bWanted = !pFile->bOnDemand;
	for(uint uTarget = 0; uTarget < Targets.Count() && !bWanted; uTarget++)
	{
		for(uint uName = 0; uName < Targets[uTarget]->Libraries.Count(); uName++)
		{
			bWanted = bWanted || Targets[uTarget]->Libraries[uName].IsSameName(Name.Text());
		}
	}
	if(!bWanted)
	{
		delete pFile;
		return;
	}
	this->AddCopiedDirectories(pFile->CopiedDirectories, this->GetFileSystem(Files::Directory(Common)));
	const List<String> Own = Files::InDirectory(Common + "\\" + Name);
	bool bSources = pFile->SourceDirectories.Count() != 0 || pFile->SourceFiles.Count() != 0;
	for(uint uFile = 0; uFile < Own.Count(); uFile++)
	{
		bSources = bSources || IsSource(Own[uFile]);
	}
	if(!bSources || Name.Is("Application")) //That one has what goes into each file, see Build().
	{
		delete pFile;
		return;
	}

	const Library *pOther = this->FindLibrary(Name);
	if(pOther)
	{
		FailBuild("There are two libraries with the name %s, in %s and in %s", pOther->Name.Text(), pOther->CommonDirectory.Text(), Common.Text());
	}
	Library *pLibrary = new Library();
	pLibrary->CommonDirectory = Common;
	for(const char *sChar = Name.Text(); *sChar; sChar++)
	{
		pLibrary->Name += ToUpper(*sChar);
	}
	pLibrary->Directories.Add(NewSourcePath(Name.Text()));
	pLibrary->Directories.Add(pFile->SourceDirectories);
	pLibrary->HeaderDirectories.Add(Name);
	for(uint uInclude = 0; uInclude < pFile->UserIncludeDirectories.Count(); uInclude++)
	{
		const String &Include = pFile->UserIncludeDirectories[uInclude];
		pLibrary->HeaderDirectories.Add(Include);
		const List<String> Inner = Files::InTree(Files::Combine(Common, Include), true);
		for(uint uInner = 0; uInner < Inner.Count(); uInner++)
		{
			pLibrary->HeaderDirectories.Add(Files::Relative(Common, Inner[uInner]));
		}
	}
	pLibrary->CompilerOptions = pFile->CompilerOptions;
	pLibrary->LastOptions = pFile->LastOptions;
	pLibrary->SourceFiles = pFile->SourceFiles;
	pLibrary->bArchive = pFile->bArchive;
	pLibrary->ArchivePath = pFile->ArchivePath;
	pLibrary->bSeparate = pFile->bSeparate;
	pLibrary->bConstructors = pFile->bConstructors;
	pLibrary->NamedLibraries = pFile->UsedLibraries;
	pLibrary->UserOptions = pFile->UserOptions;
	pLibrary->UserDirectories = pFile->UserSourceDirectories;
	pLibrary->ExcludedFiles = new StringSet(true);
	for(uint uFile = 0; uFile < pFile->ExcludedFiles.Count(); uFile++)
	{
		pLibrary->ExcludedFiles->Add(pFile->ExcludedFiles.Text(uFile));
	}
	this->Libraries.Add(pLibrary);
	delete pFile;
}

//Once all libraries are known: the options can come from another one. An archive has its own options for how it is optimized, and both builds use the same.
void Builder::AddLibrarySources(Library *pLibrary)
{
	const String &AllObjects = pLibrary->bArchive ? this->SharedDirectory : this->ObjectsDirectory;
	const String How = pLibrary->bArchive ? String() : this->SystemOptions;
	COMPILEROPTIONS Options;
	Options.All = pLibrary->CompilerOptions;
	Options.Add(this->GetCLibraryOptions(pLibrary->NamedLibraries, pLibrary->bSeparate));
	Options.Add(pLibrary->LastOptions);
	const String &Common = pLibrary->CommonDirectory;
	Options.All += Common.Is(this->CommonDirectory.Text()) ? String() : this->GetNeighborOption();
	Options.All += How;
	//Headers that are made include others from Source, and zlib.h is used without the headers of a system, like its .c files are.
	pLibrary->ProbeOptions = Options.All + Options.Cpp + this->GetMadeOptions() + " -DZ_SOLO";
	for(uint uDirectory = 0; uDirectory < pLibrary->Directories.Count(); uDirectory++)
	{
		const SOURCEPATH &Directory = pLibrary->Directories[uDirectory];
		pLibrary->Objects.Add(this->AddSources(this->ApplicationTools, Common, Directory.Path, this->GetCommonObjects(AllObjects, "Common", Directory.Path),
			Options, Directory.Options, pLibrary->ExcludedFiles));
	}
	for(uint uFile = 0; uFile < pLibrary->SourceFiles.Count(); uFile++)
	{
		const SOURCEPATH &File = pLibrary->SourceFiles[uFile];
		pLibrary->Objects.Add(this->AddSource(this->ApplicationTools, Common, File.Path,
			this->GetCommonObjects(AllObjects, "Common", Files::Directory(File.Path)), Options, File.Options));
	}
	//An archive is a part of what links it, which has its own.
	if(!pLibrary->bArchive)
	{
		bool bVersioned = false;
		for(uint uDirectory = 0; uDirectory < pLibrary->Directories.Count(); uDirectory++)
		{
			bVersioned = bVersioned || this->Versioned.Has(Files::Combine(Common, pLibrary->Directories[uDirectory].Path).Text());
		}
		if(!bVersioned)
		{
			this->RequireVersion(Files::Combine(Common, pLibrary->Name), pLibrary->Name.Text());
		}
	}
	pLibrary->Objects.Sort(CompareFileNames);
	COMPILEROPTIONS UserOptions = pLibrary->UserOptions;
	UserOptions.All += How;
	for(uint uDirectory = 0; uDirectory < pLibrary->UserDirectories.Count(); uDirectory++)
	{
		const SOURCEPATH &Directory = pLibrary->UserDirectories[uDirectory];
		pLibrary->UserObjects.Add(this->AddSources(this->ApplicationTools, Common, Directory.Path, this->GetCommonObjects(AllObjects, "Common", Directory.Path),
			UserOptions, Directory.Options));
	}
	pLibrary->UserObjects.Sort(CompareFileNames);
}

//Where code from others finds the headers of the C library: those of the separate one that it names, otherwise CRuntime. bCLibrary: it is one itself, and
//	only uses its own headers.
COMPILEROPTIONS Builder::GetCLibraryOptions(const List<String> &Names, bool bCLibrary)
{
	COMPILEROPTIONS Options;
	const List<Library *> Separate = this->FindSeparate(Names);
	for(uint uLibrary = 0; uLibrary < Separate.Count(); uLibrary++)
	{
		Options.Add(Separate[uLibrary]->UserOptions);
	}
	if(!bCLibrary && Options.All.IsEmpty())
	{
		Options.Cpp = String();
		Options.All = String(" -I") + Quoted(this->CommonDirectory + "\\CRuntime");
	}
	return Options;
}

Library *Builder::FindLibrary(const String &Name)
{
	for(uint uLibrary = 0; uLibrary < this->Libraries.Count(); uLibrary++)
	{
		if(this->Libraries[uLibrary]->Name.IsSameName(Name.Text()))
		{
			return this->Libraries[uLibrary];
		}
	}
	return NULL;
}

List<Library *> Builder::FindSeparate(const List<String> &Names)
{
	List<Library *> Found;
	for(uint uName = 0; uName < Names.Count(); uName++)
	{
		Library *pLibrary = this->FindLibrary(Names[uName]);
		if(pLibrary && pLibrary->bSeparate)
		{
			Found.Add(pLibrary);
		}
	}
	return Found;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Applications and the kernel:

//Finds all sources of a target. The objects with the start come first. The others are by name, so that the same files always give exactly the same
//	application.
void Builder::AddTarget(BuildTarget *pTarget)
{
	//A project can have more configurations than the two of TightOS. An application without one is from others, and the same in both.
	const String Configuration = pTarget->pProject ? pTarget->pProject->Configuration().Name : String();
	const bool bOther = !Configuration.IsEmpty() && !Configuration.IsSameName("Release") && !Configuration.IsSameName("Debug");
	const String &AllObjects = (pTarget->pProject || pTarget->IsKernel()) ? this->ObjectsDirectory : this->SharedDirectory;
	const String Directory = AllObjects + "\\" + (bOther ? Configuration + "\\" : String()) + pTarget->Name;
	Files::MakeDirectory(Directory);
	if(pTarget->bRebuild)
	{
		DeleteFiles(Directory, ".o");
	}
	if(pTarget->pProject)
	{
		this->AddProject(pTarget, Directory);
	}
	else if(pTarget->IsKernel())
	{
		this->AddKernel(pTarget, Directory);
	}
	else{
		this->AddApplication(pTarget, Directory);
	}
}

void Builder::AddKernel(BuildTarget *pTarget, const String &ObjectDirectory)
{
	for(uint uAssembly = 0; uAssembly < COUNT(KernelAssemblies); uAssembly++)
	{
		String Output = ObjectDirectory + "\\";
		for(const char *sChar = KernelAssemblies[uAssembly]; *sChar; sChar++)
		{
			Output += ToLower(*sChar);
		}
		Output += ".obj";
		this->AddAssembly(this->KernelTools, Output, pTarget->SourceDirectory() + "\\Core\\" + KernelAssemblies[uAssembly] + ".asm");
		pTarget->Objects.Add(Output);
	}
	COMPILEROPTIONS Options = this->GetSystemOptions();
	Options.All += String(" -I") + Quoted(this->CommonDirectory + "\\" UACPI_INCLUDES);
	List<String> Objects;
	for(uint uDirectory = 0; uDirectory < COUNT(KernelDirectories); uDirectory++)
	{
		Objects.Add(this->AddSources(this->KernelTools, pTarget->SourceDirectory(), KernelDirectories[uDirectory], ObjectDirectory, Options));
	}
	for(uint uLibrary = 0; uLibrary < COUNT(KernelLibraries); uLibrary++)
	{
		const String Name(KernelLibraries[uLibrary]);
		Objects.Add(this->AddSources(this->KernelTools, this->CommonDirectory, Name, this->GetCommonObjects(this->ObjectsDirectory, "KernelCommon", Name), Options));
	}
	Objects.Sort(CompareFileNames);
	pTarget->Objects.Add(Objects);
	this->AddDrivers();
}

//Each directory in Source\Drivers is a driver, except Common, which has what several of them use. Driver.txt in the directory can add more sources, see
//	SourcesFile. They are always built together with the kernel.
void Builder::AddDrivers(void)
{
	const List<String> Directories = Files::InDirectory(this->DriverSourcesDirectory, true);
	for(uint uDirectory = 0; uDirectory < Directories.Count(); uDirectory++)
	{
		const String Name = Files::Name(Directories[uDirectory]);
		if(!Name.IsSameName("Common"))
		{
			this->AddDriver(Name);
		}
	}
}

void Builder::AddDriver(const String &Name)
{
	const String ObjectDirectory = this->ObjectsDirectory + "\\Drivers\\" + Name;
	Files::MakeDirectory(ObjectDirectory);
	SourcesFile *pFile = new SourcesFile(this->DriverSourcesDirectory, Name, "Driver.txt");
	COMPILEROPTIONS Options;
	Options.All = pFile->CompilerOptions;
	Options.Add(pFile->LastOptions);
	Options.All += this->SystemOptions;

	Driver *pDriver = new Driver();
	pDriver->Name = Name;
	pDriver->Objects = this->AddSources(this->DriverTools, this->DriverSourcesDirectory, Name, ObjectDirectory, Options, String(), &pFile->ExcludedFiles);
	for(uint uDirectory = 0; uDirectory < pFile->SourceDirectories.Count(); uDirectory++)
	{
		const SOURCEPATH &Directory = pFile->SourceDirectories[uDirectory];
		pDriver->Objects.Add(this->AddSources(this->DriverTools, this->DriverSourcesDirectory, Directory.Path, ObjectDirectory, Options, Directory.Options,
			&pFile->ExcludedFiles));
	}
	for(uint uFile = 0; uFile < pFile->SourceFiles.Count(); uFile++)
	{
		const SOURCEPATH &File = pFile->SourceFiles[uFile];
		pDriver->Objects.Add(this->AddSource(this->DriverTools, this->DriverSourcesDirectory, File.Path, ObjectDirectory, Options, File.Options));
	}
	this->RequireVersion(this->DriverSourcesDirectory + "\\" + Name, Name.Text());
	pDriver->Objects.Sort(CompareFileNames);
	this->Drivers.Add(pDriver);
	delete pFile;
}

void Builder::AddApplication(BuildTarget *pTarget, const String &ObjectDirectory)
{
	pTarget->Objects.Add(this->StartObject);
	pTarget->Objects.Add(this->GetUserObjects(pTarget));

	//From the directory above, like Apps, so that errors say which application they are in.
	const String Apps = Files::Directory(pTarget->Directory);
	SourcesFile *pFile = GetSourcesFile(pTarget);
	this->AddCopiedDirectories(pFile->CopiedDirectories, this->GetFileSystem(pTarget->SourceRoot()));
	COMPILEROPTIONS Options;
	Options.All = pFile->CompilerOptions;
	Options.Add(this->GetCLibraryOptions(pTarget->Libraries, false));
	Options.Add(pFile->LastOptions);
	Options.All += this->GetSourceOptions(pTarget->SourceRoot());

	List<String> Objects;
	if(Files::DirectoryExists(pTarget->SourceDirectory()))
	{
		Objects.Add(this->AddSources(this->ApplicationTools, Apps, Files::Relative(Apps, pTarget->SourceDirectory()), ObjectDirectory, Options));
	}
	for(uint uDirectory = 0; uDirectory < pFile->SourceDirectories.Count(); uDirectory++)
	{
		const SOURCEPATH &Directory = pFile->SourceDirectories[uDirectory];
		Objects.Add(this->AddSources(this->ApplicationTools, Apps, Directory.Path, ObjectDirectory, Options, Directory.Options, &pFile->ExcludedFiles));
	}
	for(uint uFile = 0; uFile < pFile->SourceFiles.Count(); uFile++)
	{
		const SOURCEPATH &File = pFile->SourceFiles[uFile];
		Objects.Add(this->AddSource(this->ApplicationTools, Apps, File.Path, ObjectDirectory, Options, File.Options));
	}
	this->RequireVersion(pTarget->SourceDirectory(), pTarget->Name.Text());
	Objects.Sort(CompareFileNames);
	pTarget->Objects.Add(Objects);
	delete pFile;
}

//The files are those in the directory of the project. What is made from its forms and resources is there too, once it was made.
void Builder::AddProject(BuildTarget *pTarget, const String &ObjectDirectory)
{
	Project *pProject = pTarget->pProject;
	const ProjectConfiguration &How = pProject->Configuration();
	pTarget->Objects.Add(this->StartObject);
	pTarget->Objects.Add(this->GetUserObjects(pTarget));

	COMPILEROPTIONS Options = this->GetCLibraryOptions(pTarget->Libraries, false);
	Options.All += this->GetSourceOptions(pTarget->SourceRoot());
	Options.All += (How.eOptimize == OPTIMIZE_SPEED) ? " -O2" : (How.eOptimize == OPTIMIZE_SIZE) ? " -Os" : "";
	Options.All += (How.eOptimize == OPTIMIZE_NONE) ? "" : " -fno-omit-frame-pointer";	//See SYS_THREAD_TRACE.
	Options.All += pProject->bWarnings ? " -Wall" : "";
	Options.All += How.bDebug ? " -g" : "";
	const List<String> Defines = pProject->AllDefines();
	for(uint uDefine = 0; uDefine < Defines.Count(); uDefine++)
	{
		Options.All += String(" -D") + Quoted(Defines[uDefine]);
	}
	for(uint uHeaders = 0; uHeaders < pProject->Headers.Count(); uHeaders++)
	{
		Options.All += String(" -I") + Quoted(pProject->FullPath(pProject->Headers[uHeaders]));
	}
	const String More = pProject->AllCompilerOptions();
	Options.All += More.IsEmpty() ? More : String(" ") + More;
	Options.Cpp += pProject->Standard.Is("gnu++98") ? String() : String(" -std=") + pProject->Standard;
	//Again after the options of the libraries, such as -fexceptions of LibStdCxx: what the project says wins.
	Options.Cpp += More.IsEmpty() ? More : String(" ") + More;

	(void)pProject->ReadFiles();
	StringSet Made(true);
	const List<String> Before = pProject->Files();
	for(uint uFile = 0; uFile < Before.Count(); uFile++)
	{
		const String Directory = Files::Directory(pProject->FullPath(Before[uFile]));
		if((FormFile::IsFormFile(Before[uFile]) || ResourceFile::IsResourceFile(Before[uFile])) && !Made.Has(Directory.Text()))
		{
			(void)this->MakeCode(Directory, pProject->ResourcesPath(Before[uFile]));
			(void)Made.Add(Directory.Text());
		}
	}
	(void)pProject->ReadFiles();

	//From the directory above, like Apps, so that errors say which application they are in.
	const String Apps = Files::Directory(pTarget->Directory);
	COMPILEROPTIONS MadeOptions = Options;
	MadeOptions.All += this->GetMadeOptions();
	List<String> Objects;
	const List<String> &Paths = pProject->Files();
	for(uint uFile = 0; uFile < Paths.Count(); uFile++)
	{
		if(IsSource(Paths[uFile]) && !pProject->IsExcluded(Paths[uFile]))
		{
			const String Path = pProject->FullPath(Paths[uFile]);
			Objects.Add(this->AddSource(this->ApplicationTools, Apps, Files::Relative(Apps, Path), ObjectDirectory,
				Made.Has(Files::Directory(Path).Text()) ? MadeOptions : Options, String()));
		}
	}
	if(!pTarget->IsKernel())
	{
		bool bVersioned = false;
		for(uint uFile = 0; uFile < Paths.Count(); uFile++)
		{
			bVersioned = bVersioned || (ResourceFile::IsResourceFile(Paths[uFile])
				&& this->Versioned.Has(Files::Directory(pProject->FullPath(Paths[uFile])).Text()));
		}
		if(!bVersioned)
		{
			this->RequireVersion(pTarget->SourceDirectory(), pTarget->Name.Text());
		}
	}
	Objects.Sort(CompareFileNames);
	pTarget->Objects.Add(Objects);
}

//What its libraries add to it, like the start of a C application.
List<String> Builder::GetUserObjects(const BuildTarget *pTarget)
{
	List<String> Objects;
	for(uint uName = 0; uName < pTarget->Libraries.Count(); uName++)
	{
		const Library *pLibrary = this->FindLibrary(pTarget->Libraries[uName]);
		if(pLibrary)
		{
			Objects.Add(pLibrary->UserObjects);
		}
	}
	return Objects;
}

//NASM writes the path of the source into the object as it gets it, so it only gets the name: the files are the same wherever the source is.
void Builder::AddAssembly(const Toolchain &Tools, const String &Output, const String &Source)
{
	Job *pJob = new Job();
	pJob->Name = Source;
	pJob->Executable = Tools.Assembler;
	pJob->Arguments = Tools.AssemblerOptions + " -o " + Quoted(Output) + " " + Quoted(Files::Name(Source));
	pJob->Directory = Files::Directory(Source);
	pJob->Output = Output;
	this->AssembleJobs.Add(pJob);
}

//A directory in Common of TightOS, or Common itself without a name. The kernel has objects of its own, which do not use the registers of the FPU and SSE.
List<String> Builder::AddCommon(const Toolchain &Tools, const char *sObjectDirectory, const String &Name)
{
	return this->AddSources(Tools, this->CommonDirectory, Name, this->GetCommonObjects(this->ObjectsDirectory, sObjectDirectory, Name), this->GetSystemOptions());
}

COMPILEROPTIONS Builder::GetSystemOptions(void)
{
	COMPILEROPTIONS Options;
	Options.All = this->SystemOptions;
	return Options;
}

//Objects: those of this build, or of both.
String Builder::GetCommonObjects(const String &Objects, const char *sObjectDirectory, const String &Name)
{
	const String Directory = Files::Combine(Objects + "\\" + sObjectDirectory, Name);
	Files::MakeDirectory(Directory);
	return Directory;
}

static void FailCode(const String &Path, uint uLine, const String &Why)
{
	FailBuild("%s:%u: error: %s", Path.Text(), uLine ? uLine : 1, Why.Text());
}

//Makes the sources of Resources.yaml and of all forms in a directory, next to them. False if there are none. Shared: the Resources.yaml for the
//	forms when the directory has none, as in a project whose forms are in a directory of their own.
bool Builder::MakeCode(const String &Directory, const String &Shared)
{
	CODEOPTIONS Options;
	Options.bSystem = true;
	Options.bLibrary = Files::Name(Files::Directory(Directory)).IsSameName("Common"); //Of TightOS, or of applications outside of it.
	String Why;
	uint uLine = 0;
	bool bAny = false;
	const String Resources = Directory + "\\" RESOURCES_FILE;
	const bool bResources = Files::Exists(Resources);
	if(bResources)
	{
		ResourceFile File;
		if(!File.Load(Resources, &Why, &uLine) || !File.Generate(Options, &Why, &uLine))
		{
			FailCode(Resources, uLine, Why);
		}
		if(File.HasVersion())
		{
			(void)this->Versioned.Add(Directory.Text());
		}
		bAny = true;
	}
	const List<String> Paths = Files::InDirectory(Directory);
	for(uint uPath = 0; uPath < Paths.Count(); uPath++)
	{
		if(FormFile::IsFormFile(Paths[uPath]))
		{
			FormFile Form;
			if(!Form.Load(Paths[uPath], &Why, &uLine) || !Form.Generate(bResources ? Resources : Shared, Options, &Why, &uLine))
			{
				FailCode(Paths[uPath], uLine, Why);
			}
			bAny = true;
		}
	}
	return bAny;
}

//Every application, shared library and driver says which version it is.
void Builder::RequireVersion(const String &Directory, const char *sName)
{
	if(!this->Versioned.Has(Directory.Text()))
	{
		FailBuild("%s has no version: add \"version\" to %s\\" RESOURCES_FILE ", see Documentation\\Guide\\Resources.md.", sName, Directory.Text());
	}
}

//What is made needs these: libraries do not have the first one otherwise. Only for directories with something that is made, because every other
//	command stays the same without them.
String Builder::GetMadeOptions(void)
{
	return String(" -I") + Quoted(this->SourceDirectory);
}

//Adds the sources in a directory, and returns their objects. Base: where the compiler runs, __FILE__ and errors have the path from there. LastOptions:
//	after all others. pExcluded: files that are not compiled, from Base.
List<String> Builder::AddSources(const Toolchain &Tools, const String &Base, const String &Name, const String &ObjectDirectory,
	const COMPILEROPTIONS &Options, const String &LastOptions, const StringSet *pExcluded)
{
	List<String> Objects;
	COMPILEROPTIONS AllOptions = Options;
	AllOptions.All += this->MakeCode(Files::Combine(Base, Name)) ? this->GetMadeOptions() : String();
	const List<String> Paths = Files::InDirectory(Files::Combine(Base, Name));
	for(uint uPath = 0; uPath < Paths.Count(); uPath++)
	{
		if(IsSource(Paths[uPath]))
		{
			const String Source = Files::Relative(Base, Paths[uPath]);
			if(!pExcluded || !pExcluded->Has(Source.Text()))
			{
				Objects.Add(this->AddSource(Tools, Base, Source, ObjectDirectory, AllOptions, LastOptions));
			}
		}
	}
	return Objects;
}

//Adds one file, and returns its object. See AddSources().
String Builder::AddSource(const Toolchain &Tools, const String &Base, const String &Source, const String &ObjectDirectory, const COMPILEROPTIONS &Options,
	const String &LastOptions)
{
	const bool bC = Files::Extension(Source).Is(".c");
	const String Output = ObjectDirectory + "\\" + Files::WithoutExtension(Files::Name(Source)) + ".o";
	Job *pJob = new Job();
	pJob->Name = Source;
	if(Files::Extension(Source).IsSameName(".asm")) //Only a source line can name one.
	{
		pJob->Executable = Tools.Assembler;
		pJob->Arguments = Tools.AssemblerOptions + Options.Asm + LastOptions + " -MD " + Quoted(ObjectState::ListPath(Output)) + " -o " + Quoted(Output)
			+ " " + Quoted(Source);
	}
	else{
		pJob->Executable = bC ? Tools.CCompiler : Tools.Compiler;
		pJob->Arguments = String("-c ") + Quoted(Source) + " " + (bC ? Tools.CCompilerOptions : Tools.CompilerOptions) + Options.All
			+ (bC ? String() : Options.Cpp) + LastOptions + " -MMD -MF " + Quoted(ObjectState::ListPath(Output)) + " -o " + Quoted(Output);
	}
	pJob->Directory = Base;
	pJob->Output = Output;

	const uint *puIndex = this->CompileOutputs.Find(Output.Text());
	if(!puIndex)
	{
		this->CompileOutputs.Add(Output.Text(), this->CompileJobs.Count());
		this->CompileJobs.Add(pJob);
		return Output;
	}
	const Job *pOther = this->CompileJobs[*puIndex];
	if(!pOther->Name.Is(Source.Text()) || !pOther->Directory.IsSameName(Base.Text()))
	{
		FailBuild("Two files make the same object: %s and %s", Files::Combine(pOther->Directory, pOther->Name).Text(), Files::Combine(Base, Source).Text());
	}
	delete this->CompileJobs[*puIndex];
	this->CompileJobs[*puIndex] = pJob;
	return Output;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Linking:

//Links the libraries, first those that others use.
void Builder::LinkLibraries(void)
{
	this->FindUsedLibraries();
	for(uint uLinked = 0; uLinked < this->Libraries.Count(); )
	{
		List<Library *> Ready;
		String Rest;
		for(uint uLibrary = 0; uLibrary < this->Libraries.Count(); uLibrary++)
		{
			Library *pLibrary = this->Libraries[uLibrary];
			if(pLibrary->bLinked)
			{
				continue;
			}
			bool bReady = true;
			Rest += Rest.IsEmpty() ? "" : ", ";
			Rest += pLibrary->Name + " (";
			for(uint uUsed = 0; uUsed < pLibrary->Libraries.Count(); uUsed++)
			{
				bReady = bReady && pLibrary->Libraries[uUsed]->bLinked;
				Rest += uUsed ? ", " : "";
				Rest += pLibrary->Libraries[uUsed]->Name;
			}
			Rest += ")";
			if(bReady)
			{
				Ready.Add(pLibrary);
			}
		}
		if(!Ready.Count())
		{
			FailBuild("These libraries use each other: %s", Rest.Text());
		}
		this->LinkReady(Ready);
		uLinked += Ready.Count();
	}
}

void Builder::LinkReady(const List<Library *> &Ready)
{
	List<Job *> Jobs;
	for(uint uLibrary = 0; uLibrary < Ready.Count(); uLibrary++)
	{
		if(!Ready[uLibrary]->bArchive)
		{
			Ready[uLibrary]->Interface = this->GetInterface(Ready[uLibrary]);
			Jobs.Add(this->GetLinkJob(Ready[uLibrary]));
		}
		else if(!this->IsArchiveCurrent(Ready[uLibrary]))
		{
			Jobs.Add(this->GetArchiveJob(Ready[uLibrary]));
		}
	}
	Job::RunAll(Jobs);
	for(uint uLibrary = 0; uLibrary < Ready.Count(); uLibrary++)
	{
		if(!Ready[uLibrary]->bArchive && !Ready[uLibrary]->bConstructors)
		{
			this->CheckConstructors(Ready[uLibrary]->Name, this->GetOutput(Ready[uLibrary]));
		}
		Ready[uLibrary]->bLinked = true;
	}
}

//The libraries of TightOS keep what applications are built against, see AbiGuard.h. Debug has the same interface. TIGHTOS_ABI_CHECK of Version.h
//	turns the check off.
void Builder::CheckInterfaces(void)
{
	if(!this->GetAbiNumber("TIGHTOS_ABI_CHECK"))
	{
		return;
	}
	List<ABILIBRARY> Checked;
	for(uint uLibrary = 0; uLibrary < this->Libraries.Count(); uLibrary++)
	{
		const Library *pLibrary = this->Libraries[uLibrary];
		if(!pLibrary->bArchive && pLibrary->CommonDirectory.Is(this->CommonDirectory.Text()))
		{
			ABILIBRARY Item;
			Item.pLibrary = pLibrary;
			Item.Output = this->GetOutput(pLibrary);
			Checked.Add(Item);
		}
	}
	CheckAbi(this->CommonDirectory, this->ObjectsDirectory, this->ApplicationTools, Checked, this->GetAbiNumber("TIGHTOS_ABI_MAJOR"),
		this->GetAbiNumber("TIGHTOS_ABI_MINOR"));
}

//The names that each library has, and that it needs. NULL when nothing looks at them.
typedef struct _tag_Library_Symbols {
	const Library *pLibrary;
	StringSet *pDefined;
	StringSet *pNeeded;
} LIBRARYSYMBOLS;

void Builder::ReadSymbols(void *pContext, uint uIndex)
{
	LIBRARYSYMBOLS *pSymbols = &((LIBRARYSYMBOLS *)pContext)[uIndex];
	for(uint uObject = 0; pSymbols->pDefined && uObject < pSymbols->pLibrary->Objects.Count(); uObject++)
	{
		ElfFile File(pSymbols->pLibrary->Objects[uObject]);
		File.GetSymbols(true, pSymbols->pDefined);
		File.GetSymbols(false, pSymbols->pNeeded);
	}
}

//A library uses another one when its objects need something that only the other one has. What an archive needs is found when something is linked with it.
void Builder::FindUsedLibraries(void)
{
	const uint uCount = this->Libraries.Count();
	LIBRARYSYMBOLS *pSymbols = new LIBRARYSYMBOLS[uCount];
	for(uint uLibrary = 0; uLibrary < uCount; uLibrary++)
	{
		Library *pLibrary = this->Libraries[uLibrary];
		bool bNeeded = !pLibrary->bArchive;
		for(uint uOther = 0; uOther < uCount && !bNeeded; uOther++)
		{
			const List<Library *> Named = this->FindSeparate(this->Libraries[uOther]->NamedLibraries);
			for(uint uNamed = 0; uNamed < Named.Count(); uNamed++)
			{
				bNeeded = bNeeded || (Named[uNamed] == pLibrary && !this->Libraries[uOther]->bArchive);
			}
		}
		pSymbols[uLibrary].pLibrary = pLibrary;
		pSymbols[uLibrary].pDefined = bNeeded ? new StringSet() : NULL;
		pSymbols[uLibrary].pNeeded = bNeeded ? new StringSet() : NULL;
	}
	RunParallel(uCount, ReadSymbols, pSymbols);

	for(uint uLibrary = 0; uLibrary < uCount; uLibrary++)
	{
		Library *pLibrary = this->Libraries[uLibrary];
		if(pLibrary->bArchive)
		{
			continue;
		}
		pLibrary->Libraries = this->FindSeparate(pLibrary->NamedLibraries);
		const uint uNamed = pLibrary->Libraries.Count();
		bool *pbUsed = (bool *)calloc(uCount, sizeof(bool));
		if(!pbUsed)
		{
			FailBuild("There is not enough memory.");
		}
		for(uint uSymbol = 0; uSymbol < pSymbols[uLibrary].pNeeded->Count(); uSymbol++)
		{
			const char *sSymbol = pSymbols[uLibrary].pNeeded->Text(uSymbol);
			bool bFound = pSymbols[uLibrary].pDefined->Has(sSymbol);
			for(uint uOther = 0; uOther < uCount && !bFound; uOther++)
			{
				for(uint uUsed = 0; uUsed < uNamed && !bFound; uUsed++)
				{
					bFound = pLibrary->Libraries[uUsed] == this->Libraries[uOther] && pSymbols[uOther].pDefined->Has(sSymbol);
				}
			}
			for(uint uOther = 0; uOther < uCount && !bFound; uOther++)
			{
				if(!this->Libraries[uOther]->bSeparate && !this->Libraries[uOther]->bArchive && pSymbols[uOther].pDefined->Has(sSymbol))
				{
					pbUsed[uOther] = true;
				}
			}
		}
		for(uint uOther = 0; uOther < uCount; uOther++)
		{
			if(pbUsed[uOther])
			{
				pLibrary->Libraries.Add(this->Libraries[uOther]);
			}
		}
		free(pbUsed);
	}
	for(uint uLibrary = 0; uLibrary < uCount; uLibrary++)
	{
		delete pSymbols[uLibrary].pDefined;
		delete pSymbols[uLibrary].pNeeded;
	}
	delete[] pSymbols;
}

//A number for the headers in some directories, and for the interfaces of some libraries.
static String HashHeaders(const List<String> &Directories, const List<Library *> &Libraries)
{
	List<String> Headers;
	for(uint uDirectory = 0; uDirectory < Directories.Count(); uDirectory++)
	{
		const List<String> Paths = Files::InDirectory(Directories[uDirectory]);
		for(uint uPath = 0; uPath < Paths.Count(); uPath++)
		{
			if(Files::Extension(Paths[uPath]).IsSameName(".h"))
			{
				Headers.Add(Paths[uPath]);
			}
		}
	}
	Headers.Sort(ComparePaths);

	Sha256 Hash;
	for(uint uHeader = 0; uHeader < Headers.Count(); uHeader++)
	{
		uint uBytes;
		byte *pData = Files::ReadAll(Headers[uHeader], &uBytes);
		Hash.Add(pData, uBytes);
		free(pData);
	}
	for(uint uUsed = 0; uUsed < Libraries.Count(); uUsed++)
	{
		const String &Interface = Libraries[uUsed]->Interface;
		Hash.Add(Interface.Text(), Interface.Length());
	}
	byte Result[SHA256_SIZE];
	Hash.Finish(Result);
	String Text;
	for(uint uByte = 0; uByte < 8; uByte++)
	{
		char sByte[8];
		snprintf(sByte, sizeof(sByte), "%02X", Result[uByte]);
		Text += sByte;
	}
	return Text;
}

//A number of Version.h, from the file: this program can be older than the sources that it builds.
uint Builder::GetAbiNumber(const char *sName)
{
	const String Path = this->CommonDirectory + "\\Version.h";
	const String Text = Files::ReadText(Path);
	const String Define = String("#define ") + sName;
	const int iFound = InStr(Define.Text(), Text.Text());
	if(iFound < 0)
	{
		FailBuild("%s has no %s.", Path.Text(), sName);
	}
	const char *sFound = Text.Text() + iFound + Define.Length();
	while(*sFound == ' ' || *sFound == '\t')
	{
		sFound++;
	}
	uint uNumber = 0;
	while(*sFound >= '0' && *sFound <= '9')
	{
		uNumber = uNumber * 10 + (*sFound++ - '0');
	}
	return uNumber;
}

//See Library.Interface. The libraries of TightOS are the same for all applications of one Major version, so they are named after that. Those of another
//	repository belong to its applications, and come with them: their name changes with every change in a header.
String Builder::GetInterface(const Library *pLibrary)
{
	if(pLibrary->CommonDirectory.Is(this->CommonDirectory.Text()))
	{
		char sMajor[16];
		snprintf(sMajor, sizeof(sMajor), "_%u", this->GetAbiNumber("TIGHTOS_ABI_MAJOR"));
		return pLibrary->Name + sMajor;
	}
	List<String> Directories;
	for(uint uDirectory = 0; uDirectory < pLibrary->HeaderDirectories.Count(); uDirectory++)
	{
		Directories.Add(Files::Combine(pLibrary->CommonDirectory, pLibrary->HeaderDirectories[uDirectory]));
	}
	return pLibrary->Name + "_" + HashHeaders(Directories, pLibrary->Libraries);
}

//Changes with every change in a header of the kernel. A driver knows its structures from them, so the kernel only loads one with the same interface.
String Builder::GetInterface(const BuildTarget *pKernel)
{
	List<String> Directories;
	for(uint uDirectory = 0; uDirectory < COUNT(KernelDirectories); uDirectory++)
	{
		Directories.Add(pKernel->SourceDirectory() + "\\" + KernelDirectories[uDirectory]);
	}
	Directories.Add(this->CommonDirectory);
	return String("KERNEL_") + HashHeaders(Directories, List<Library *>());
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static int CompareSymbols(const String &First, const String &Second)
{
	return strcmp(First.Text(), Second.Text());
}

//Gives the kernel a table with the names and addresses of all its functions and variables, where it finds what a driver uses. It is a file for the
//	assembler, because only the linker knows the addresses.
void Builder::AddSymbols(BuildTarget *pKernel)
{
	StringSet Symbols;
	for(uint uObject = 0; uObject < pKernel->Objects.Count(); uObject++)
	{
		if(Files::Extension(pKernel->Objects[uObject]).Is(".o"))
		{
			ElfFile(pKernel->Objects[uObject]).GetSymbols(true, &Symbols);
		}
	}
	for(uint uDriver = 0; uDriver < this->Drivers.Count(); uDriver++)
	{
		this->CheckSymbols(this->Drivers[uDriver], Symbols);
	}
	List<String> Sorted;
	for(uint uSymbol = 0; uSymbol < Symbols.Count(); uSymbol++)
	{
		Sorted.Add(Symbols.Text(uSymbol));
	}
	Sorted.Sort(CompareSymbols);

	const String Interface = this->GetInterface(pKernel);
	const String Source = this->ObjectsDirectory + "\\" + pKernel->Name + "\\Symbols.asm";
	const String Output = this->ObjectsDirectory + "\\" + pKernel->Name + "\\symbols.obj";
	char sNumber[16];
	String Text("bits 64\nsection .rodata\nglobal gKernelSymbols, gKernelSymbolCount, gKernelInterface\nalign 8\ngKernelSymbols:\n");
	for(uint uSymbol = 0; uSymbol < Sorted.Count(); uSymbol++)
	{
		snprintf(sNumber, sizeof(sNumber), "%u", uSymbol);
		Text += String("extern $") + Sorted[uSymbol] + "\ndq N" + sNumber + ", $" + Sorted[uSymbol] + "\n";
	}
	snprintf(sNumber, sizeof(sNumber), "%u", Sorted.Count());
	Text += String("gKernelSymbolCount: dd ") + sNumber + "\ngKernelInterface: db '" + Interface + "', 0\n";
	for(uint uSymbol = 0; uSymbol < Sorted.Count(); uSymbol++)
	{
		snprintf(sNumber, sizeof(sNumber), "%u", uSymbol);
		Text += String("N") + sNumber + ": db '" + Sorted[uSymbol] + "', 0\n";
	}
	Files::WriteText(Source, Text);
	this->AssembleJobs.Clear();
	this->AddAssembly(this->KernelTools, Output, Source);
	Job::RunAll(this->AssembleJobs);
	pKernel->Objects.Add(Output);

	//Only StartDriver() can be seen from outside. The version is in a script, see GetLinkJob(Library).
	Files::WriteText(this->DriverVersion(), Interface + " { global: StartDriver; local: *; };\r\n");
}

String Builder::DriverVersion(void)
{
	return this->ObjectsDirectory + "\\Drivers\\Drivers.ver";
}

//The linker does not know the kernel, so it can not say that something is missing.
void Builder::CheckSymbols(const Driver *pDriver, const StringSet &KernelSymbols)
{
	StringSet Defined, Needed;
	for(uint uObject = 0; uObject < pDriver->Objects.Count(); uObject++)
	{
		ElfFile File(pDriver->Objects[uObject]);
		File.GetSymbols(true, &Defined);
		File.GetSymbols(false, &Needed);
	}
	String Missing;
	for(uint uSymbol = 0; uSymbol < Needed.Count(); uSymbol++)
	{
		const char *sSymbol = Needed.Text(uSymbol);
		if(!Defined.Has(sSymbol) && !KernelSymbols.Has(sSymbol) && strcmp(sSymbol, LINKER_TABLE) != 0)
		{
			Missing += Missing.IsEmpty() ? "" : ", ";
			Missing += sSymbol;
		}
	}
	if(!Missing.IsEmpty())
	{
		FailBuild("The driver %s uses something that the kernel does not have: %s", pDriver->Name.Text(), Missing.Text());
	}
	if(!Defined.Has("StartDriver"))
	{
		FailBuild("The driver %s has no StartDriver().", pDriver->Name.Text());
	}
}

//What it uses of the kernel stays open, see AddSymbols().
Job *Builder::GetLinkJob(const Driver *pDriver)
{
	const String Output = this->GetOutput(pDriver);
	return this->GetLinkJob(pDriver->Name, Output, this->LinkerScript, String("-shared -Bsymbolic -Ttext-segment=0 -soname ") + Files::Name(Output)
		+ " --version-script " + Quoted(this->DriverVersion()) + " " LOAD_OPTIONS " ", pDriver->Objects, String());
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The objects that are in an archive.
String Builder::GetArchiveList(const Library *pLibrary)
{
	return this->GetOutput(pLibrary) + ".objects";
}

static String JoinLines(const List<String> &Lines)
{
	String Text;
	for(uint uLine = 0; uLine < Lines.Count(); uLine++)
	{
		Text += uLine ? "\n" : "";
		Text += Lines[uLine];
	}
	return Text;
}

//Large ones take long, so they are only made again when an object is newer or others are in it.
bool Builder::IsArchiveCurrent(const Library *pLibrary)
{
	SYSFILEINFO Archive;
	const String ListFile = this->GetArchiveList(pLibrary);
	if(!Files::GetInfo(this->GetOutput(pLibrary), &Archive) || !Files::Exists(ListFile)
		|| !Files::ReadText(ListFile).Is(JoinLines(pLibrary->Objects).Text()))
	{
		return false;
	}
	for(uint uObject = 0; uObject < pLibrary->Objects.Count(); uObject++)
	{
		SYSFILEINFO Object;
		if(!Files::GetInfo(pLibrary->Objects[uObject], &Object) || Files::TimeNumber(&Object.Modified) >= Files::TimeNumber(&Archive.Modified))
		{
			return false;
		}
	}
	return true;
}

static void AddPaths(const String &Directory, const List<String> &Paths, String *pArguments)
{
	for(uint uPath = 0; uPath < Paths.Count(); uPath++)
	{
		*pArguments += uPath ? " \"" : "\"";
		*pArguments += Files::Relative(Directory, Paths[uPath]);
		*pArguments += '"';
	}
}

//Adds all to a new file, also those with the same name. Without a place in TightOS it only has the paths of the objects (T): a copy of them can be hundreds
//	of MB. Those are from the directory of the archive, so it is made there.
Job *Builder::GetArchiveJob(const Library *pLibrary)
{
	const String Output = this->GetOutput(pLibrary);
	Files::Delete(Output);
	Files::WriteText(this->GetArchiveList(pLibrary), JoinLines(pLibrary->Objects));
	Job *pJob = new Job();
	pJob->Name = pLibrary->Name;
	pJob->Executable = this->ApplicationTools.Archiver;
	pJob->Arguments = String(pLibrary->ArchivePath.IsEmpty() ? "qcsDT " : "qcsD ") + Quoted(Files::Name(Output)) + " ";
	AddPaths(this->ArchivesDirectory, pLibrary->Objects, &pJob->Arguments);
	pJob->Directory = this->ArchivesDirectory;
	pJob->Output = Output;
	return pJob;
}

//The library uses its own functions, also when an application has one with the same name (-Bsymbolic). Its version is in a script, which is the only way to
//	give the linker one. What it takes from an archive, like the C++ library, stays inside (--exclude-libs): applications would otherwise use that instead of
//	their own.
Job *Builder::GetLinkJob(const Library *pLibrary)
{
	const String VersionPath = this->VersionsDirectory + "\\" + pLibrary->Name + ".ver";
	Files::WriteText(VersionPath, pLibrary->Interface + " { global: *; };\r\n");
	const String Output = this->GetOutput(pLibrary);
	Files::MakeDirectory(Files::Directory(Output));
	return this->GetSharedLinkJob(pLibrary->Name, Output, String("-shared -Bsymbolic -Ttext-segment=0 -soname ") + Files::Name(Output)
		+ " --version-script " + Quoted(VersionPath) + " --exclude-libs ALL", pLibrary->Objects, pLibrary->Libraries,
		pLibrary->bSeparate || pLibrary->NamedLibraries.Count() != 0);
}

//The kernel has no symbols, because it is only its code and data. The same once more as an ELF file has them: for finding the function of an address. That of
//	Debug also has the lines.
Job *Builder::GetSymbolsJob(const BuildTarget *pKernel)
{
	const String Output = this->SystemDirectory + "\\" KERNEL_SYMBOLS;
	Files::MakeDirectory(Files::Directory(Output));
	return this->GetLinkJob(Files::Name(Output), Output, pKernel->SourceDirectory() + "\\link.ld",
		this->bDebug ? "--oformat elf64-x86-64 " : "--oformat elf64-x86-64 --strip-debug ", pKernel->Objects, String());
}

Job *Builder::GetLinkJob(const BuildTarget *pTarget)
{
	const String Output = this->GetOutput(pTarget);
	if(pTarget->IsKernel())
	{
		return this->GetLinkJob(pTarget->Name, Output, pTarget->SourceDirectory() + "\\link.ld", String(), pTarget->Objects, String());
	}
	//Those in its Build.bat, and the one that all of them use.
	List<String> Names = pTarget->Libraries;
	Names.Add(SYSTEM_LIBRARY);
	List<Library *> Used;
	for(uint uName = 0; uName < Names.Count(); uName++)
	{
		Library *pLibrary = this->FindLibrary(Names[uName]);
		if(!pLibrary)
		{
			FailBuild("%s uses the library %s, which is not in Source\\Common of TightOS or next to it.", pTarget->Name.Text(), Names[uName].Text());
		}
		Used.Add(pLibrary);
	}
	return this->GetSharedLinkJob(pTarget->Name, Output, String("-e start") + pTarget->LinkerOptions, pTarget->Objects, Used, this->FindSeparate(pTarget->Libraries).Count() != 0);
}

//For an application or a library. bForOthers: it has code from others, which can need functions of the compiler. The linker only takes those that it uses.
Job *Builder::GetSharedLinkJob(const String &Name, const String &Output, const String &Options, const List<String> &Objects,
	const List<Library *> &Libraries, bool bForOthers)
{
	//Archives can need each other, so the linker looks in all of them until it finds nothing new.
	String Archives, Shared;
	for(uint uLibrary = 0; uLibrary < Libraries.Count(); uLibrary++)
	{
		String &Files = Libraries[uLibrary]->bArchive ? Archives : Shared;
		Files += String(" ") + Quoted(this->GetOutput(Libraries[uLibrary]));
	}
	String Last;
	if(!Archives.IsEmpty())
	{
		Last = String(" --start-group") + Archives + " --end-group";
	}
	Last += Shared;
	if(bForOthers)
	{
		Last += String(" ") + Quoted(this->ApplicationTools.CompilerLibrary);
	}
	List<String> AllObjects = Objects;
	AllObjects.Add(this->NoteObjects);
	String AllOptions = Options + " " SHARED_OPTIONS " ";
	for(uint uCommon = 0; uCommon < this->CommonDirectories.Count(); uCommon++)
	{
		const String FileSystem = this->GetFileSystem(Files::Directory(this->CommonDirectories[uCommon]));
		AllOptions += String("-rpath-link ") + Quoted(FileSystem + "\\" LIBRARIES_DIRECTORY) + " ";
	}
	return this->GetLinkJob(Name, Output, this->LinkerScript, AllOptions, AllObjects, Last);
}

//Last: after the objects.
Job *Builder::GetLinkJob(const String &Name, const String &Output, const String &Script, const String &Options, const List<String> &Objects,
	const String &Last)
{
	Job *pJob = new Job();
	pJob->Name = Name;
	pJob->Executable = this->ApplicationTools.Linker;
	pJob->Arguments = this->ApplicationTools.LinkerOptions + " " + Options + "-T " + Quoted(Script) + " -o " + Quoted(Output) + " ";
	AddPaths(this->SharedDirectory, Objects, &pJob->Arguments);
	pJob->Arguments += Last;
	pJob->Directory = this->SharedDirectory;
	pJob->Output = Output;
	return pJob;
}

//For everything without code that calls the constructors of its global objects.
void Builder::CheckConstructors(const String &Name, const String &Path)
{
	ElfFile File(Path);
	if(File.HasSection(".init_array"))
	{
		Files::Delete(Path);
		FailBuild("%s has a global object with a constructor. Nothing calls those, make it a pointer.", Name.Text());
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//What the linker in TightOS needs for an application:

#define DEVELOPMENT	"/Apps/VisualDev/Development/Libraries/"	//Where the setup of Visual Dev puts them in TightOS.
#define LIBRARIES	"/System/Libraries"

//Its start, the linker script, and the options. Main.rsp is for an application with a main(), which uses Newlib, and Application.rsp for one with an
//	ApplicationMain(). The paths in them are on the current disk. The start of those with a main() is Start.o, like that of all: here it is Main.o.
void Builder::WriteDevelopmentFiles(void)
{
	Files::MakeDirectory(this->DevelopmentDirectory);
	List<String> Copies = this->NoteObjects;
	Copies.Add(this->StartObject);
	String Start = this->ApplicationTools.LinkerOptions + " -e start " SHARED_OPTIONS " -rpath-link " LIBRARIES "\n-T " DEVELOPMENT
		+ Files::Name(this->LinkerScript) + "\n";
	for(uint uCopy = 0; uCopy < Copies.Count(); uCopy++)
	{
		Start += String(DEVELOPMENT) + Files::Name(Copies[uCopy]) + "\n";
	}
	Copies.Add(this->LinkerScript);
	for(uint uCopy = 0; uCopy < Copies.Count(); uCopy++)
	{
		Files::CopyIfChanged(Copies[uCopy], this->DevelopmentDirectory + "\\" + Files::Name(Copies[uCopy]));
	}
	const String System = LIBRARIES "/" SYSTEM_LIBRARY LIBRARY_EXTENSION "\n";
	Files::WriteText(this->DevelopmentDirectory + "\\Application.rsp", Start + System);

	const Library *pCLibrary = this->FindLibrary("NEWLIB");
	if(pCLibrary)
	{
		String Objects;
		for(uint uObject = 0; uObject < pCLibrary->UserObjects.Count(); uObject++)
		{
			Files::CopyIfChanged(pCLibrary->UserObjects[uObject], this->DevelopmentDirectory + "\\Main.o");
			Objects += DEVELOPMENT "Main.o\n";
		}
		Files::WriteText(this->DevelopmentDirectory + "\\Main.rsp", Start + Objects + LIBRARIES "/" + pCLibrary->Name + LIBRARY_EXTENSION "\n" + System);
	}

	//The functions of the compiler, without their debug information, which is most of the file, and without the time (-D): the same files give the same disk.
	const String Functions = this->DevelopmentDirectory + "\\" + Files::Name(this->ApplicationTools.CompilerLibrary);
	if(!Functions.IsSameName(this->ApplicationTools.CompilerLibrary.Text()))
	{
		List<Job *> Jobs;
		Job *pJob = new Job();
		pJob->Name = Files::Name(Functions);
		pJob->Executable = this->ApplicationTools.Stripper;
		pJob->Arguments = String("-g -D -o ") + Quoted(Functions) + " " + Quoted(this->ApplicationTools.CompilerLibrary);
		pJob->Directory = this->ObjectsDirectory;
		pJob->Output = Functions;
		Jobs.Add(pJob);
		Job::RunAll(Jobs);
	}

	for(uint uLibrary = 0; uLibrary < this->Libraries.Count(); uLibrary++)
	{
		if(!this->Libraries[uLibrary]->ArchivePath.IsEmpty())
		{
			const String Target = PlaceOf(this->GetFileSystem(this->Libraries[uLibrary]), this->Libraries[uLibrary]->ArchivePath);
			Files::MakeDirectory(Files::Directory(Target));
			Files::CopyIfChanged(this->GetOutput(this->Libraries[uLibrary]), Target);
		}
	}
	this->CopyDirectories();
}

static List<String> GetCopiedFiles(const COPIEDDIRECTORY &Directory)
{
	List<String> Paths;
	if(Files::Exists(Directory.Source))
	{
		Paths.Add(Directory.Source);
		return Paths;
	}
	if(!Directory.bHeadersOnly)
	{
		return Files::InTree(Directory.Source);
	}
	const List<String> All = Files::InDirectory(Directory.Source);
	for(uint uPath = 0; uPath < All.Count(); uPath++)
	{
		if(Files::Extension(All[uPath]).IsSameName(".h") && !Files::Name(All[uPath]).IsSameName(RESOURCES_NAME ".h"))	//The resources are only for the library.
		{
			Paths.Add(All[uPath]);
		}
	}
	return Paths;
}

//What Library.txt and Application.txt copy, like the headers for a compiler in TightOS. The first of two files with the same name counts. All headers for
//	it come from here, so others are of files that do not exist any more. Only those of repositories with libraries: all of these are always built.
void Builder::CopyDirectories(void)
{
	StringSet Copied(true);
	for(uint uDirectory = 0; uDirectory < this->CopiedDirectories.Count(); uDirectory++)
	{
		const COPIEDDIRECTORY &Directory = this->CopiedDirectories[uDirectory];
		const List<String> Paths = GetCopiedFiles(Directory);
		for(uint uPath = 0; uPath < Paths.Count(); uPath++)
		{
			const String Target = Files::Combine(Directory.Target, Paths[uPath].IsSameName(Directory.Source.Text()) ? Files::Name(Paths[uPath])
				: Files::Relative(Directory.Source, Paths[uPath]));
			if(Copied.Add(Target.Text()))
			{
				Files::MakeDirectory(Files::Directory(Target));
				Files::CopyIfChanged(Paths[uPath], Target);
			}
		}
	}
	for(uint uCommon = 0; uCommon < this->CommonDirectories.Count(); uCommon++)
	{
		const String HeadersDirectory = PlaceOf(this->GetFileSystem(Files::Directory(this->CommonDirectories[uCommon])), HEADERS_DIRECTORY);
		const List<String> Headers = Files::DirectoryExists(HeadersDirectory) ? Files::InTree(HeadersDirectory) : List<String>();
		for(uint uPath = 0; uPath < Headers.Count(); uPath++)
		{
			if(Copied.Add(Headers[uPath].Text()))
			{
				Files::Delete(Headers[uPath]);
			}
		}
	}
}

//FileSystem: where the copies go, that of the library or of the application.
void Builder::AddCopiedDirectories(const List<COPIEDDIRECTORY> &Directories, const String &FileSystem)
{
	for(uint uDirectory = 0; uDirectory < Directories.Count(); uDirectory++)
	{
		COPIEDDIRECTORY Directory = Directories[uDirectory];
		Directory.Target = PlaceOf(FileSystem, Directory.Target);
		this->CopiedDirectories.Add(Directory);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
