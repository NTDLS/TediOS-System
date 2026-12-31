////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SOURCESFILE_H_
#define _SOURCESFILE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Library.txt in the directory of a library, or Application.txt in that of an application, for code from others that is in several directories, like
        OpenSSL. A library without it only has the sources of its own directory, and an application those in Source. Driver.txt is the same for a driver.
        Each line is one of these, with a path from the directory that the file is in:
        sources Original\library       Compiles the sources in that directory too. Options for the compiler can follow.
        source Original\library\a.c -O2  Compiles that file. When its directory is also here, only the options are for this file.
        exclude Original\library\a.c   Does not compile that file: another one includes it.
        include Original\include       Where #include looks, in this order.
        define NAME=value              A macro.
        option -O2                     An option for the compiler, after those of the libraries that it uses.
        cpp-option -std=gnu++14        The same, but only for C++.
        copy Original\include Development\X  What is in it also goes to that directory of TightOS, except files that an
                                       earlier line has put there. It can also be one file.
        copy-headers ..\Forms Development\X  The same, but only the headers, and not those of the directories in it.
    Only for an application:
        output Development\X           Goes to that directory of TightOS instead of Apps\<name>, or Apps without forms.
                                       What starts with Development, here and above, is next to FileSystem, on no image.
        link-option --gc-sections      An option for the linker.
    Only for a library:
        archive                        What uses it gets its own copy of the parts that it needs. There is no file for it in TightOS.
        archive Development\X\libx.a   The same, and the linker in TightOS finds it there.
        on-demand                      It takes very long: only the Build.bat of an application that names it builds it. The build of everything
                                       leaves it and those applications out, and keeps what is there of them.
    Only for a library that applications have to name, like a C library that they can use instead of CRuntime:
        separate                       Only what names it uses it: its functions have the same names as those of CRuntime.
        user-include Include           Where #include looks in the applications that use it. Also in the library itself.
        user-option -fhosted           An option for the compiler, for the applications that use it.
        user-cpp-option -frtti         The same, but only for C++.
        user-sources Application       Compiled once, and linked into each application that uses it, like the start of a C application.
    And for a library that needs that one:
        uses Newlib
        constructors                   It can have global objects with a constructor, and calls those itself. In all others nothing would.
    An empty line and a line that starts with # are nothing.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/BuildTools/Strings.h"

//For the compiler. Each starts with a space, unless there are none.
typedef struct _tag_Compiler_Options {
	String All;		//For C and C++.
	String Cpp;		//Only for C++, after the others.
	String Asm;		//For NASM, which gets none of the above.

	void Add(const struct _tag_Compiler_Options &Other)
	{
		this->All += Other.All;
		this->Cpp += Other.Cpp;
		this->Asm += Other.Asm;
	}
} COMPILEROPTIONS;

typedef struct _tag_Source_Path {
	String Path;		//Of a directory or a file, from Source\Common, or from the directory above that of the application, like Source\Apps.
	String Options;		//For the compiler, only for this one. Starts with a space, unless there are none.
} SOURCEPATH;

typedef struct _tag_Copied_Directory {
	String Source;		//The full path. It can also be a file.
	String Target;		//From FileSystem.
	bool bHeadersOnly;	//Not those of the directories in it.
} COPIEDDIRECTORY;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class SourcesFile {
public:
	//Base: Source\Common, Source\Drivers, or like Source\Apps, where the compiler runs. Name: of the directory of the library, driver or application in it.
	SourcesFile(const String &Base, const String &Name, const char *sFileName);

	List<SOURCEPATH> SourceDirectories;
	List<SOURCEPATH> SourceFiles;		//Single files with their options. They are not compiled again with their directory.
	StringSet ExcludedFiles;			//Also those in SourceFiles.
	String CompilerOptions;
	COMPILEROPTIONS LastOptions;		//After those of the libraries that it uses.
	String OutputDirectory;				//Where the application goes, from FileSystem. Empty for the usual one.
	String LinkerOptions;				//For the application. Starts with a space, unless there are none.
	bool bArchive;
	bool bOnDemand;						//The build of everything leaves it out.
	String ArchivePath;					//Where the archive goes for the linker in TightOS, from FileSystem. Empty when it does not.
	List<COPIEDDIRECTORY> CopiedDirectories;
	bool bSeparate;
	bool bConstructors;					//The library calls the constructors of its global objects.
	List<String> UserIncludeDirectories;
	COMPILEROPTIONS UserOptions;
	List<SOURCEPATH> UserSourceDirectories;
	List<String> UsedLibraries;			//The names of the separate libraries that this one uses.

private:
	void Add(const String &Keyword, const String &Value);
	void AddSourceFile(const String &Value);
	void AddCopy(const String &Value, bool bHeadersOnly);
	String IncludeOption(const String &Directory);
	SOURCEPATH GetSourceDirectory(const String &Value);
	String GetDirectory(const String &Name);
	String GetFile(const String &Name);
	String RelativePath(const String &Name);
	String Base;
	String Name;
	String Path;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
