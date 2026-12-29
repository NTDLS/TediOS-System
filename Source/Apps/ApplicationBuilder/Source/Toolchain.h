////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TOOLCHAIN_H_
#define _TOOLCHAIN_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The compilers, linker and assembler, with the full path of each. The kernel and the applications have different options for the compiler.
        They come from the variables that Source\Common\Toolchain.bat sets.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/BuildTools/Strings.h"

class Toolchain {
public:
	//The variables with the options: CFLAGS, KERNEL_CFLAGS or DRIVER_CFLAGS for C++, and C_FLAGS or KERNEL_C_FLAGS for C.
	Toolchain(const char *sCompilerOptions, const char *sCOptions = "C_FLAGS");

	String Compiler;
	String CompilerOptions;
	String CCompiler;
	String CCompilerOptions;
	String Linker;
	String LinkerOptions;
	String Assembler;
	String AssemblerOptions;
	String Archiver;
	String Stripper;
	String CompilerLibrary;		//libgcc.a: functions that the compiler calls for what the CPU has no instruction for.

	static String GetSystemOptions(bool bDebug);	//DEBUG_FLAGS or RELEASE_FLAGS, after all others for what has no project.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
