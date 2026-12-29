////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CONSOLEATTACH_ENTRY_CPP_
#define _CONSOLEATTACH_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ConsoleAttach: tests attaching to a console that runs already, see HostedConsole.h, with other processes that it starts
        itself. Run it from a shell.
        CONSOLEATTACH              The tests.
        CONSOLEATTACH <what>       The other process: child, graphics, or "host <id>", which attaches and ends.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/Application/API.h"
#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/sprintf.H"

#define TIMEOUT			5000u		//For what has to come.
#define CHILD_EXIT		5
#define MAX_PROCESSES	64

static uint guTests;
static uint guFailed;
static PROCESSINFO gProcesses[MAX_PROCESSES];
static SCREENCELL gScreen[CONSOLE_MAX_CELLS];

#define CHECK(What)		Check((What), #What, __LINE__)

static void Check(bool bGood, const char *sWhat, int iLine)
{
	guTests++;
	if(!bGood)
	{
		guFailed++;
		printf("FAILED line %d: %s\n", iLine, sWhat);
	}
}

//NULL if the process is gone.
static const PROCESSINFO *Find(uint uId)
{
	const uint uCount = ListProcesses(gProcesses, MAX_PROCESSES);
	for(uint uProcess = 0; uProcess < uCount && uProcess < MAX_PROCESSES; uProcess++)
	{
		if(gProcesses[uProcess].uId == uId)
		{
			return &gProcesses[uProcess];
		}
	}
	return NULL;
}

static uint Host(uint uId)
{
	const PROCESSINFO *pInfo = Find(uId);
	return pInfo ? pInfo->uConsoleHost : 0;
}

static uint Flags(uint uId)
{
	const PROCESSINFO *pInfo = Find(uId);
	return pInfo ? pInfo->uConsoleFlags : 0;
}

//Waits until the screen of a hosted console has the text.
static bool WaitForText(uint uId, const char *sText)
{
	const size_t uLength = strlen(sText);
	for(uint uPassed = 0; uPassed < TIMEOUT; uPassed += 50)
	{
		SYSCONSOLEINFO Info;
		if(!HostedConsole::GetInfo(uId, &Info) || !HostedConsole::ReadLines(uId, Info.uTopLine, Info.uHeight, gScreen))
		{
			return false;
		}
		for(uint uCell = 0; uCell + uLength <= (uint)Info.uWidth * Info.uHeight; uCell++)
		{
			size_t uAt = 0;
			while(uAt < uLength && SCREENCELL_CHARACTER(gScreen[uCell + uAt]) == (byte)sText[uAt])
			{
				uAt++;
			}
			if(uAt == uLength)
			{
				return true;
			}
		}
		Sleep(50);
	}
	return false;
}

static bool SendCharacter(uint uId, uint uCharacter)
{
	KEYPRESS Key;
	memset(&Key, 0, sizeof(Key));
	Key.uCharacter = uCharacter;
	return HostedConsole::SendKey(uId, &Key);
}

//Prints every key that it gets, until "q".
static int Child(void)
{
	printf("ready\n");
	for(;;)
	{
		KEYPRESS Key;
		Keyboard::GetKey(&Key);
		if(Key.uCharacter == 'q')
		{
			return CHILD_EXIT;
		}
		if(Key.uCharacter)
		{
			printf("got %c\n", (char)Key.uCharacter);
		}
	}
}

//Waits in the background to start graphics, which only a host that attaches can let it do.
static int GraphicsChild(void)
{
	Sleep(500);
	if(Graphics::Start(640, 480))
	{
		Sleep(2000);
		Graphics::Stop();
	}
	printf("drawn\n");
	Keyboard::GetKey();
	return 0;
}

static void Test(void)
{
	const char *sPath = GetApplicationPath();
	const uint uMe = GetProcessId();
	uint uChild = 0, uId = 0, uOther = 0;
	int iExitCode = 0;
	SYSCONSOLEINFO Info;

	CHECK(!HostedConsole::Attach(uMe, &uId));
	CHECK(!HostedConsole::Attach(999999, &uId));
	CHECK(!HostedConsole::Detach(999999));

	CHECK(StartApplication(sPath, "child", &uChild) == PROCESS_EXITED);
	Sleep(500); //So that it waits for a key already.
	CHECK(Host(uChild) == 0);
	CHECK(Flags(uChild) == PROCESSCONSOLE_ATTACHABLE);
	CHECK(HostedConsole::Attach(uChild, &uId));
	CHECK(uId == uChild);
	CHECK(Host(uChild) == uMe);
	CHECK(Flags(uChild) == 0);
	CHECK(!HostedConsole::Attach(uChild, &uOther));
	CHECK(WaitForText(uId, "ready")); //What was there before.
	CHECK(SendCharacter(uId, 'a'));
	CHECK(WaitForText(uId, "got a"));

	CHECK(HostedConsole::Detach(uId));
	CHECK(Host(uChild) == 0);
	CHECK(Flags(uChild) == PROCESSCONSOLE_ATTACHABLE);
	CHECK(!SendCharacter(uId, 'x'));
	CHECK(!HostedConsole::GetInfo(uId, &Info) || Host(uChild) == 0);

	//A host that ends lets go.
	char sArguments[32];
	snprintf(sArguments, sizeof(sArguments), "host %u", uChild);
	CHECK(RunApplication(sPath, sArguments, &iExitCode) == PROCESS_EXITED && iExitCode == 0);
	Sleep(500);
	CHECK(Find(uChild) != NULL);
	CHECK(Host(uChild) == 0);
	CHECK(HostedConsole::Attach(uChild, &uId));
	CHECK(SendCharacter(uId, 'b'));
	CHECK(WaitForText(uId, "got b"));

	//The process ends while it is attached.
	CHECK(SendCharacter(uId, 'q'));
	Sleep(500);
	CHECK(Find(uChild) == NULL);
	CHECK(HostedConsole::GetInfo(uId, &Info) && Info.iExitCode == CHILD_EXIT);
	CHECK(HostedConsole::Detach(uId));
	CHECK(!HostedConsole::GetInfo(uId, &Info));

	CHECK(StartApplication(sPath, "child", &uChild) == PROCESS_EXITED);
	Sleep(300);
	CHECK(HostedConsole::Attach(uChild, &uId));
	CHECK(KillProcess(uChild));
	Sleep(500);
	CHECK(!HostedConsole::GetInfo(uId, &Info));

	//One that was started by its host can not be attached or detached.
	CHECK(HostedConsole::Start(sPath, "child", &uChild) == PROCESS_EXITED);
	CHECK(!HostedConsole::Attach(uChild, &uId));
	CHECK(!HostedConsole::Detach(uChild));
	CHECK(Host(uChild) == uMe);
	CHECK(KillProcess(uChild));
	Sleep(500);
	(void)KillProcess(uChild);

	CHECK(StartApplication(sPath, "graphics", &uChild) == PROCESS_EXITED);
	Sleep(1200);
	CHECK(Flags(uChild) == PROCESSCONSOLE_ATTACHABLE);
	CHECK(HostedConsole::Attach(uChild, &uId));
	Sleep(500);
	CHECK(Flags(uChild) == PROCESSCONSOLE_GRAPHICS);
	Sleep(2500);
	CHECK(WaitForText(uId, "drawn"));
	CHECK(KillProcess(uChild));
}

extern "C" int ApplicationMain(void)
{
	const char *sArguments = GetArguments();
	if(strcmp(sArguments, "child") == 0)
	{
		return Child();
	}
	if(strcmp(sArguments, "graphics") == 0)
	{
		return GraphicsChild();
	}
	if(strncmp(sArguments, "host ", 5) == 0)
	{
		uint uId = 0;
		return HostedConsole::Attach((uint)atoi(sArguments + 5), &uId) ? 0 : 1;
	}
	Test();
	printf("\nConsoleAttach: %u checks, %u failed.\n", guTests, guFailed);
	return guFailed ? 1 : 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
