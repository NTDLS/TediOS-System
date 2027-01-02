////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BUILDER_H_
#define _BUILDER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Compiles and links the kernel with its drivers, the libraries and the applications. Each file is compiled once, and only when something has changed (see ObjectState.h). The objects
        stay in the directory Obj, which can always be deleted. Assembling and linking take no time, so they are always done, and for all libraries: also
        for one application.
    There are two builds of everything. Release goes to the FileSystem of each repository. Debug goes to Obj\Debug\FileSystem of each, and its objects to Obj\Debug: that one is not
        optimized, and has information for the debugger. Code from others that takes very long is only compiled once, for both: archives, and applications without a project.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/BuildTools/Job.h"
#include "Library.h"
#include "Toolchain.h"

class Builder {
public:
	Builder(const String &Root, bool bDebug);	//The directory of TightOS, and which of the two builds.
	//bAll: the targets are all applications that exist, others in FileSystem are deleted. bClean: compiles everything in the repositories of the targets again.
	void Build(List<BuildTarget *> &Targets, bool bAll, bool bClean);
	//Those on demand that Build() left out with bAll, but that are there and can not start with the libraries as they are now. Their bDebug is the build that
	//	they are from.
	const List<BuildTarget *> &OldTargets(void) const { return this->Old; }

private:
	void DeleteApplications(const List<BuildTarget *> &Targets, const List<BuildTarget *> &Complete);
	void Compile(const List<BuildTarget *> &Cleaned);

	void FindCommonDirectories(const List<BuildTarget *> &Targets);
	void AddNeighborLibraries(const List<BuildTarget *> &Targets);
	String GetSourceOptions(const String &SourceRoot);
	String GetNeighborOption(void);
	bool IsOnDemand(const String &Name);
	bool UsesOnDemand(const BuildTarget *pTarget);
	void CheckOnDemand(BuildTarget *pTarget);
	void AddLibraries(const List<BuildTarget *> &Targets);
	void AddLibrary(const String &Common, const String &Name, const List<BuildTarget *> &Targets);
	void AddLibrarySources(Library *pLibrary);
	COMPILEROPTIONS GetCLibraryOptions(const List<String> &Names, bool bCLibrary);
	Library *FindLibrary(const String &Name);
	List<Library *> FindSeparate(const List<String> &Names);

	void AddTarget(BuildTarget *pTarget);
	void AddKernel(BuildTarget *pTarget, const String &ObjectDirectory);
	void AddDrivers(void);
	void AddDriver(const String &Name);
	void AddApplication(BuildTarget *pTarget, const String &ObjectDirectory);
	void AddProject(BuildTarget *pTarget, const String &ObjectDirectory);
	List<String> GetUserObjects(const BuildTarget *pTarget);
	void AddAssembly(const Toolchain &Tools, const String &Output, const String &Source);
	List<String> AddCommon(const Toolchain &Tools, const char *sObjectDirectory, const String &Name);
	String GetCommonObjects(const String &Objects, const char *sObjectDirectory, const String &Name);
	COMPILEROPTIONS GetSystemOptions(void);
	bool MakeCode(const String &Directory, const String &Shared = String());
	void RequireVersion(const String &Directory, const char *sName);
	String GetMadeOptions(void);
	List<String> AddSources(const Toolchain &Tools, const String &Base, const String &Name, const String &ObjectDirectory, const COMPILEROPTIONS &Options,
		const String &LastOptions = String(), const StringSet *pExcluded = NULL);
	String AddSource(const Toolchain &Tools, const String &Base, const String &Source, const String &ObjectDirectory, const COMPILEROPTIONS &Options,
		const String &LastOptions);

	void LinkLibraries(void);
	void CheckInterfaces(void);
	void FindUsedLibraries(void);
	static void ReadSymbols(void *pContext, uint uIndex);
	void LinkReady(const List<Library *> &Ready);
	bool IsArchiveCurrent(const Library *pLibrary);
	String GetArchiveList(const Library *pLibrary);
	Job *GetArchiveJob(const Library *pLibrary);
	uint GetAbiNumber(const char *sName);			//TIGHTOS_ABI_MAJOR, MINOR or CHECK.
	String GetInterface(const Library *pLibrary);
	String GetInterface(const BuildTarget *pKernel);
	void AddSymbols(BuildTarget *pKernel);
	void CheckSymbols(const Driver *pDriver, const StringSet &KernelSymbols);
	String DriverVersion(void);
	Job *GetLinkJob(const Driver *pDriver);
	Job *GetLinkJob(const Library *pLibrary);
	Job *GetLinkJob(const BuildTarget *pTarget);
	Job *GetSymbolsJob(const BuildTarget *pKernel);
	Job *GetSharedLinkJob(const String &Name, const String &Output, const String &Options, const List<String> &Objects, const List<Library *> &Libraries,
		bool bForOthers);
	Job *GetLinkJob(const String &Name, const String &Output, const String &Script, const String &Options, const List<String> &Objects, const String &Last);
	void CheckConstructors(const String &Name, const String &Path);

	void WriteDevelopmentFiles(void);
	void CopyDirectories(void);
	void AddCopiedDirectories(const List<COPIEDDIRECTORY> &Directories, const String &FileSystem);

	String GetFileSystem(const String &SourceDirectory);
	String GetFileSystem(const Library *pLibrary);
	String GetOutput(const BuildTarget *pTarget);
	String GetOutput(const Library *pLibrary);
	String GetOutput(const Driver *pDriver);

	const bool bDebug;
	const Toolchain ApplicationTools;
	const Toolchain KernelTools;
	const Toolchain DriverTools;
	String SourceDirectory;
	String CommonDirectory;
	List<String> CommonDirectories;	//That of TightOS, and those of applications outside of it.
	String SharedDirectory;			//The objects that both builds use. All others are below it.
	String ObjectsDirectory;
	String SystemOptions;			//How the kernel, the drivers and the libraries are optimized. Projects say it themselves.
	String SystemDirectory;
	String DriverSourcesDirectory;
	String DriversDirectory;
	String VersionsDirectory;
	String ArchivesDirectory;		//In SharedDirectory.
	String DevelopmentDirectory;
	String StartObject;				//The same for every application, and linked first.
	String LinkerScript;			//For applications and libraries.
	List<String> NoteObjects;
	List<COPIEDDIRECTORY> CopiedDirectories;
	List<Library *> Libraries;
	List<Driver *> Drivers;
	List<BuildTarget *> Old;		//See OldTargets().
	List<Job *> CompileJobs;
	StringSet CompileOutputs;		//The index in CompileJobs of each object.
	StringSet Versioned;			//The directories whose Resources.yaml has a version.
	List<Job *> AssembleJobs;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
