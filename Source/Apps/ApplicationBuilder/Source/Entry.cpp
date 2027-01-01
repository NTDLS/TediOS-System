////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _ENTRY_CPP_
#define _ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Builds the kernel, applications and libraries of TightOS, for Source\Common\BuildApplication.bat and for Build.bat in the root. See Builder.h for how. It
        is built for TightOS and, with Tools\WindowsApi of TightOS-Build, for Windows.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/sprintf.H"

#include "Builder.h"
#include "Common/BuildTools/Files.h"

#define WAIT_FOR_OTHER	500	//Milliseconds.

static const char HelpText[] =
	"ApplicationBuilder: compiles the kernel, applications and libraries of TightOS.\n"
	"\n"
	"Usage: ApplicationBuilder <directory of TightOS> <list> [--debug] [--all] [--clean]\n"
	"\n"
	"The list is a text file with a line for each project or solution of Visual Dev: \"file.vdproj\" [options].\n"
	"Or, for the kernel and what has no project: \"directory\" NAME [directories in Common that it also uses]. Kernel is the kernel.\n"
	"The list is deleted.\n"
	"\n"
	"After it, debug or release says which of the two builds it is. All in the list must be of the same one.\n"
	"Options of a project: /configuration <name> for another one of its configurations, /rebuild, /optimize <none | speed | size>, /debug on,\n"
	"/define <NAME=value> and /option <option for the compiler>.\n"
	"\n"
	"Every directory in Common with sources is a library, all of them are always built.\n"
	"\n"
	"  --debug    The Debug build, for all lines that do not say it. Otherwise they are Release.\n"
	"  --all      The list has every application of its repositories. Others in their FileSystem do not exist anymore, and are deleted.\n"
	"  --clean    Compiles everything in the repositories of the list again.\n"
	"\n"
	"The compilers come from the variables that Source\\Common\\Toolchain.bat sets.\n"
	"\n"
	"Exit codes: 0 done, 1 failed.\n";

static char sListPath[APPLICATION_MAX_PATH];	//Deleted at the end. Empty until the arguments are known to be right.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void OnFailure(const char *sReason)
{
	printf("\n*** BUILD FAILED *** %s\n", sReason);
	if(sListPath[0])
	{
		(void)FileSystem::DeleteFile(sListPath);
	}
}

//Two builds at the same time would delete each other's files. The file stays open until the application ends, and nothing else can open it.
static void WaitForOtherBuild(const String &Root, File *pLock)
{
	const String Path = Root + "\\Obj\\Build.lock";
	Files::MakeDirectory(Files::Directory(Path));
	bool bSaid = false;
	while(!pLock->Open(Path.Text(), FILE_WRITE | FILE_CREATE))
	{
		if(FileSystem::LastError() != SFSERROR_IN_USE)
		{
			FailBuild("%s: %s", FileSystem::LastErrorText(), Path.Text());
		}
		if(!bSaid)
		{
			printf("Waiting for another build...\n");
			bSaid = true;
		}
		if(!Sleep(WAIT_FOR_OTHER))
		{
			FailBuild("Canceled.");
		}
	}
}

extern "C" int ApplicationMain(void)
{
	SetFailureHandler(OnFailure);
	const char *sArguments = GetArguments();
	char sRoot[APPLICATION_MAX_PATH];
	char sList[APPLICATION_MAX_PATH];
	char sOption[16];
	bool bValid = NextArgument(&sArguments, sRoot, sizeof(sRoot)) && NextArgument(&sArguments, sList, sizeof(sList));
	bool bDebug = false;
	bool bAll = false;
	bool bClean = false;
	while(bValid && NextArgument(&sArguments, sOption, sizeof(sOption)))
	{
		if(strcmp(sOption, "--debug") == 0)
		{
			bDebug = true;
		}
		else if(strcmp(sOption, "--all") == 0)
		{
			bAll = true;
		}
		else if(strcmp(sOption, "--clean") == 0)
		{
			bClean = true;
		}
		else{
			bValid = false;
		}
	}
	if(!bValid)
	{
		printf("%s", HelpText);
		return 1;
	}

	const String Root = Files::Full(sRoot);
	strcpy(sListPath, Files::Full(sList).Text());
	File Lock;
	WaitForOtherBuild(Root, &Lock);
	const List<String> Lines = Files::ReadLines(sListPath);
	List<BuildTarget *> Targets;
	for(uint uLine = 0; uLine < Lines.Count(); uLine++)
	{
		BuildTarget::Read(Lines[uLine], bDebug, &Targets);
	}
	if(!Targets.Count())
	{
		FailBuild("There is nothing in the list %s", sListPath);
	}
	for(uint uTarget = 1; uTarget < Targets.Count(); uTarget++)
	{
		if(Targets[uTarget]->bDebug != Targets[0]->bDebug)
		{
			FailBuild("%s and %s can not be built together, only one of them is Debug.", Targets[0]->Name.Text(), Targets[uTarget]->Name.Text());
		}
	}
	Builder *pBuilder = new Builder(Root, Targets[0]->bDebug);
	pBuilder->Build(Targets, bAll, bClean);

	//Without this, the images would have applications that can not start.
	const List<BuildTarget *> &Old = pBuilder->OldTargets();
	for(uint uOld = 0; uOld < Old.Count(); uOld++)
	{
		printf("\n%s is from before a change in the libraries, and can not start with them. Building it again...\n", Old[uOld]->Name.Text());
		List<BuildTarget *> One;
		One.Add(Old[uOld]);
		Builder *pAgain = new Builder(Root, Old[uOld]->bDebug);
		pAgain->Build(One, false, false);
	}
	(void)FileSystem::DeleteFile(sListPath);
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
