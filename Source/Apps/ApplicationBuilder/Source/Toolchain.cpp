////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TOOLCHAIN_CPP_
#define _TOOLCHAIN_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See Toolchain.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"

#include "Common/BuildTools/Files.h"
#include "Toolchain.h"

#define PE_LARGE_ADDRESS_AWARE	0x20	//IMAGE_FILE_LARGE_ADDRESS_AWARE

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static String GetVariable(const char *sName)
{
	char *sValue = GetEnv(sName);
	if(!sValue)
	{
		FailBuild("The variable %s is missing, call Source\\Common\\Toolchain.bat first.", sName);
	}
	const String Value(sValue);
	free(sValue);
	return Value;
}

//The variable has the name that it has on Windows. TightOS knows it too, see FindApplication() there.
static String GetApplication(const char *sVariable)
{
	const String Name = GetVariable(sVariable);
	char sPath[APPLICATION_MAX_PATH];
	if(!FindApplication(Name.Text(), sPath))
	{
		FailBuild("%s was not found. Source\\Common\\Toolchain.bat says where it should be.", Name.Text());
	}
	return String(sPath);
}

#ifdef _WIN32
//The compiler for TightOS is an application of 32 bits, which Windows gives 2 GB of memory unless its file says that it can use more. The largest
//	files of WebKit need more: this sets that bit in cc1.exe and cc1plus.exe, once. It also does that for a compiler that was just downloaded.
static void AllowLargeAddresses(void)
{
	const String Directory = Files::Combine(Files::Directory(GetApplication("GCC")), "..\\libexec");
	const List<String> Paths = Files::InTree(Directory);
	for(uint uPath = 0; uPath < Paths.Count(); uPath++)
	{
		const String Name = Files::Name(Paths[uPath]);
		if(!Name.Is("cc1.exe") && !Name.Is("cc1plus.exe"))
		{
			continue;
		}
		//At 0x3C is where the header of the file is, and 22 bytes into that are its flags.
		File Executable;
		byte Start[0x40];
		byte Header[24];
		uint uHeader = 0;
		if(!Executable.Open(Paths[uPath].Text(), FILE_READ) || Executable.Read(Start, sizeof(Start)) != sizeof(Start) || Start[0] != 'M' || Start[1] != 'Z')
		{
			continue;
		}
		memcpy(&uHeader, &Start[0x3C], sizeof(uHeader));
		if(!Executable.Seek(uHeader) || Executable.Read(Header, sizeof(Header)) != sizeof(Header) || Header[0] != 'P' || Header[1] != 'E'
			|| (Header[22] & PE_LARGE_ADDRESS_AWARE))
		{
			continue;
		}
		const byte bFlags = Header[22] | PE_LARGE_ADDRESS_AWARE;
		if(!Executable.Open(Paths[uPath].Text(), FILE_READ | FILE_WRITE) || !Executable.Seek(uHeader + 22) || Executable.Write(&bFlags, 1) != 1)
		{
			FailBuild("%s can only use 2 GB of memory, and can not be changed: %s", Paths[uPath].Text(), FileSystem::LastErrorText());
		}
		printf("%s can now use 4 GB of memory.\n", Paths[uPath].Text());
	}
}
#endif

//libgcc.a: functions that the compiler calls for what the CPU has no instruction for, like multiplying complex numbers.
#ifdef _WIN32
//It comes with the compiler. There is another one for a kernel, in no-red-zone.
static String GetCompilerLibrary(void)
{
	const String Directory = Files::Combine(Files::Directory(GetApplication("GCC")), "..\\lib\\gcc");
	const List<String> Paths = Files::InTree(Directory);
	for(uint uPath = 0; uPath < Paths.Count(); uPath++)
	{
		if(Files::Name(Paths[uPath]).Is("libgcc.a") && !Files::Name(Files::Directory(Paths[uPath])).Is("no-red-zone"))
		{
			return Paths[uPath];
		}
	}
	FailBuild("There is no libgcc.a in %s", Directory.Text());
}
#else
static String GetCompilerLibrary(void)
{
	char sPath[APPLICATION_MAX_PATH];
	if(!FindSystemFile(DEVELOPMENT_DIRECTORY "\\Libraries\\libgcc.a", sPath))
	{
		FailBuild("There is no " DEVELOPMENT_DIRECTORY "\\Libraries\\libgcc.a: install Visual Dev.");
	}
	return String(sPath);
}
#endif

String Toolchain::GetSystemOptions(bool bDebug)
{
	return String(" ") + GetVariable(bDebug ? "DEBUG_FLAGS" : "RELEASE_FLAGS");
}

Toolchain::Toolchain(const char *sCompilerOptions, const char *sCOptions)
	: Compiler(GetApplication("GXX")), CompilerOptions(GetVariable(sCompilerOptions)),
	CCompiler(GetApplication("GCC")), CCompilerOptions(GetVariable(sCOptions)),
	Linker(GetApplication("LD")), LinkerOptions(GetVariable("LDFLAGS")),
	Assembler(GetApplication("NASM_EXE")), AssemblerOptions(GetVariable("NASMFLAGS")),
	Archiver(GetApplication("AR")), Stripper(GetApplication("STRIP")), CompilerLibrary(GetCompilerLibrary())
{
#ifdef _WIN32
	AllowLargeAddresses();
#endif
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
