////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MCPSERV_DEBUGTOOLS_CPP_
#define _MCPSERV_DEBUGTOOLS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Tools for the debugger, which is that of Visual Dev: see Common/Debugger.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/sprintf.H"

#include "DebugSession.h"
#include "Launcher.h"
#include "Symbols.h"
#include "ToolCall.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define START_TIME			15000		//Milliseconds.
#define DEFAULT_WAIT		10
#define MAX_WAIT			600
#define DEFAULT_FRAMES		20
#define MAX_CHILDREN		100
#define SOURCE_LINES		3			//Before and after the line.
#define MAX_SOURCE			(4ull * 1024 * 1024)

//The debugger as long as this is there.
class Target {
public:
	Target(void) { this->pDebugger = DebugSession::Lock(); }
	~Target(void) { DebugSession::Unlock(); }
	Debugger *operator->(void) const { return this->pDebugger; }
	Debugger *Get(void) const { return this->pDebugger; }

private:
	Target(const Target &);
	Target &operator=(const Target &);

	Debugger *pDebugger;
};

static bool NotStopped(ToolCall *pCall, const Debugger *pDebugger)
{
	return pDebugger->State() == DEBUG_NONE ? pCall->Fail("Nothing is debugged. debug_start starts or attaches.")
		: pCall->Fail("%s runs. debug_break stops it, or debug_continue with a breakpoint.", pDebugger->Path().Text());
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//What it is doing.

static void PrintSource(ToolCall *pCall, const char *sPath, uint uLine)
{
	File Source;
	if(!Source.Open(sPath, FILE_READ | FILE_SHARED) || Source.Size() > MAX_SOURCE)
	{
		return;
	}
	const uint uSize = (uint)Source.Size();
	char *pText = (char *)malloc(uSize + 1);
	if(pText && Source.Read(pText, uSize) == uSize)
	{
		uint uAt = 1;
		pText[uSize] = '\0';
		for(const char *pLine = pText; *pLine && uAt <= uLine + SOURCE_LINES; uAt++)
		{
			const int iEnd = IndexOf(pLine, '\n');
			uint uLength = (iEnd < 0) ? strlen(pLine) : (uint)iEnd;
			if(uAt + SOURCE_LINES >= uLine)
			{
				pCall->Print("%s%5u  ", (uAt == uLine) ? ">" : " ", uAt);
				pCall->AddUTF8(pLine, (uLength && pLine[uLength - 1] == '\r') ? uLength - 1 : uLength);
				pCall->AddUTF8("\n", 1);
			}
			pLine += uLength + ((iEnd < 0) ? 0 : 1);
		}
	}
	free(pText);
}

static void PrintFrame(ToolCall *pCall, uint uIndex, const STACKFRAME &Frame)
{
	pCall->Print("%2u  %s", uIndex, Frame.Function.IsEmpty() ? "?" : Frame.Function.Text());
	if(Frame.uLine)
	{
		pCall->Print("  %s:%u", Frame.Path.Text(), Frame.uLine);
	}
	else{
		pCall->Print("+0x%X  0x%llX", Frame.uOffset, Frame.uAddress);
	}
	pCall->Print("%s%s\n", Frame.Module.IsEmpty() ? "" : "  in ", Frame.Module.Text());
}

static void PrintValue(ToolCall *pCall, ValueReader *pReader, const DEBUGVALUE &Value, const char *sBefore)
{
	const String Text = Value.Error.IsEmpty() ? pReader->Format(Value) : String("[") + Value.Error + "]";
	pCall->Print("%s%s %s = ", sBefore, Value.TypeName.Text(), Value.Name.Text());
	pCall->AddText(Text.Text());
	pCall->AddText("\n");
}

static void PrintState(ToolCall *pCall, Debugger *pDebugger, uint uFrames)
{
	const String Messages = pDebugger->TakeMessages();
	pCall->AddText(Messages.Text());
	switch(pDebugger->State())
	{
		case DEBUG_NONE:
			pCall->Print("[nothing is debugged now]");
			return;
		case DEBUG_STARTING:
			pCall->Print("[waits until %s is started]", pDebugger->Path().Text());
			return;
		case DEBUG_RUNNING:
			pCall->Print("[%s runs]", pDebugger->Path().Text());
			return;
		default:
			break;
	}
	const List<STACKFRAME> Frames = pDebugger->CallStack(pDebugger->Thread());
	pCall->Print("Stopped, thread %u%s\n", pDebugger->Thread(), pDebugger->HasCrashed() ? ", crashed: it ends when it continues" : "");
	for(uint uFrame = 0; uFrame < Frames.Count() && uFrame < uFrames; uFrame++)
	{
		PrintFrame(pCall, uFrame, Frames[uFrame]);
	}
	if(!Frames.Count())
	{
		return;
	}
	if(Frames[0].uLine)
	{
		PrintSource(pCall, Frames[0].Path.Text(), Frames[0].uLine);
	}
	if(Frames[0].pFunction)
	{
		ValueReader Reader(pDebugger, &Frames[0]);
		const List<DEBUGVALUE> Locals = Reader.Locals();
		for(uint uLocal = 0; uLocal < Locals.Count(); uLocal++)
		{
			PrintValue(pCall, &Reader, Locals[uLocal], uLocal ? "  " : "Variables:\n  ");
		}
	}
}

static void PrintBreakpoints(ToolCall *pCall, const Debugger *pDebugger)
{
	for(uint uIndex = 0; uIndex < pDebugger->BreakpointCount(); uIndex++)
	{
		const BREAKPOINT &Breakpoint = pDebugger->BreakpointAt(uIndex);
		if(Breakpoint.Function.IsEmpty())
		{
			pCall->Print("breakpoint %s:%u%s\n", Breakpoint.Path.Text(), Breakpoint.uLine, Breakpoint.bPlaced ? "" : " (no code for it)");
		}
		else{
			pCall->Print("breakpoint %s%s\n", Breakpoint.Function.Text(), Breakpoint.bPlaced ? "" : " (not found)");
		}
	}
	if(!pDebugger->BreakpointCount())
	{
		pCall->Print("No breakpoints.\n");
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//"C:\Projects\Main.cpp:12". False if it is a function or an address.
static bool SplitLine(const char *sPlace, String *pPath, uint *pLine)
{
	const int iColon = LastIndexOf(sPlace, ':');
	ui64 uLine;
	if(iColon < 3 || !ParseNumber(sPlace + iColon + 1, &uLine))
	{
		return false;
	}
	char sPath[APPLICATION_MAX_PATH], sFull[APPLICATION_MAX_PATH];
	strncpy(sPath, String(sPlace, (uint)iColon).Text(), sizeof(sPath) - 1);
	sPath[sizeof(sPath) - 1] = '\0';
	for(char *pChar = sPath; *pChar; pChar++)
	{
		*pChar = (*pChar == '/') ? '\\' : *pChar;
	}
	*pPath = FullPath(sPath, sFull) ? sFull : sPath;
	*pLine = (uint)uLine;
	return true;
}

static void SetBreakpoints(Debugger *pDebugger, const DataNode *pPlaces, bool bSet)
{
	for(const DataNode *pPlace = pPlaces ? pPlaces->First() : NULL; pPlace; pPlace = pPlace->Next())
	{
		String Path;
		uint uLine;
		const char *sPlace = pPlace->Text() ? pPlace->Text() : "";
		if(!SplitLine(sPlace, &Path, &uLine))
		{
			pDebugger->SetFunctionBreakpoint(sPlace, bSet);
		}
		else if(pDebugger->HasBreakpoint(Path.Text(), uLine) != bSet)
		{
			pDebugger->ToggleBreakpoint(Path.Text(), uLine);
		}
	}
}

static uint WaitTime(ToolCall *pCall)
{
	const int iSeconds = pCall->Number("wait_seconds", DEFAULT_WAIT);
	return (uint)((iSeconds < 0) ? 0 : (iSeconds > MAX_WAIT) ? MAX_WAIT : iSeconds) * 1000;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool DebugStart(ToolCall *pCall)
{
	const bool bAttach = pCall->Has("process");
	if(bAttach == pCall->Has("application"))
	{
		return pCall->Fail("Give application to start one, or process to attach to one that runs.");
	}
	char sPath[APPLICATION_MAX_PATH], sDirectory[APPLICATION_MAX_PATH] = "";
	if(pCall->Has("directory") && !pCall->Path("directory", sDirectory))
	{
		return false;
	}
	if(!bAttach && !Launcher::Find(pCall, pCall->CleanText("application"), sDirectory, sPath))
	{
		return false;
	}
	{
		Target Now;
		if(Now->State() != DEBUG_NONE)
		{
			return pCall->Fail("%s is debugged already. debug_end ends that.", Now->Path().Text());
		}
		(void)Now->TakeMessages();
		SetBreakpoints(Now.Get(), pCall->List("breakpoints"), true);
		if(bAttach)
		{
			const uint uProcess = (uint)pCall->Number("process", 0);
			if(uProcess == GetProcessId() || !Now->Attach(uProcess))
			{
				return pCall->Fail("Process %u can not be debugged: it is not there, is debugged already, or is this server.", uProcess);
			}
			pCall->Print("Attached to %s, which goes on running.\n", Now->Path().Text());
		}
		else if(!Now->Start(sPath, pCall->Bool("stop_at_main", true) ? DEBUG_STEP_INTO : DEBUG_GO))
		{
			return pCall->Fail("The kernel has no more room for a debugger.");
		}
	}
	if(!bAttach)
	{
		uint uId;
		const bool bForms = IsFormApplication(sPath);
		const char *sArguments = pCall->CleanText("arguments");
		const uint uResult = bForms ? Launcher::Start(sPath, sArguments, sDirectory, &uId) : Launcher::StartConsole(sPath, sArguments, sDirectory, 120, 40, &uId);
		if(uResult != PROCESS_EXITED)
		{
			Target Now;
			Now->Stop();
			return pCall->Fail("%s %s.", sPath, StartErrorText(uResult));
		}
		pCall->Print(bForms ? "Process %u.\n" : "Process %u. console_read has its text.\n", uId);
		if(pCall->Bool("stop_at_main", true) || pCall->Has("breakpoints"))
		{
			(void)DebugSession::WaitStopped(pCall->Bool("stop_at_main", true) ? START_TIME : 1000);
		}
		else{
			(void)Sleep(200);
		}
	}
	Target Now;
	PrintBreakpoints(pCall, Now.Get());
	PrintState(pCall, Now.Get(), DEFAULT_FRAMES);
	return true;
}

static bool DebugBreakpoints(ToolCall *pCall)
{
	Target Now;
	if(pCall->Bool("clear_all"))
	{
		Now->RemoveBreakpoints();
	}
	SetBreakpoints(Now.Get(), pCall->List("clear"), false);
	SetBreakpoints(Now.Get(), pCall->List("set"), true);
	PrintBreakpoints(pCall, Now.Get());
	return true;
}

static bool DebugContinue(ToolCall *pCall)
{
	const char *sHow = pCall->Text("how", "go");
	const uint uWait = WaitTime(pCall);
	{
		Target Now;
		if(Now->State() != DEBUG_STOPPED)
		{
			return NotStopped(pCall, Now.Get());
		}
		if(strcmp(sHow, "to") == 0)
		{
			String Path;
			uint uLine;
			if(!SplitLine(pCall->Text("to"), &Path, &uLine))
			{
				return pCall->Fail("With how=to, give to as path:line.");
			}
			if(!Now->RunTo(Path.Text(), uLine))
			{
				return pCall->Fail("There is no code for line %u of %s.", uLine, Path.Text());
			}
		}
		else{
			Now->Continue((strcmp(sHow, "into") == 0) ? DEBUG_STEP_INTO : (strcmp(sHow, "over") == 0) ? DEBUG_STEP_OVER : (strcmp(sHow, "out") == 0) ? DEBUG_STEP_OUT : DEBUG_GO);
		}
	}
	(void)DebugSession::WaitStopped(uWait);
	Target Now;
	PrintState(pCall, Now.Get(), 8);
	return true;
}

static bool DebugBreak(ToolCall *pCall)
{
	{
		Target Now;
		if(Now->State() == DEBUG_NONE)
		{
			return NotStopped(pCall, Now.Get());
		}
		Now->Break();
	}
	(void)DebugSession::WaitStopped(START_TIME);
	Target Now;
	PrintState(pCall, Now.Get(), DEFAULT_FRAMES);
	return true;
}

static bool DebugState(ToolCall *pCall)
{
	static const char * const gRegisters[] = { "rax", "rdx", "rcx", "rbx", "rsi", "rdi", "rbp", "rsp", "r8", "r9", "r10", "r11", "r12", "r13", "r14", "r15", "rip" };
	Target Now;
	PrintState(pCall, Now.Get(), 100);
	if(Now->State() != DEBUG_STOPPED)
	{
		return true;
	}
	const List<DEBUGTHREAD> Threads = Now->Threads();
	for(uint uThread = 0; uThread < Threads.Count(); uThread++)
	{
		const List<STACKFRAME> Frames = Now->CallStack(Threads[uThread].uId);
		if(!uThread && Frames.Count())
		{
			const List<STACKFRAME> Own = Now->CallStack(Now->Thread());
			pCall->Print("Registers:");
			for(uint uRegister = 0; Own.Count() && uRegister <= REGISTER_ADDRESS; uRegister++)
			{
				pCall->Print(" %s=%llX", gRegisters[uRegister], Own[0].Registers.uValue[uRegister]);
			}
			pCall->Print("\n");
		}
		if(Threads[uThread].uId == Now->Thread())
		{
			continue;
		}
		pCall->Print("Thread %u%s\n", Threads[uThread].uId, Threads[uThread].bInSystemCall ? ", waits in the kernel" : "");
		for(uint uFrame = 0; uFrame < Frames.Count() && uFrame < DEFAULT_FRAMES; uFrame++)
		{
			PrintFrame(pCall, uFrame, Frames[uFrame]);
		}
	}
	PrintBreakpoints(pCall, Now.Get());
	return true;
}

static bool DebugEvaluate(ToolCall *pCall)
{
	Target Now;
	if(Now->State() != DEBUG_STOPPED)
	{
		return NotStopped(pCall, Now.Get());
	}
	const List<STACKFRAME> Frames = Now->CallStack((uint)pCall->Number("thread", Now->Thread()));
	const uint uFrame = (uint)pCall->Number("frame", 0);
	if(uFrame >= Frames.Count())
	{
		return pCall->Fail("There is no such frame. debug_state has them.");
	}
	ValueReader Reader(Now.Get(), &Frames[uFrame]);
	DEBUGVALUE Value;
	if(!Reader.Evaluate(pCall->CleanText("expression"), true, &Value))
	{
		return pCall->Fail("%s", Value.Error.Text());
	}
	PrintValue(pCall, &Reader, Value, "");
	if(Value.bMemory)
	{
		pCall->Print("at 0x%llX\n", Value.uAddress);
	}
	if(Reader.HasChildren(Value))
	{
		const List<DEBUGVALUE> Children = Reader.Children(Value);
		for(uint uChild = 0; uChild < Children.Count() && uChild < MAX_CHILDREN; uChild++)
		{
			PrintValue(pCall, &Reader, Children[uChild], "  ");
		}
		if(Children.Count() > MAX_CHILDREN)
		{
			pCall->Print("  [%u more]\n", Children.Count() - MAX_CHILDREN);
		}
	}
	return true;
}

static bool DebugEnd(ToolCall *pCall)
{
	Target Now;
	if(Now->State() == DEBUG_NONE)
	{
		return NotStopped(pCall, Now.Get());
	}
	const bool bTerminate = pCall->Bool("terminate", Now->Process() == 0);
	if(bTerminate)
	{
		Now->Stop();
	}
	else{
		Now->Detach();
	}
	Now->RemoveBreakpoints();
	pCall->Print(bTerminate ? "The process was terminated." : "The process goes on without the debugger.");
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define END					{ NULL, PARAMETER_TEXT, false, NULL, NULL }
#define PLACES				"C:\\Projects\\Main.cpp:12, a function like Form::Paint, or an address like 0x8000001000"

static const TOOLPARAMETER gNoParameters[] = { END };

static const TOOLPARAMETER gStartParameters[] = {
	{ "application", PARAMETER_TEXT, false, "Start this one: a name or a path.", NULL },
	{ "arguments", PARAMETER_TEXT, false, "For the application.", NULL },
	{ "directory", PARAMETER_TEXT, false, "Where it starts.", NULL },
	{ "process", PARAMETER_NUMBER, false, "Or attach to this process. It goes on until a breakpoint or debug_break.", NULL },
	{ "breakpoints", PARAMETER_TEXTS, false, "Each is " PLACES ".", NULL },
	{ "stop_at_main", PARAMETER_BOOL, false, "Stop at the first line of main() when it starts. Default true.", NULL }, END };

static const TOOLPARAMETER gBreakpointParameters[] = {
	{ "set", PARAMETER_TEXTS, false, "Each is " PLACES ".", NULL },
	{ "clear", PARAMETER_TEXTS, false, "Remove these.", NULL },
	{ "clear_all", PARAMETER_BOOL, false, "Remove all, before set.", NULL }, END };

static const TOOLPARAMETER gContinueParameters[] = {
	{ "how", PARAMETER_TEXT, false, "go (default) runs until a breakpoint. into, over and out make a step. to runs to a line.", "go|into|over|out|to" },
	{ "to", PARAMETER_TEXT, false, "For how=to: path:line.", NULL },
	{ "wait_seconds", PARAMETER_NUMBER, false, "Wait this long for it to stop. It goes on after that. Default 10.", NULL }, END };

static const TOOLPARAMETER gEvaluateParameters[] = {
	{ "expression", PARAMETER_TEXT, true, "In C++: this->pForm->iWidth * 2, *(int *)0x8000002000, rax. An assignment changes it: iCount = 5.", NULL },
	{ "frame", PARAMETER_NUMBER, false, "The number of the function in the call stack. Default 0.", NULL },
	{ "thread", PARAMETER_NUMBER, false, "Default the one that has stopped.", NULL }, END };

static const TOOLPARAMETER gEndParameters[] = {
	{ "terminate", PARAMETER_BOOL, false, "Terminate the process too. Default true if debug_start started it, false if it attached.", NULL }, END };

static const TOOL gTools[] = {
	{ "debug_start", 0, "Debugs an application: starts it, or attaches to a process. Lines and variables need an application that was compiled with -g. Without it there are "
		"still functions, addresses and call stacks. One at a time.", gStartParameters, DebugStart },
	{ "debug_breakpoints", 0, "Sets and removes breakpoints, at any time, and lists them.", gBreakpointParameters, DebugBreakpoints },
	{ "debug_continue", 0, "Runs or makes a step, and waits until it stops. Returns where, with the source and the variables.", gContinueParameters, DebugContinue },
	{ "debug_break", 0, "Stops the process where it is.", gNoParameters, DebugBreak },
	{ "debug_state", TOOL_READS, "Everything about the stopped process: call stacks of all threads, source, variables, registers, breakpoints.", gNoParameters, DebugState },
	{ "debug_evaluate", 0, "The value of an expression, with the members of an object. It can also change a variable. Calls no functions.", gEvaluateParameters, DebugEvaluate },
	{ "debug_end", TOOL_DESTROYS, "Ends debugging, and removes the breakpoints.", gEndParameters, DebugEnd }
};

extern const TOOLLIST gDebugTools = TOOL_LIST(gTools);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
