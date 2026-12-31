////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CODETOOLS_PROJECT_H_
#define _CODETOOLS_PROJECT_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Project: a .vdproj file, which has the settings of an application or library. It is JSON, and Guide/VisualDev.md has every name in it.

            Project Current;
            String Why;
            if(!Current.Load("C:\\Projects\\Hello\\Hello.vdproj", &Why)) ...
            (void)Current.SelectConfiguration("Release");

    Its files are those in its directory, except the ones that it ignores. The .vdproj does not list them: a file that is added there, by any
        application, is one of the project. ReadFiles() looks again.
    Paths in it are from the directory of the project. In the file they have "/", in memory "\".
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../FormFiles/CodeFile.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PROJECT_EXTENSION		".vdproj"
#define PROJECT_LIBRARY			".bxl"			//When the output ends in it, the project makes a library.
#define PROJECT_USER_EXTENSION	".vduser"		//What Visual Dev remembers for one person: the tabs, the breakpoints and the configuration.
#define PROJECT_MAX_FILES		20000			//In one project. The rest is left out, so that a project in "C:\" does not take minutes.

//What a file is, by its extension.
enum FILEKIND {
	FILEKIND_OTHER = 0,
	FILEKIND_CPP,
	FILEKIND_C,
	FILEKIND_GAS,			//Assembly for as, .s or .S.
	FILEKIND_NASM,			//.asm
	FILEKIND_HEADER
};

//How the compiler optimizes.
enum OPTIMIZE {
	OPTIMIZE_NONE = 0,
	OPTIMIZE_SPEED,
	OPTIMIZE_SIZE,
	OPTIMIZE_COUNT
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//One way to build a project, like Debug or Release. The rest of the settings is the same for all of them.
class ProjectConfiguration {
public:
	ProjectConfiguration(void) : eOptimize(OPTIMIZE_NONE), bDebug(true) { }

	String Name;
	String Output;				//Like "Bin\Debug\Hello.bxe".
	OPTIMIZE eOptimize;
	bool bDebug;				//Information for the debugger. The linker can also say in which line something is missing.
	List<String> Defines;		//Besides those of the project.
	String CompilerOptions;		//The same, as they are typed.
	String LinkerOptions;
};

class Project {
public:
	Project(void);

	//False with the reason, a whole sentence. The project is empty then. bFiles: it also reads which files there are.
	bool Load(const char *sPath, String *pWhy, bool bFiles = true);
	bool Save(String *pWhy) const;
	void Clear(void);

	bool IsOpen(void) const { return !this->Path.IsEmpty(); }
	String Directory(void) const;
	String FullPath(const String &Relative) const;		//Empty if it would be too long.
	String RelativePath(const String &Full) const;

	//The configuration that everything below is for. There is always one.
	const ProjectConfiguration &Configuration(void) const { return this->Configurations[this->uConfiguration]; }
	uint ConfigurationIndex(void) const { return this->uConfiguration; }
	bool SelectConfiguration(const String &Name);		//False if it has none with this name: then the first one is selected.
	void SelectConfiguration(uint uIndex) { this->uConfiguration = (uIndex < this->Configurations.Count()) ? uIndex : 0; }
	String OutputPath(void) const { return this->FullPath(this->Configuration().Output); }
	String ObjectsPath(void) const;						//The directory for the objects of this configuration.
	bool IsLibrary(void) const;
	List<String> AllDefines(void) const;
	String AllCompilerOptions(void) const;
	String AllLinkerOptions(void) const;
	//The directories for -I, for a project of TightOS also those of its source.
	List<String> AllHeaders(void) const;
	CODEOPTIONS CodeOptions(void) const;				//For the code that is made from forms and resources.

	//Its files. bChanged: they are not the same as before.
	bool ReadFiles(void);
	const List<String> &Files(void) const { return this->Found; }		//Sorted, those of a directory after the directories in it.
	const List<String> &Directories(void) const { return this->FoundDirectories; }	//Also empty ones.
	bool FindFile(const String &Relative) const;
	bool IsCompiled(const String &Relative) const;		//A source that is not left out of the build.
	bool IsExcluded(const String &Relative) const;		//It is displayed, but not compiled.
	void SetExcluded(const String &Relative, bool bExcluded);
	void HasMoved(const String &From, const String &To);	//A file or directory has another name now: the lists follow. Empty To: it is gone.

	String ResourcesPath(const String &For = String()) const;	//Of its Resources.yaml, empty without one. For: a form, which can have one next to it.

	//What is made from Resources.yaml or a form: the header and the source, next to it.
	static List<String> MadeFrom(const String &Relative);
	bool IsMade(const String &Relative) const;			//From one of its files.

	static FILEKIND KindOf(const String &Path);
	static bool IsCompiled(FILEKIND eKind) { return eKind != FILEKIND_OTHER && eKind != FILEKIND_HEADER; }
	static bool Matches(const String &Relative, const List<String> &Patterns, bool bDirectory);
	static const List<String> &UsuallyIgnored(void);	//What Ignored is when the file does not say it.
	static List<String> ConfigurationNames(void);		//Those of a new project: Debug and Release.

	String Path;				//Of the .vdproj file.
	String Name;
	String Intermediate;		//The directory for the objects. Each configuration has its own in it.
	List<String> Headers;		//Directories in which #include looks.
	List<String> Defines;		//NAME or NAME=value.
	List<String> Libraries;		//Like "MYLIB" for MYLIB.BXL. Those of the SDK do not have to be here.
	List<String> LibraryDirectories;
	bool bWarnings;				//All that are usually useful.
	String Standard;			//Of C++, like "gnu++17".
	String CompilerOptions;		//As they are typed.
	String LinkerOptions;
	String Arguments;			//For running it.
	//Files and directories that are not displayed and not compiled: "*.bak", "Obj". With a "\" it is a path from the directory of the project, and
	//	with one at the end only a directory.
	List<String> Ignored;
	List<String> Excluded;		//The same, for what is displayed but not compiled.
	List<String> Links;			//Files outside of its directory that also belong to it.
	//It is a part of TightOS, or built like one: it includes "Common/Forms/Forms.h", from the source of TightOS, and not <TightOS/Forms/Forms.h>.
	bool bSystem;
	List<ProjectConfiguration> Configurations;		//At least one.
	List<String> SolutionIgnored;	//Like Ignored, from its solution. Not saved.

private:
	void AddDirectory(const String &Relative, bool bRoot);
	bool IsIgnored(const String &Relative, bool bDirectory) const;

	uint uConfiguration;
	List<String> Found;
	List<String> FoundDirectories;

private:
	void *pReserved[8];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
