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

//The variable has the name that it has on Windows. TediOS knows it too, see FindApplication() there.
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
	if(!FindSystemFile("Development\\Libraries\\libgcc.a", sPath))
	{
		FailBuild("There is no Development\\Libraries\\libgcc.a.");
	}
	return String(sPath);
}
#endif

String Toolchain::GetSystemOptions(bool bDebug)
{
	return String(" ") + GetVariable(bDebug ? "DEBUG_FLAGS" : "RELEASE_FLAGS");
}

Toolchain::Toolchain(const char *sCompilerOptions)
	: Compiler(GetApplication("GXX")), CompilerOptions(GetVariable(sCompilerOptions)),
	CCompiler(GetApplication("GCC")), CCompilerOptions(GetVariable("C_FLAGS")),
	Linker(GetApplication("LD")), LinkerOptions(GetVariable("LDFLAGS")),
	Assembler(GetApplication("NASM_EXE")), AssemblerOptions(GetVariable("NASMFLAGS")),
	Archiver(GetApplication("AR")), Stripper(GetApplication("STRIP")), CompilerLibrary(GetCompilerLibrary())
{
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
