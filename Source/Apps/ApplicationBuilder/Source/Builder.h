////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BUILDER_H_
#define _BUILDER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Compiles and links the kernel with its drivers, the libraries and the applications. Each file is compiled once, and only when something has changed (see ObjectState.h). The objects
        stay in the directory Obj, which can always be deleted. Assembling and linking take no time, so they are always done, and for all libraries: also
        for one application.
    Tools\ApplicationBuilder\Builder.cs does the same on Windows, and makes exactly the same files.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/BuildTools/Job.h"
#include "Library.h"
#include "Toolchain.h"

class Builder {
public:
	Builder(const String &Root);	//The directory of TediOS.
	//bAll: the targets are all applications that exist, others in FileSystem are deleted. bClean: compiles everything in the repositories of the targets again.
	void Build(List<BuildTarget *> &Targets, bool bAll, bool bClean);

private:
	void DeleteApplications(const List<BuildTarget *> &Targets, const List<BuildTarget *> &Complete);
	void Compile(const List<BuildTarget *> &Cleaned);

	void FindCommonDirectories(const List<BuildTarget *> &Targets);
	String GetSourceOptions(const String &SourceRoot);
	String GetNeighborOption(void);
	bool IsOnDemand(const String &Name);
	bool UsesOnDemand(const BuildTarget *pTarget);
	void CheckOnDemand(const BuildTarget *pTarget);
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
	List<String> GetUserObjects(const BuildTarget *pTarget);
	void AddAssembly(const Toolchain &Tools, const String &Output, const String &Source);
	List<String> AddCommon(const Toolchain &Tools, const char *sObjectDirectory, const String &Name, const COMPILEROPTIONS &Options,
		const String &LastOptions = String(), const StringSet *pExcluded = NULL);
	String GetCommonObjects(const char *sObjectDirectory, const String &Name);
	bool MakeCode(const String &Directory);
	String GetMadeOptions(void);
	List<String> AddSources(const Toolchain &Tools, const String &Base, const String &Name, const String &ObjectDirectory, const COMPILEROPTIONS &Options,
		const String &LastOptions = String(), const StringSet *pExcluded = NULL);
	String AddSource(const Toolchain &Tools, const String &Base, const String &Source, const String &ObjectDirectory, const COMPILEROPTIONS &Options,
		const String &LastOptions);

	void LinkLibraries(void);
	void FindUsedLibraries(void);
	static void ReadSymbols(void *pContext, uint uIndex);
	void LinkReady(const List<Library *> &Ready);
	bool IsArchiveCurrent(const Library *pLibrary);
	String GetArchiveList(const Library *pLibrary);
	Job *GetArchiveJob(const Library *pLibrary);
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

	String GetOutput(const BuildTarget *pTarget);
	String GetOutput(const Library *pLibrary);
	String GetOutput(const Driver *pDriver);

	const Toolchain ApplicationTools;
	const Toolchain KernelTools;
	const Toolchain DriverTools;
	String SourceDirectory;
	String CommonDirectory;
	List<String> CommonDirectories;	//That of TediOS, and those of applications outside of it.
	String ObjectsDirectory;
	String SystemDirectory;
	String DriverSourcesDirectory;
	String DriversDirectory;
	String VersionsDirectory;
	String DevelopmentDirectory;
	String StartObject;				//The same for every application, and linked first.
	String LinkerScript;			//For applications and libraries.
	List<String> NoteObjects;
	List<COPIEDDIRECTORY> CopiedDirectories;
	List<Library *> Libraries;
	List<Driver *> Drivers;
	List<Job *> CompileJobs;
	StringSet CompileOutputs;		//The index in CompileJobs of each object.
	List<Job *> AssembleJobs;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
