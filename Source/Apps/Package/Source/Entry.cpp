////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PACKAGE_ENTRY_CPP_
#define _PACKAGE_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    PACKAGE <script> [output]

    Compiles a setup script into a setup file, {Name}-Setup.bxe next to it unless another is given. See Documentation/Libraries/Setup.md.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Setup/Setup.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void OnMessage(void *pUser, const char *sText)
{
	printf("  %s\n", sText);
}

extern "C" int ApplicationMain(void)
{
	const char *sArguments = GetArguments();
	char sScript[APPLICATION_MAX_PATH];
	char sOutput[APPLICATION_MAX_PATH] = "";
	char sWord[APPLICATION_MAX_PATH];
	char sWhy[SETUP_WHY_SIZE];
	if(!NextArgument(&sArguments, sWord, sizeof(sWord)) || !FullPath(sWord, sScript))
	{
		printf("\nPACKAGE <script> [output]\nCompiles a setup script into a setup file.\n");
		return 1;
	}
	if(NextArgument(&sArguments, sWord, sizeof(sWord)) && !FullPath(sWord, sOutput))
	{
		printf("The path of the output is too long.\n");
		return 1;
	}
	printf("\n");
	if(!Setup::Compile(sScript, NULL, sOutput, OnMessage, NULL, sWhy))
	{
		printf("%s\n", sWhy);
		return 1;
	}
	printf("Made %s\n", sOutput);
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
