////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _LIBRARY_H_
#define _LIBRARY_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What is built: libraries and applications.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SourcesFile.h"

#define SYSTEM_LIBRARY	"TIGHTOS"	//The files in Common itself and the application library: every application uses that one.

//A library that applications share: a directory in a Source\Common, like Forms.
class Library {
public:
	Library(void) : bArchive(false), bSeparate(false), bConstructors(false), bLinked(false), ExcludedFiles(NULL) { }
	~Library(void) { delete this->ExcludedFiles; }

	String Name;						//The name of its file without the extension, in upper case.
	String CommonDirectory;				//Source\Common of TightOS, or that of the applications that bring it.
	List<SOURCEPATH> Directories;		//In CommonDirectory. An empty path is Common itself.
	List<String> HeaderDirectories;		//What applications include from it, in CommonDirectory.
	String CompilerOptions;
	COMPILEROPTIONS LastOptions;		//After those of the libraries that it uses.
	List<SOURCEPATH> SourceFiles;		//Single files with their options.
	bool bArchive;						//What uses it gets a copy of the parts that it needs, instead of sharing it. Its file is an archive, .a.
	String ArchivePath;					//Where the archive goes for the linker in TightOS, from FileSystem. Empty when it does not.
	bool bSeparate;						//Only used by what names it: a C library has the same names as CRuntime.
	bool bConstructors;					//It calls the constructors of its global objects itself. In all others nothing would.
	bool bLinked;
	StringSet *ExcludedFiles;			//Can be NULL.
	List<String> NamedLibraries;		//The separate libraries that it uses.
	String ProbeOptions;				//For the compiler, to read its headers for the check of its interface, see AbiGuard.h.
	COMPILEROPTIONS UserOptions;		//For the compiler, when it compiles an application that uses this library.
	List<SOURCEPATH> UserDirectories;
	List<String> UserObjects;			//Linked into each application that uses this library.
	List<String> Objects;
	List<Library *> Libraries;			//Those that it uses itself.
	//Changes with every change in a header, also in those of the libraries that it uses. A class can have another size then. It is the version of the
	//	library for the linker, which puts it in everything that uses the library: the kernel does not let an application use a library with another
	//	version than the one it was built with.
	String Interface;

private:
	Library(const Library &);
	Library &operator=(const Library &);
};

class Project;

//An application to build, or the kernel.
class BuildTarget {
public:
	//Adds what a line of the list says: a project or all projects of a solution, with options after it, or else the kernel or an application that has no
	//	project: "C:\TightOS\Source\Apps\Notepad\" Notepad Forms Imaging
	//bDebug: which of the two builds it is when the line does not say it.
	static void Read(const String &Line, bool bDebug, List<BuildTarget *> *pOut);
	~BuildTarget(void);
	bool IsKernel(void) const { return this->Name.IsSameName("Kernel"); }
	String SourceDirectory(void) const { return this->Directory + "\\Source"; }
	//The directory Source that it is in, with Apps and Common. An application outside of TightOS has another one than TightOS.
	String SourceRoot(void) const;

	Project *pProject;				//Its settings and files. NULL without one.
	bool bDebug;					//It belongs to the Debug build, with the libraries of that.
	bool bRebuild;					//Everything of it is compiled again, but not the libraries.
	String Output;					//The complete path, from the project. Empty without one.
	String Directory;
	String Name;					//Of its file, without the extension.
	List<String> Libraries;			//The directories in Common that it uses besides the application library, like Forms.
	String OutputDirectory;			//Without a project, from FileSystem: Apps, or what Application.txt says.
	String LinkerOptions;			//From the project or Application.txt. Starts with a space, unless there are none.
	List<String> Objects;			//To link, in this order.

private:
	BuildTarget(void) : pProject(NULL), bDebug(false), bRebuild(false) { }
	BuildTarget(const BuildTarget &);
	BuildTarget &operator=(const BuildTarget &);

	static void ReadProjects(const String &Path, const char *sOptions, bool bDebug, List<BuildTarget *> *pOut);
	String PlaceOnDisk(const String &Output, bool bDebug);
	void CheckOutputs(void);
};

//The part of the disk that a repository brings, which gets what is built from its Source: TightOS has one, and so have applications outside of it.
//	Images\Build.bat of TightOS-Build combines them. For Debug it only has what is built, and the image takes the rest from the one of Release.
String FileSystemOf(const String &SourceDirectory, bool bDebug);

//A driver that the kernel loads: a directory in Source\Drivers.
class Driver {
public:
	String Name;					//Of its file, without the extension.
	List<String> Objects;			//To link, in this order.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
