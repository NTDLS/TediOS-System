# Debugger: debugs by the source

Breakpoints on lines, steps, call stacks, and the value of variables. [Visual Dev](../Guide/VisualDev.md#debugging) and [`mcpserv`](../Guide/McpServ.md) use it.

In the [project](../Guide/Building.md#the-project-of-an-application): `BuildTools Debugger`. It uses `String` and `List` of [BuildTools](BuildTools.md).

| Include | What it has |
|---|---|
| `Debugger/Debugger.h` | `Debugger`: one process that is debugged. Includes the others |
| `Debugger/DebugValue.h` | `ValueReader`: the value of an expression |
| `Debugger/DebugFile.h` | `DebugFile`: what a file knows about its source, also without a process |

The kernel only knows addresses: that part is [ProcessDebugger](../API/Debugging.md). An application needs `-g` for lines and variables. Without it, functions and call stacks still work.

## Example

It runs an application to the first line of `main()`, and prints its variables:

```cpp
#include "Common/sprintf.H"
#include "Common/Debugger/Debugger.h"

extern "C" int ApplicationMain(void)
{
	const char *sPath = "C:\\Projects\\Hello\\Hello.bxe";
	Debugger Target;
	uint uId;
	if(!Target.Start(sPath, DEBUG_STEP_INTO) || StartApplication(sPath, "", &uId) != PROCESS_EXITED)
	{
		return 1;
	}
	while(Target.State() != DEBUG_STOPPED && Target.State() != DEBUG_NONE)
	{
		if(!Target.Poll())					//In a form, call it with a Timer.
		{
			Sleep(10);
		}
	}
	if(Target.State() == DEBUG_STOPPED)
	{
		const List<STACKFRAME> Frames = Target.CallStack(Target.Thread());
		if(Frames.Count())
		{
			printf("%s, line %u\n", Frames[0].Path.Text(), Frames[0].uLine);
			ValueReader Reader(&Target, &Frames[0]);
			const List<DEBUGVALUE> Locals = Reader.Locals();
			for(uint iLocal = 0; iLocal < Locals.Count(); iLocal++)
			{
				printf("%s = %s\n", Locals[iLocal].Name.Text(), Reader.Format(Locals[iLocal]).Text());
			}
		}
		Target.Stop();
	}
	return 0;
}
```

## Debugger

| Member | What it does |
|---|---|
| `bool Start(const char *sPath, DEBUGOPERATION eOperation)` | Debugs the next process with this file. Start it after this, in any way. With `DEBUG_STEP_INTO` it stops at its first statement |
| `bool Attach(uint uProcess)` | Debugs a process that runs. `false` if there is none, or something debugs it already |
| `void Stop()` | Terminates it |
| `void Detach()` | It goes on without a debugger. The breakpoints stay here, for the next one |
| `uint Process() const` | The id after `Attach()` |
| `bool Poll()` | Call it often. `true` when `State()` has changed, or when it has stopped again |
| `DEBUGSTATE State() const` | `DEBUG_NONE`, `DEBUG_STARTING` (it waits for the process), `DEBUG_RUNNING` or `DEBUG_STOPPED` |
| `const String &Path() const` | The application |
| `void Continue(DEBUGOPERATION eOperation)` | `DEBUG_GO`, `DEBUG_STEP_INTO`, `DEBUG_STEP_OVER` or `DEBUG_STEP_OUT`. While it is stopped |
| `bool RunTo(const char *sPath, uint uLine)` | Until this line. `false` if there is no code. Also right after `Start()` |
| `void Break()` | Stops it, while it runs |
| `const String &Reason() const` | Why it has stopped. Empty after a step |
| `bool HasCrashed() const` | It was an error |
| `String TakeMessages()` | Lines about what happened since the last call |
| `uint Thread() const` | The thread that has stopped |
| `List<DEBUGTHREAD> Threads()` | All of them |
| `List<STACKFRAME> CallStack(uint uThread)` | The functions that called each other. The first one is where the thread is |
| `uint ReadMemory(ui64 uAddress, void *pOut, uint uBytes)`<br>`bool WriteMemory(ui64 uAddress, const void *pIn, uint uBytes)` | Without the breakpoints: with the bytes that are there otherwise |
| `bool WriteRegister(uint uThread, uint uRegister, ui64 uValue)` | A register, with its DWARF number |
| `uint FileCount() const`<br>`const DebugFile *FileAtIndex(uint uIndex) const` | The application and its libraries |
| `const DebugFile *FileAt(ui64 uAddress) const` | The one with this address, `NULL` if none |

Breakpoints can be changed at any time, also before `Start()`:

| Member | What it does |
|---|---|
| `uint BreakpointCount() const`<br>`const BREAKPOINT &BreakpointAt(uint uIndex) const` | All of them |
| `bool HasBreakpoint(const char *sPath, uint uLine) const`<br>`void ToggleBreakpoint(const char *sPath, uint uLine)` | One line |
| `void SetBreakpoints(const char *sPath, const List<uint> &Lines)` | All of this file |
| `void SetFunctionBreakpoint(const char *sFunction, bool bSet)` | At the first statement of a function, like `Form::Paint`, or at an address, like `0x401000`. Also in a library, and without source |
| `void RemoveBreakpoints()` | All |
| `bool HaveLinesMoved()` | Since the last call, a breakpoint on a line without code went to the next one that has some |
| `bool FindAddress(const char *sName, ui64 *pAddress) const` | The address of a function or a variable, or of a number |

| Member of `BREAKPOINT` | Meaning |
|---|---|
| `String Path`<br>`uint uLine` | Where it is |
| `String Function` | If this is not empty, it is for a function, without a path and a line |
| `bool bPlaced`<br>`List<ui64> Addresses` | There is code for it, while something is debugged, and where |

`DEBUGSTATE` and `DEBUGOPERATION` are the `enum`s.

## ValueReader

An expression has variables, numbers, registers like `$rax`, and the operators of C++. It can not call functions. After it, `,x` gives hexadecimal numbers, and `,10` the first 10 things that a pointer points to.

| Member | What it does |
|---|---|
| `ValueReader(DebugProcess *pProcess, const STACKFRAME *pFrame)` | The `Debugger`, and a frame of `CallStack()`. Both must stay |
| `void SetPlace(const char *sPath, uint uLine)` | The expression is in this line of the source. When that is not in the function of the frame, only global and static variables have a value |
| `bool Evaluate(const char *sExpression, bool bChange, DEBUGVALUE *pOut)` | With `bChange`, `iCount = 5` changes it. `false` with `Error` |
| `static bool IsVariable(const DEBUGVALUE &Value)` | It is a variable or a part of one, and not a number, a register or a function |
| `List<DEBUGVALUE> Locals()` | The parameters and variables of the function |
| `String Format(const DEBUGVALUE &Value, uint uDepth = 0)` | As text |
| `bool HasChildren(const DEBUGVALUE &Value)`<br>`List<DEBUGVALUE> Children(const DEBUGVALUE &Value)` | The members of an object, the elements of an array, or what a pointer points to |

| Member of `DEBUGVALUE` | Meaning |
|---|---|
| `String Name` | As it is displayed: `[3]`, `iWidth` |
| `String Expression` | What gives this value again. Empty if there is nothing |
| `String Error` | Why it has no value |
| `DEBUGTYPE Type`<br>`String TypeName` | Its type |
| `bool bMemory`<br>`ui64 uAddress` | It is in memory, there |
| `uint uRegister`<br>`byte Data[16]` | Or in this register, `REGISTERS` if in none. The value is in `Data` then |
| `uint uBitOffset`<br>`uint uBits` | Of a bit field |
| `bool bHex` | Display it in hexadecimal |
| `bool bStatement` | A base class, and not a member |

| Member of `DEBUGTYPE` | Meaning |
|---|---|
| `const DebugFile *pFile`<br>`DIE Die` | The file and its entry there. `NULL` for a type of the language |
| `uint uBasic` | Which one of the language |
| `uint uPointers`<br>`ui64 uArray` | How many pointers to it, and an array of so many of those. 0 for none |

| Member of `STACKFRAME` | Meaning |
|---|---|
| `ui64 uAddress`<br>`bool bCall` | Where it is. `bCall`: a call returns to there |
| `uint uThread`<br>`REGISTERSET Registers`<br>`ui64 uCfa` | The registers in this function, and the value of `rsp` before it was called, 0 if that is not known |
| `const DebugFile *pFile`<br>`const DEBUGFUNCTION *pFunction` | `NULL` if there is none |
| `String Function`<br>`uint uOffset`<br>`String Module` | Its name, how far it is from its start, and the library. `Module` is empty for the application |
| `String Path`<br>`uint uLine`<br>`bool bSystem` | The source, empty if it is not known. `bSystem`: a header of the SDK |

A `Debugger` is a `DebugProcess`, and that is a `DebugMemory`. To calculate with something else than a process that runs, derive from it:

| Member of `DebugProcess` and `DebugMemory` | What it does |
|---|---|
| `uint ReadMemory(ui64, void *, uint)`<br>`bool WriteMemory(ui64, const void *, uint)`<br>`bool WriteRegister(uint, uint, ui64)`<br>`uint FileCount() const`<br>`const DebugFile *FileAtIndex(uint) const`<br>`const DebugFile *FileAt(ui64) const` | As in `Debugger`. Without an override, there is nothing |
| `bool ReadAddress(ui64 uAddress, ui64 *pOut)` | 8 bytes. `false` if they are not there |

`TYPEKIND` is what a type is: `TYPE_VOID`, `TYPE_BOOL`, `TYPE_CHAR`, `TYPE_SIGNED`, `TYPE_UNSIGNED`, `TYPE_FLOAT`, `TYPE_ENUM`, `TYPE_POINTER`, `TYPE_REFERENCE`, `TYPE_ARRAY`, `TYPE_CLASS`, `TYPE_FUNCTION`,
`TYPE_OTHER`.

## DebugFile

What an ELF file says about its source: DWARF 2 to 5 of GCC, and the symbols. **Addresses are those of the file.** In a process, a library is `Base()` higher.

| Member | What it does |
|---|---|
| `bool Load(const char *sPath, ui64 uBase)` | `false` if it is no ELF file |
| `bool HasSource() const` | It was compiled with `-g` |
| `ui64 Base() const` | What `Load()` got |
| `uint FileCount() const`<br>`const char *FilePath(uint uFile) const` | The sources |
| `bool IsSystemFile(uint uFile) const`<br>`bool IsFromSystem(const DIE &Function) const` | A header of the SDK, or a function that is declared in one |
| `bool FindLine(ui64 uAddress, LINEINFO *pOut) const` | The line of an address |
| `bool FindOwnLine(ui64 uAddress, LINEINFO *pOut) const` | The same, but for a function of the SDK that was put into another one, the line of its call |
| `List<ui64> AddressesOf(const char *sPath, uint *pLine) const` | Where a breakpoint on a line goes. If it has no code, `*pLine` becomes the next one that has |
| `ui64 SkipPrologue(ui64 uFunction) const` | From the start of a function to its first statement |
| `const DEBUGFUNCTION *FindFunction(ui64 uAddress) const`<br>`const DEBUGFUNCTION *FindFunction(const char *sName) const` | `NULL` without information about it |
| `String FunctionName(ui64 uAddress, uint *pOffset) const`<br>`String DataName(ui64 uAddress, uint *pOffset) const` | The function or the global variable at an address, and how far that is from its start. Also without `-g`. Empty if there is none |
| `bool FindSymbol(const char *sName, ui64 *pAddress) const` | The other way round |
| `uint SymbolCount() const`<br>`String SymbolAt(uint uIndex, ui64 *pAddress, uint *pBytes, bool *pVariable) const` | All symbols: first the functions, then the variables |
| `bool IsLinkage(ui64 uAddress) const` | A stub that jumps to a function of a library |
| `String ReadableName(const char *sSymbol)` | Not a member: the name that the linker has as in the source, `Form::Paint` |

These are for `Debugger` and `ValueReader`. The information is a tree of entries, `DIE`, each with a tag (`DW_TAG_*`) and attributes (`DW_AT_*`). The numbers are those of [DWARF](https://dwarfstd.org):

| Member | What it does |
|---|---|
| `bool ReadDie(uint uOffset, DIE *pOut) const`<br>`bool FirstChild(const DIE &Parent, DIE *pOut) const`<br>`bool NextSibling(const DIE &Die, DIE *pOut) const` | Goes through the tree. `false` at the end |
| `bool Get(const DIE &Die, uint uAttribute, ATTRIBUTE *pOut) const`<br>`bool GetNumber(const DIE &Die, uint uAttribute, ui64 *pOut) const` | An attribute. `false` if it does not have it |
| `bool Follow(const DIE &Die, uint uAttribute, DIE *pOut) const` | To the entry that an attribute refers to |
| `const char *NameOf(const DIE &Die) const`<br>`String FullName(const DIE &Die) const`<br>`String ScopeOf(uint uDie) const` | Its name, that with the namespace and the class, and only those, like `Shapes::` |
| `bool TypeOf(const DIE &Die, DIE *pOut) const` | `false` for `void` |
| `bool IsIn(const DIE &Die, ui64 uAddress) const` | The address is in the code of this function or block |
| `const DEBUGNAME *FindType(const char *sName) const`<br>`const DEBUGNAME *FindGlobal(const char *sName, uint uUnit) const` | By name. A global variable of the source `uUnit` goes first |
| `bool FindPlace(const DIE &Variable, ui64 uAddress, const PLACECONTEXT *pContext, PLACE *pOut) const` | Where a variable is, when the code is at this address |
| `bool Evaluate(const byte *pCode, uint uBytes, const PLACECONTEXT *pContext, PLACE *pOut) const` | Calculates such a place |
| `bool Unwind(REGISTERSET *pRegisters, bool bCall, DebugMemory *pMemory, ui64 *pCfa) const` | From the registers of a function to those of its caller |
| `bool FindFrame(const REGISTERSET *pRegisters, bool bCall, DebugMemory *pMemory, ui64 *pCfa) const` | Only `rsp` before the call |

| Structure | Members |
|---|---|
| `LINEINFO` | `uint uFile` for `FilePath()`, `uint uLine` (0: it belongs to no line), `ui64 uStart` and `ui64 uEnd` of the code of the line around the address, `bool bStart` (a statement starts there), `bool bSystem` |
| `DEBUGFUNCTION` | `ui64 uStart`, `ui64 uEnd`, `DIE Die` |
| `DEBUGNAME` | `String Name`, `uint uDie`, `uint uTag`, `uint uUnit` |
| `DIE` | `uint uOffset` (0 for none), `uint uUnit`, `uint uTag`, `bool bChildren`, and for the reader `uint uShape`, `uint uData`, `uint uNext` |
| `ATTRIBUTE` | `uint uForm`, `ui64 uNumber` (also an address or the offset of an entry), `const byte *pBlock` with `uint uBytes`, `const char *sText` (never `NULL`) |
| `REGISTERSET` | `ui64 uValue[REGISTERS]`, `bool bKnown[REGISTERS]`. The numbers are those of DWARF: 16 general ones with `REGISTER_RBP` (6) and `REGISTER_RSP` (7), `REGISTER_ADDRESS` (16) for `rip`, and half of `xmm0` to `xmm15`. `REGISTERS` is 33 |
| `PLACE` | `PLACEKIND eKind`, `ui64 uNumber`, `const byte *pBytes`, `uint uBytes`. The kinds: `PLACE_NONE`, `PLACE_MEMORY`, `PLACE_REGISTER`, `PLACE_VALUE`, `PLACE_BYTES` |
| `PLACECONTEXT` | `DebugMemory *pMemory`, `const REGISTERSET *pRegisters`, `ui64 uCfa`, `const byte *pFrameBase` with `uint uFrameBaseBytes`, `const ui64 *pFirst` |
