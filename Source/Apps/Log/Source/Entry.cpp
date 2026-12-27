////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _LOG_ENTRY_CPP_
#define _LOG_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Displays the log of the kernel, for a PC without a serial port: "log usb" has all lines about USB.

    What is on the screen goes to the log too, also what this application displays. So it leaves out the "[Kernel]" in front of the lines: the next time,
        they are not taken for lines of the kernel again.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/Application/API.h"
#include "Common/Application/API/Diagnostics.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define KERNEL_PREFIX	"[Kernel] "

typedef struct _tag_Options {
	bool bAll;					//Also what applications have displayed.
	uint uLog;					//KERNELLOG_*
	char sText[128];			//Only lines with this text. "" for all.
} OPTIONS;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool Contains(const char *sLine, const char *sText)
{
	const uint uLength = strlen(sText);
	for(; *sLine; sLine++)
	{
		if(strnicmp(sLine, sText, uLength) == 0)
		{
			return true;
		}
	}
	return uLength == 0;
}

//False for what is no option, and for /?.
static bool ReadOptions(OPTIONS *pOut)
{
	const char *sArguments = GetArguments();
	char sWord[128];
	memset(pOut, 0, sizeof(OPTIONS));
	pOut->uLog = KERNELLOG_CURRENT;
	while(NextArgument(&sArguments, sWord, sizeof(sWord)))
	{
		if(strcmpi(sWord, "/A") == 0)
		{
			pOut->bAll = true;
		}
		else if(strcmpi(sWord, "/P") == 0)
		{
			pOut->uLog = KERNELLOG_PREVIOUS;
		}
		else if(sWord[0] == '/' || pOut->sText[0])
		{
			return false;
		}
		else{
			strcpy(pOut->sText, sWord);
		}
	}
	return true;
}

static void ShowLine(const char *sLine, const OPTIONS *pOptions)
{
	const uint uPrefix = strlen(KERNEL_PREFIX);
	const bool bKernel = strncmp(sLine, KERNEL_PREFIX, uPrefix) == 0;
	sLine += bKernel ? uPrefix : 0;
	if((bKernel || pOptions->bAll) && Contains(sLine, pOptions->sText))
	{
		printf("%s\n", sLine);
	}
}

//Splits the text into its lines, and changes it for that.
static void ShowLines(char *sText, const OPTIONS *pOptions)
{
	while(*sText && !Keyboard::KillCommand())
	{
		char *sEnd = sText;
		while(*sEnd && *sEnd != '\n')
		{
			sEnd++;
		}
		char *sNext = *sEnd ? sEnd + 1 : sEnd;
		*sEnd = '\0';
		if(sEnd > sText && sEnd[-1] == '\r')
		{
			sEnd[-1] = '\0';
		}
		ShowLine(sText, pOptions);
		sText = sNext;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	OPTIONS Options;
	if(!ReadOptions(&Options))
	{
		printf("Displays the log of the kernel.\n\n"
			"log [/A] [/P] [text]\n\n"
			"  text  Only the lines with this text, like: log usb\n"
			"  /A    Also what applications have displayed\n"
			"  /P    The log of the time before the last restart, if the memory kept it\n");
		return 2;
	}
	KERNELLOGINFO Info;
	(void)Diagnostics::ReadLog(Options.uLog, 0, NULL, 0, &Info);
	if(!Info.uEnd)
	{
		printf("There is no such log.\n");
		return 1;
	}
	const uint uBytes = (uint)(Info.uEnd - Info.uFirst);
	char *pText = (char *)malloc(uBytes + 1);
	if(!pText)
	{
		printf("There is not enough memory.\n");
		return 1;
	}
	pText[Diagnostics::ReadLog(Options.uLog, Info.uFirst, pText, uBytes, &Info)] = '\0';
	ShowLines(pText, &Options);
	free(pText);
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
