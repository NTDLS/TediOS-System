////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MCPSERV_SYSTEMTOOLS_CPP_
#define _MCPSERV_SYSTEMTOOLS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Tools for the system as a whole, its processes, and consoles.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/Utf8.H"
#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/sprintf.H"
#include "Common/OS.h"

#include "Keys.h"
#include "Launcher.h"
#include "McpServer.h"
#include "Symbols.h"
#include "ToolCall.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define RESTART_DELAY		300			//Milliseconds.
#define MAX_CPUS			64
#define MAX_TRACE			48
#define DEFAULT_SECONDS		30
#define MAX_SECONDS			600
#define MAX_COLLECTED		(1024u * 1024)	//Of what a command prints. The middle goes when it is more.
#define KEPT_START			65536u
#define MAX_COLUMNS			132
#define CONSOLE_QUIET		150				//Milliseconds without a change: then it is done with the keys.
#define FORM_WAIT			4000

static bool Seconds(ToolCall *pCall, int iDefault, uint *pOut)
{
	const int iSeconds = pCall->Number("timeout_seconds", iDefault);
	if(iSeconds < 0 || iSeconds > MAX_SECONDS)
	{
		return pCall->Fail("timeout_seconds is 0 to %d.", MAX_SECONDS);
	}
	*pOut = (uint)iSeconds * 1000;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The system.

static bool SystemInfo(ToolCall *pCall)
{
	SYSCPUINFO Before[MAX_CPUS], After[MAX_CPUS];
	uint uCpus = GetCpuInfo(Before, MAX_CPUS);
	(void)Sleep(200);
	(void)GetCpuInfo(After, MAX_CPUS);
	const uint uUp = GetTickCount() / 1000;
	SystemDate Date;
	SystemTime Time;
	GetDate(&Date);
	GetTime(&Time);
	pCall->Print(OS_NAME " " OS_VERSION ", started with %s, up %u:%02u:%02u, clock %04d-%02d-%02d %02d:%02d:%02d\nCPUs: %u, busy", IsUefi() ? "UEFI" : "a BIOS",
		uUp / 3600, uUp / 60 % 60, uUp % 60, Date.Year, Date.Month, Date.Date, Time.Hour, Time.Minute, Time.Second, uCpus);
	uCpus = (uCpus < MAX_CPUS) ? uCpus : MAX_CPUS;
	for(uint uCpu = 0; uCpu < uCpus; uCpu++)
	{
		const uint uTime = (uint)(After[uCpu].uTime - Before[uCpu].uTime);
		const uint uIdle = (uint)(After[uCpu].uIdleTime - Before[uCpu].uIdleTime);
		pCall->Print(" %u%%", (uTime && uIdle < uTime) ? (uTime - uIdle) * 100 / uTime : 0);
	}
	SYSMEMORYINFO Memory;
	GetMemoryInfo(&Memory);
	pCall->Print("\nMemory: %llu MB, %llu MB free\n", Memory.Status.uBytesTotal >> 20, Memory.Status.uBytesFree >> 20);

	SYSDISKINFO Disks[26];
	const uint uDisks = FileSystem::ListDisks(Disks, 26);
	for(uint uDisk = 0; uDisk < uDisks && uDisk < 26; uDisk++)
	{
		pCall->Print("Disk %c: %llu MB, %llu MB free%s%s\n", Disks[uDisk].cLetter, Disks[uDisk].uCapacity >> 20, Disks[uDisk].uFree >> 20,
			Disks[uDisk].bReadOnly ? ", read-only" : "", (Disks[uDisk].cLetter == FileSystem::GetBootDisk()) ? ", started from it" : "");
	}
	SYSNETINFO Net;
	if(Network::GetInfo(&Net))
	{
		char sIp[IP_TEXT_SIZE], sGateway[IP_TEXT_SIZE];
		Network::FormatIp(Net.uIp, sIp);
		Network::FormatIp(Net.uGateway, sGateway);
		pCall->Print("Network: %s, %s, gateway %s, %u frames in, %u out\n", Net.sCard, sIp, sGateway, Net.uFramesIn, Net.uFramesOut);
	}
	SYSSCREENSTATE *pScreen = new SYSSCREENSTATE;
	memset(pScreen, 0, sizeof(*pScreen));
	(void)RemoteScreen::Capture(pScreen, NULL, 0, 0, NULL);
	pCall->Print("Screen: %u x %u %s\nDesktop: %s\n", pScreen->uWidth, pScreen->uHeight, pScreen->bText ? "characters (text mode)" : "pixels", Desktop::IsRunning() ? "yes" : "no");
	delete pScreen;
	KERNELLOGINFO Log;
	CRASHINFO *pCrash = new CRASHINFO;
	(void)Diagnostics::ReadLog(KERNELLOG_PREVIOUS, 0, NULL, 0, &Log);
	const uint uCrashes = Diagnostics::ListCrashes(pCrash, 1);
	pCall->Print("Crashed applications since the start: %u\n%s", uCrashes, !Log.uEnd ? "" : Log.bCrashed
		? "The kernel crashed before the last restart: read_kernel_log with log=previous says why.\n" : "There is a kernel log of before the last restart.\n");
	delete pCrash;

	DRIVERLISTITEM *pDrivers = new DRIVERLISTITEM[64];
	const uint uDrivers = ListDrivers(pDrivers, 64);
	for(uint uDriver = 0; uDriver < uDrivers && uDriver < 64; uDriver++)
	{
		const DRIVERLISTITEM &Driver = pDrivers[uDriver];
		if(Driver.uState != DRIVERSTATE_UNUSED)
		{
			pCall->Print("Driver %s (%s): %s\n", Driver.sName, Driver.sTitle,
				(Driver.uState == DRIVERSTATE_STARTED) ? "runs" : (Driver.uState == DRIVERSTATE_FAILED) ? "its device did not work" : "could not be loaded");
		}
	}
	delete[] pDrivers;
	return true;
}

static bool ListConnections(ToolCall *pCall)
{
	static const char * const gStates[] = { "?", "udp", "listening", "connecting", "connected", "closing" };
	const uint uRoom = Network::ListConnections(NULL, 0) + 32;
	NETCONNECTIONINFO *pItems = new NETCONNECTIONINFO[uRoom];
	const uint uCount = Network::ListConnections(pItems, uRoom);
	for(uint uItem = 0; uItem < uCount && uItem < uRoom; uItem++)
	{
		char sIp[IP_TEXT_SIZE], sPath[PROCESSINFO_PATH] = "";
		Network::FormatIp(pItems[uItem].uRemoteIp, sIp);
		(void)Symbols::FindProcessPath(pItems[uItem].uProcess, sPath);
		pCall->Print("port %u %s", pItems[uItem].uLocalPort, gStates[(pItems[uItem].uState <= NETSTATE_CLOSING) ? pItems[uItem].uState : 0]);
		if(pItems[uItem].uRemoteIp)
		{
			pCall->Print(" %s:%u", sIp, pItems[uItem].uRemotePort);
		}
		pCall->Print(" process %u %s\n", pItems[uItem].uProcess, sPath);
	}
	if(!uCount)
	{
		pCall->Print("None.\n");
	}
	delete[] pItems;
	return true;
}

//After the answer has gone.
static int PowerThread(void *pArgument)
{
	(void)Sleep(700);
	switch((uint)(uintptr_t)pArgument)
	{
		case 0: ShutDown(true); break;
		case 1: ShutDown(false); break;
		case 2: Reboot(); break;
		default: Diagnostics::CrashKernel("Asked for by the tool power of McpServ"); break;
	}
	return 0;
}

static bool Power(ToolCall *pCall)
{
	static const char * const gActions[] = { "restart", "shut_down", "restart_now", "crash_kernel" };
	const char *sAction = pCall->Text("action");
	uint uAction = 0, uThread;
	while(strcmp(gActions[uAction], sAction) != 0)
	{
		uAction++;
	}
	if(!CreateThread(PowerThread, (void *)(uintptr_t)uAction, &uThread))
	{
		return pCall->Fail("There is not enough memory.");
	}
	pCall->Print((uAction == 1) ? "It shuts down now." : "It goes down now. This server is only there again afterwards if System\\Startup.yaml starts it.");
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Processes.

static bool ListAllProcesses(ToolCall *pCall)
{
	const int iTime = pCall->Number("sample_ms", 300);
	const uint uSample = (iTime < 0) ? 0 : (iTime > 10000) ? 10000 : (uint)iTime;
	const uint uRoom = ListProcesses(NULL, 0) + 32;
	PROCESSINFO *pBefore = new PROCESSINFO[uRoom];
	PROCESSINFO *pAfter = new PROCESSINFO[uRoom];
	uint uBefore = ListProcesses(pBefore, uRoom);
	const uint uStart = GetTickCount();
	(void)Sleep(uSample);
	uint uAfter = ListProcesses(pAfter, uRoom);
	const uint uPassed = GetTickCount() - uStart;
	uBefore = (uBefore < uRoom) ? uBefore : uRoom;
	uAfter = (uAfter < uRoom) ? uAfter : uRoom;
	pCall->Print("   id parent state    cpu%%  cpu ms threads memory KB path\n");
	for(uint uProcess = 0; uProcess < uAfter; uProcess++)
	{
		const PROCESSINFO &Info = pAfter[uProcess];
		ui64 uUsed = 0;
		for(uint uOld = 0; uOld < uBefore; uOld++)
		{
			uUsed = (pBefore[uOld].uId == Info.uId) ? Info.uCpuTime - pBefore[uOld].uCpuTime : uUsed;
		}
		pCall->Print("%5u %6u %-8s %4u %7llu %7u %9llu %s%s\n", Info.uId, Info.uParentId, (Info.uState == PROCESSSTATE_RUNNING) ? "running" : (Info.uState == PROCESSSTATE_READY) ? "ready" : "idle",
			uPassed ? (uint)(uUsed * 100 / uPassed) : 0, Info.uCpuTime, Info.uThreads, Info.uMemory / 1024, Info.sPath, (Info.uId == GetProcessId()) ? "  (this server)" : "");
	}
	pCall->Print("100%% is one CPU.\n");
	delete[] pBefore;
	delete[] pAfter;
	return true;
}

static void PrintTrace(ToolCall *pCall, const THREADINFO &Thread)
{
	ui64 uTrace[MAX_TRACE];
	const uint uCount = Diagnostics::TraceThread(Thread.uId, uTrace, MAX_TRACE);
	for(uint uFrame = 0; uFrame < uCount && uFrame < MAX_TRACE; uFrame++)
	{
		pCall->Print("      %s\n", Symbols::Describe(Thread.uProcess, uTrace[uFrame]).Text());
	}
	if(!uCount)
	{
		pCall->Print("      (it runs right now)\n");
	}
}

static bool ListAllThreads(ToolCall *pCall)
{
	static const char * const gStates[] = { "?", "ready", "running", "waiting", "ended" };
	const int iProcess = pCall->Number("process", -1);
	const int iThread = pCall->Number("thread", -1);
	const bool bStacks = pCall->Bool("stacks", iThread >= 0);
	const uint uRoom = Diagnostics::ListThreads(NULL, 0) + 32;
	THREADINFO *pThreads = new THREADINFO[uRoom];
	const uint uCount = Diagnostics::ListThreads(pThreads, uRoom);
	uint uShown = 0;
	for(uint uIndex = 0; uIndex < uCount && uIndex < uRoom; uIndex++)
	{
		const THREADINFO &Thread = pThreads[uIndex];
		if((iProcess >= 0 && Thread.uProcess != (uint)iProcess) || (iThread >= 0 && Thread.uId != (uint)iThread))
		{
			continue;
		}
		uShown++;
		char sPath[PROCESSINFO_PATH] = "kernel";
		if(Thread.uProcess)
		{
			(void)Symbols::FindProcessPath(Thread.uProcess, sPath);
		}
		pCall->Print("thread %u of process %u %s %s: %s, cpu %u, %llu ms", Thread.uId, Thread.uProcess, sPath + LastIndexOf(sPath, '\\') + 1, Thread.sName,
			gStates[(Thread.uState <= THREADSTATE_ENDED) ? Thread.uState : 0], Thread.uCpu, Thread.uCpuTime);
		if(Thread.uQueue)
		{
			pCall->Print(", waits for %s", Symbols::Describe(0, Thread.uQueue).Text());
			if(Thread.bTimed)
			{
				pCall->Print(" for %d ms more", Thread.iTimeLeft);
			}
		}
		if(Thread.uMutexes)
		{
			pCall->Print(", has %u mutexes of the kernel", Thread.uMutexes);
		}
		pCall->Print("\n");
		if(bStacks)
		{
			PrintTrace(pCall, Thread);
		}
	}
	delete[] pThreads;
	return uShown ? true : pCall->Fail("There is no such thread or process.");
}

//After the answer is sent.
static int RestartThread(void *pArgument)
{
	(void)pArgument;
	(void)Sleep(RESTART_DELAY);
	Exit(RESTART_CODE);
	return 0;
}

static bool KillOne(ToolCall *pCall)
{
	const uint uProcess = (uint)pCall->Number("process", 0);
	if(uProcess == GetProcessId())
	{
		uint uThread;
		(void)CreateThread(RestartThread, NULL, &uThread);
		pCall->Print("That is this server. It starts again from its file, and is back in 2 seconds.");
		return true;
	}
	char sPath[PROCESSINFO_PATH] = "";
	const bool bThere = Symbols::FindProcessPath(uProcess, sPath);
	if(!KillProcess(uProcess))
	{
		return bThere ? pCall->Fail("Process %u, %s, could not be terminated.", uProcess, sPath) : pCall->Fail("There is no process %u.", uProcess);
	}
	for(uint uTry = 0; uTry < 40 && Symbols::FindProcessPath(uProcess, sPath); uTry++)
	{
		(void)Sleep(50);
	}
	pCall->Print("%s %s", *sPath ? sPath : "The console", !Symbols::FindProcessPath(uProcess, sPath) ? "was terminated." : "was told to end, but it still waits in the kernel.");
	return true;
}

//The text that a command prints, without its middle when it is too long.
static void Collect(TextBuffer *pText, const char *pNew, uint uBytes, uint *pLost)
{
	pText->Add(pNew, uBytes);
	if(pText->Length() > MAX_COLLECTED)
	{
		const uint uCut = (MAX_COLLECTED - KEPT_START) / 2;
		memmove(pText->Data() + KEPT_START, pText->Data() + KEPT_START + uCut, pText->Length() - KEPT_START - uCut);
		pText->Cut(pText->Length() - uCut);
		*pLost += uCut;
	}
}

static bool RunCommand(ToolCall *pCall)
{
	uint uTimeout;
	char sDirectory[APPLICATION_MAX_PATH] = "";
	if(!Seconds(pCall, DEFAULT_SECONDS, &uTimeout) || (pCall->Has("directory") && !pCall->Path("directory", sDirectory)))
	{
		return false;
	}
	const char *sInput = pCall->Text("input");
	PipedProcess Process;
	const uint uStart = GetTickCount();
	if(!Launcher::StartCommand(pCall, &Process, pCall->CleanText("command"), sDirectory, sInput))
	{
		return false;
	}
	TextBuffer Text;
	char sPart[4096];
	uint uLost = 0;
	bool bInTime = true;
	for(;;)
	{
		const uint uPassed = GetTickCount() - uStart;
		const uint uBytes = Process.Read(sPart, sizeof(sPart), (uPassed < uTimeout) ? uTimeout - uPassed : 0);
		if(uBytes == PIPE_TIMEOUT || uBytes == PIPE_ERROR || uBytes == 0)
		{
			bInTime = uBytes != PIPE_TIMEOUT;
			break;
		}
		Collect(&Text, sPart, uBytes, &uLost);
		if(GetTickCount() - uStart >= uTimeout)
		{
			bInTime = false;
			break;
		}
	}
	int iExitCode = 0;
	const uint uResult = Process.Close(&iExitCode);
	pCall->AddOutput(Text.Text(), Text.Length());
	pCall->Print("%s", (Text.Length() && Text.Text()[Text.Length() - 1] != '\n') ? "\n" : "");
	if(uLost)
	{
		pCall->Print("[%u characters of the middle were left out]\n", uLost);
	}
	if(!bInTime)
	{
		return pCall->Fail("[It still ran after %u seconds, and was terminated. printf() of the C library keeps text until fflush() when it writes to a pipe, that is lost then. Use a larger timeout_seconds, or console_start for what does not end.]", uTimeout / 1000);
	}
	pCall->Print("[%s %d, %u ms]", (uResult == PROCESS_CRASHED) ? "crashed, see list_crashes. Exit code" : "exit code", iExitCode, GetTickCount() - uStart);
	return true;
}

static bool StartOne(ToolCall *pCall)
{
	char sPath[APPLICATION_MAX_PATH], sDirectory[APPLICATION_MAX_PATH] = "";
	if(pCall->Has("directory") && !pCall->Path("directory", sDirectory))
	{
		return false;
	}
	if(!Launcher::Find(pCall, pCall->CleanText("application"), sDirectory, sPath))
	{
		return false;
	}
	uint uId;
	const uint uResult = Launcher::Start(sPath, pCall->CleanText("arguments"), sDirectory, &uId);
	if(uResult != PROCESS_EXITED)
	{
		return pCall->Fail("%s %s.", sPath, StartErrorText(uResult));
	}
	pCall->Print("Process %u: %s\n", uId, sPath);
	const bool bForms = IsFormApplication(sPath);
	if(!Desktop::IsRunning() || pCall->Bool("full_screen"))
	{
		(void)ShowProcess(uId);		//One that needs the screen waits for this, also the desktop itself.
	}
	if(!bForms)
	{
		return true;
	}
	const uint uStart = GetTickCount();
	char sStill[PROCESSINFO_PATH];
	while(GetTickCount() - uStart < FORM_WAIT)
	{
		SYSFORMINFO *pForms = new SYSFORMINFO[128];
		const uint uForms = Desktop::List(pForms, 128);
		bool bFound = false;
		for(uint uForm = 0; uForm < uForms && uForm < 128; uForm++)
		{
			if(pForms[uForm].uProcessId == uId && pForms[uForm].uState != FORMSTATE_HIDDEN)
			{
				pCall->Print("form %u \"%s\"\n", pForms[uForm].uForm, pForms[uForm].sTitle);
				bFound = true;
			}
		}
		delete[] pForms;
		if(bFound)
		{
			return true;
		}
		if(!Symbols::FindProcessPath(uId, sStill))
		{
			pCall->Print("It has exited already. See list_crashes if it should not have.\n");
			return true;
		}
		(void)Sleep(50);
	}
	pCall->Print(Desktop::IsRunning() ? "It has no form yet.\n" : "It has forms, but there is no desktop: start_application with explore and the argument /desktop starts it.\n");
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Consoles.

//Its last lines, up to where something is. False if it is gone.
static bool PrintConsole(ToolCall *pCall, uint uId, uint uLines)
{
	SYSCONSOLEINFO Info;
	if(!HostedConsole::GetInfo(uId, &Info))
	{
		return pCall->Fail("Process %u has no console. list_processes shows what runs.", uId);
	}
	const uint uEnd = Info.uTopLine + Info.uHeight;
	uint uFirst = (uEnd - Info.uFirstLine > uLines) ? uEnd - uLines : Info.uFirstLine;
	SCREENCELL *pCells = new SCREENCELL[Info.uWidth];
	char *sLine = new char[Info.uWidth * UTF8_MAX_BYTES + 1];
	uint uEmpty = 0;
	for(uint uLine = uFirst; uLine < uEnd; uLine++)
	{
		if(!HostedConsole::ReadLines(uId, uLine, 1, pCells))
		{
			break;
		}
		uint uLength = 0;	//In bytes, without the spaces at the end.
		uint uBytes = 0;
		for(uint uColumn = 0; uColumn < Info.uWidth; uColumn++)
		{
			const uint c = SCREENCELL_CHARACTER(pCells[uColumn]);
			uBytes += Utf8Encode(c ? c : ' ', sLine + uBytes);
			uLength = (c && c != ' ') ? uBytes : uLength;
		}
		sLine[uLength] = '\0';
		if(!uLength)
		{
			uEmpty++;
			continue;
		}
		for(; uEmpty; uEmpty--)
		{
			pCall->AddText("\n");
		}
		pCall->AddText(sLine);
		pCall->AddText("\n");
	}
	delete[] pCells;
	delete[] sLine;
	if(Info.uResult != PROCESS_RUNNING)
	{
		pCall->Print("[the process has ended with exit code %d]", Info.iExitCode);
	}
	else{
		pCall->Print("[runs%s, cursor at column %u of line %u of %u]", Info.bGraphics ? " and uses graphics" : "", Info.uX + 1, Info.uY + 1, Info.uHeight);
	}
	return true;
}

//Until nothing has changed for a moment.
static void WaitQuiet(uint uId, uint uTimeout)
{
	SYSCONSOLEINFO Info;
	const uint uStart = GetTickCount();
	while(HostedConsole::GetInfo(uId, &Info) && Info.uResult == PROCESS_RUNNING && GetTickCount() - uStart < uTimeout
		&& HostedConsole::WaitForChange(uId, CONSOLE_QUIET))
	{
	}
}

static bool ConsoleStart(ToolCall *pCall)
{
	char sPath[APPLICATION_MAX_PATH], sDirectory[APPLICATION_MAX_PATH] = "";
	const int iColumns = pCall->Number("columns", 120), iLines = pCall->Number("lines", 40);
	if(pCall->Has("directory") && !pCall->Path("directory", sDirectory))
	{
		return false;
	}
	if(iColumns < 20 || iLines < 5 || iColumns > MAX_COLUMNS || iColumns * iLines > (int)CONSOLE_MAX_CELLS)
	{
		return pCall->Fail("columns is 20 to %d, lines at least 5, and both together at most %d characters.", MAX_COLUMNS, CONSOLE_MAX_CELLS);
	}
	const char *sApplication = pCall->CleanText("application", "Shell");
	if(!Launcher::Find(pCall, sApplication, sDirectory, sPath))
	{
		return false;
	}
	uint uId;
	const uint uResult = Launcher::StartConsole(sPath, pCall->CleanText("arguments", (strcmpi(sApplication, "Shell") == 0) ? "NOSTARTUP" : ""), sDirectory,
		(uint)iColumns, (uint)iLines, &uId);
	if(uResult != PROCESS_EXITED)
	{
		return pCall->Fail("%s %s.", sPath, StartErrorText(uResult));
	}
	pCall->Print("Console %u:\n", uId);
	WaitQuiet(uId, 2000);
	return PrintConsole(pCall, uId, (uint)iLines);
}

static bool ConsoleRead(ToolCall *pCall)
{
	const uint uId = (uint)pCall->Number("console", 0);
	const int iLines = pCall->Number("lines", 60);
	return PrintConsole(pCall, uId, (iLines < 1) ? 1 : (uint)iLines);
}

static bool ConsoleType(ToolCall *pCall)
{
	const uint uId = (uint)pCall->Number("console", 0);
	const int iWait = pCall->Number("wait_ms", 2000);
	SYSCONSOLEINFO Info;
	KEYPRESS Key;
	if(!HostedConsole::GetInfo(uId, &Info))
	{
		return pCall->Fail("There is no console %u. console_start makes one.", uId);
	}
	const char *sTyped = pCall->CleanText("text");
	for(uint uByte = 0; sTyped[uByte];)
	{
		const uint uCharacter = Utf8Next(sTyped, &uByte);
		const bool bKnown = (uCharacter == '\n') ? Keys::Parse("Enter", &Key) : (uCharacter == '\t') ? Keys::Parse("Tab", &Key) : Keys::OfCharacter(uCharacter, &Key);
		if(bKnown && !HostedConsole::SendKey(uId, &Key))
		{
			return pCall->Fail("Console %u does not take keys: it belongs to another application, or its process has ended.", uId);
		}
	}
	const DataNode *pKeys = pCall->List("keys");
	for(const DataNode *pKey = pKeys ? pKeys->First() : NULL; pKey; pKey = pKey->Next())
	{
		if(!Keys::Parse(pKey->Text() ? pKey->Text() : "", &Key))
		{
			return pCall->Fail("There is no key \"%s\". Keys are " KEY_NAMES ".", pKey->Text() ? pKey->Text() : "");
		}
		const bool bBreak = Key.uKey == KEY_C && Key.uModifiers == KEYMOD_CTRL;
		if(!(bBreak ? HostedConsole::Break(uId) : HostedConsole::SendKey(uId, &Key)))
		{
			return pCall->Fail("Console %u does not take keys.", uId);
		}
	}
	WaitQuiet(uId, (iWait < 0) ? 0 : (uint)iWait);
	return PrintConsole(pCall, uId, Info.uHeight);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define END					{ NULL, PARAMETER_TEXT, false, NULL, NULL }

static const TOOLPARAMETER gNoParameters[] = { END };

static const TOOLPARAMETER gPowerParameters[] = {
	{ "action", PARAMETER_TEXT, true, "restart and shut_down ask the forms to close first. restart_now does not. crash_kernel makes a blue screen, to test that.",
		"restart|shut_down|restart_now|crash_kernel" }, END };

static const TOOLPARAMETER gProcessesParameters[] = {
	{ "sample_ms", PARAMETER_NUMBER, false, "How long to measure cpu%. Default 300.", NULL }, END };

static const TOOLPARAMETER gThreadsParameters[] = {
	{ "process", PARAMETER_NUMBER, false, "Only of this process. 0 is the kernel.", NULL },
	{ "thread", PARAMETER_NUMBER, false, "Only this thread, with its stack.", NULL },
	{ "stacks", PARAMETER_BOOL, false, "Also the call stack of each: first in the kernel, then in the process, with function names. Default false.", NULL }, END };

static const TOOLPARAMETER gKillParameters[] = { { "process", PARAMETER_NUMBER, true, "Its id.", NULL }, END };

static const TOOLPARAMETER gRunParameters[] = {
	{ "command", PARAMETER_TEXT, true, "Like in the shell: dir /s C:\\Projects, or g++ Main.cpp -o Main.bxe, or a & b.", NULL },
	{ "directory", PARAMETER_TEXT, false, "Where to run it, like C:\\Projects.", NULL },
	{ "input", PARAMETER_TEXT, false, "Text for what the command reads.", NULL },
	{ "timeout_seconds", PARAMETER_NUMBER, false, "It is terminated after this. Default 30, at most 600.", NULL }, END };

static const TOOLPARAMETER gStartParameters[] = {
	{ "application", PARAMETER_TEXT, true, "A name in PATH like Notepad, or a path of a .bxe.", NULL },
	{ "arguments", PARAMETER_TEXT, false, "One text, with \" around words that have spaces.", NULL },
	{ "directory", PARAMETER_TEXT, false, "Where it starts.", NULL },
	{ "full_screen", PARAMETER_BOOL, false, "For a game that draws on the whole screen without forms: display it now. Alt+F1 goes to the shell. Default false.", NULL }, END };

static const TOOLPARAMETER gConsoleStartParameters[] = {
	{ "application", PARAMETER_TEXT, false, "A name or a path. Default Shell.", NULL },
	{ "arguments", PARAMETER_TEXT, false, "For the application.", NULL },
	{ "directory", PARAMETER_TEXT, false, "Where it starts.", NULL },
	{ "columns", PARAMETER_NUMBER, false, "Default 120.", NULL },
	{ "lines", PARAMETER_NUMBER, false, "Default 40.", NULL }, END };

static const TOOLPARAMETER gConsoleReadParameters[] = {
	{ "console", PARAMETER_NUMBER, true, "The id of its process.", NULL },
	{ "lines", PARAMETER_NUMBER, false, "The last this many lines, also those that scrolled away. Default 60, at most 500 are kept.", NULL }, END };

static const TOOLPARAMETER gConsoleTypeParameters[] = {
	{ "console", PARAMETER_NUMBER, true, "The id from console_start.", NULL },
	{ "text", PARAMETER_TEXT, false, "\\n is Enter.", NULL },
	{ "keys", PARAMETER_TEXTS, false, "Keys after the text: " KEY_NAMES ". Ctrl+C stops what runs.", NULL },
	{ "wait_ms", PARAMETER_NUMBER, false, "Answer when the console has been quiet, or after this. Default 2000.", NULL }, END };

static const TOOL gTools[] = {
	{ "system_info", TOOL_READS, "Overview of the system: version, uptime, CPU load, memory, disks, network, screen, drivers, crashes. A good first call.", gNoParameters, SystemInfo },
	{ "list_processes", TOOL_READS, "All processes: id, parent, CPU use, threads, memory, path.", gProcessesParameters, ListAllProcesses },
	{ "list_threads", TOOL_READS, "Threads of a process, the kernel or everything: state, what they wait for and, with stacks, their call stacks. Use this to find out where "
		"something hangs. Nothing is stopped for it.", gThreadsParameters, ListAllThreads },
	{ "list_connections", TOOL_READS, "TCP and UDP ports and connections, with their processes.", gNoParameters, ListConnections },
	{ "run_command", TOOL_DESTROYS, "Runs a command of the shell, waits for it, and returns its text and exit code. For everything that ends by itself: compilers, git, copy, del.",
		gRunParameters, RunCommand },
	{ "start_application", 0, "Starts an application and does not wait for it. Returns the process id, and its form if it has one.", gStartParameters, StartOne },
	{ "kill_process", TOOL_DESTROYS, "Terminates a process at once, without saving. form_action close asks it instead. For this server itself: it starts again, to try a new version of C:\\Services\\McpServ.bxe.", gKillParameters, KillOne },
	{ "console_start", 0, "Starts an application in a text console that stays open, for what is interactive or does not end. Works without a desktop.", gConsoleStartParameters,
		ConsoleStart },
	{ "console_type", 0, "Types into a console of console_start, and returns its screen afterwards.", gConsoleTypeParameters, ConsoleType },
	{ "console_read", TOOL_READS, "The text in the console of a process, also of one that somebody else started.", gConsoleReadParameters, ConsoleRead },
	{ "power", TOOL_DESTROYS, "Restarts, shuts down or crashes the whole system.", gPowerParameters, Power }
};

extern const TOOLLIST gSystemTools = TOOL_LIST(gTools);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
