# Applications

`API/Applications.h`. What an application knows about itself, and starting other ones.

## Arguments

| Function | What it does |
|---|---|
| `const char *GetArguments()` | All that was typed after the name, as one text |
| `bool NextArgument(const char **sArguments, char *sOut, uint uMaxSize)` | Takes the next word of it. `false` if there is none. It is cut off if it does not fit: for a path, `APPLICATION_MAX_PATH` is enough |
| `char *TakeArgument(const char **sArguments)` | The same for a word of any length. Release it with `free()`. `NULL` if there is none |
| `bool GetFileArgument(char *sOut)` | The only argument of an application that opens a file: a path, with or without quotes. Empty if there is none |
| `bool AddArgument(char *sArguments, uint uMaxSize, const char *sWord)` | Adds a word to the arguments for another application, with quotes if it needs them. `false` if it does not fit. An empty `sArguments` with `PATH_ARGUMENT_SIZE` characters has room for every path |
| `char *JoinArguments(uint uCount, const char *const *psWords)` | Makes one text of all these words. Release it with `free()` |

```cpp
#include "Common/Application/API.h"
#include "Common/STDLib.H"
#include "Common/sprintf.H"

extern "C" int ApplicationMain(void)
{
	bool bQuiet = false;
	char sWord[APPLICATION_MAX_PATH];
	const char *sArguments = GetArguments();
	while(NextArgument(&sArguments, sWord, sizeof(sWord)))
	{
		if(strcmpi(sWord, "-q") == 0)
		{
			bQuiet = true;
			continue;
		}
		char sPath[APPLICATION_MAX_PATH];
		if(FullPath(sWord, sPath) && !bQuiet)
		{
			printf("\n%s", sPath);
		}
	}
	return 0;
}
```

Words are separated by spaces or tabs. A word in double quotes can contain them, and `""` in there is one quote:

| Typed | The words |
|---|---|
| `a "b c"` | `a` and `b c` |
| `"say ""hi"""` | `say "hi"` |
| `a ""` | `a` and an empty one |
| `"C:\My Files\"` | `C:\My Files\`. A `\` is a character like any other |

The arguments can have any length up to `PROCESS_MAX_ARGUMENTS`, 1 MB with the 0. Longer ones are never cut off: the application does not start, with the result
`PROCESS_LONG_ARGUMENTS`. So there is no buffer that is always large enough: use `GetArguments()` itself, or `DuplicateText()` for a copy.

## One instance

An application decides whether starting it again opens another one. It gives the kernel a *key*, a text that says what it displays:

```cpp
namespace Instance {
	bool Claim(const char *sKey);
	bool SetKey(const char *sKey);
}
```

- `Claim()` returns `false` if another process of the same application, on the same desktop, has this key. The kernel has brought its form to the
  front, also from the taskbar, so this process should exit. Otherwise the key is that of this process now, and it returns `true`.
- `SetKey()` gives this process another key, after it displays something else. It returns `false` if the key is too long.
- A key is shorter than `APPLICATION_MAX_PATH` and can be empty. Upper and lower case are the same. It is free again when the process ends.

Call `Claim()` before the first form is displayed:

```cpp
if(!Instance::Claim(""))
{
	return 0; //One is enough: it is in front now.
}
```

Task Manager claims an empty key, so only one of it runs. Explore claims the directory that it displays: starting it for a directory that an
Explore displays already brings that one to the front.

## Starting applications

| Function | What it does |
|---|---|
| `uint RunApplication(const char *sPath, const char *sArguments, int *pExitCode = NULL, uint uInputId = INPUT_OWN, const char *sDirectory = NULL)` | Runs it on the console of this process, and returns when it has ended, with a [result](#processresult). The exit code can be left out, and the input: then it has that of this process |
| `uint StartApplication(const char *sPath, const char *sArguments, uint *pId, const char *sDirectory = NULL)` | Starts it at the same time, on a console of its own. `PROCESS_EXITED` means that it started. On the desktop nobody sees that console: use [`FileOpener::StartOnDesktop()`](../Libraries/FileTools.md#opening-files-and-shortcuts) there |
| `const char *RealStartDirectory(const char *sDirectory, char *sOut)` | The directory with the capitals that the disk has, in `sOut` (`APPLICATION_MAX_PATH`), as the functions here hand it to the kernel. `NULL` stays `NULL` |
| `uint WaitProcess(uint uId, uint uTimeout, int *pExitCode)` | Waits until it has ended. `&iExitCode` can be `NULL`. `PROCESS_RUNNING` if the time was up, or after Ctrl+C |
| `bool KillProcess(uint uId)` | Terminates it, and the applications that it runs |
| `bool ShowProcess(uint uId)` | Brings its console to the front. Alt+F1 goes back to the shell |
| `uint ListProcesses(PROCESSINFO *pOut, uint uMaxCount)` | All running processes, as `PROCESSINFO`. Returns how many there are, also those that did not fit |
| `uint GetProcessId()` | The id of this process |
| `const char *StartErrorText(uint uResult)` | Why an application did not start, to put after its name, like `was built for another version of TightOS`. `uResult` is what `RunApplication()` or `StartApplication()` returned. The next call replaces the text |
| `bool IsFormApplication(const char *sPath)` | It uses forms, so it needs a desktop |
| `uint ListLibraries(LIBRARYINFO *pOut, uint uMaxCount)` | The [libraries](../Kernel/Libraries.md) in memory, as `LIBRARYINFO`. Returns how many there are, also those that did not fit |
| `uint ListDrivers(DRIVERLISTITEM *pOut, uint uMaxCount)` | The [drivers](../Kernel/Drivers.md) in `System\Drivers`, as `DRIVERLISTITEM`, also those that are not used. Returns how many there are |
| `HostedConsole::Start()` | Starts it and displays its console yourself, see [Desktop](Desktop.md#hostedconsole) |
| `PipedProcess` | Starts it and [reads what it prints](#reading-what-an-application-prints) |

The path is complete: `FindApplication()` finds it. `AddArgument()` puts quotes around a name with spaces:

```cpp
static bool OpenInNotepad(const char *sFile)
{
	char sApplication[APPLICATION_MAX_PATH];
	char sArguments[PATH_ARGUMENT_SIZE] = ""; //Has room for every path.
	uint uId;
	return AddArgument(sArguments, sizeof(sArguments), sFile) && FindInstalledApplication("notepad", sApplication) && StartApplication(sApplication, sArguments, &uId) == PROCESS_EXITED;
}
```

An application on a desktop that starts another one gives it the same desktop. In an application with forms, use `StartApplication()`: `RunApplication()`
would stop the forms until it ends. It starts with a copy of the variables of this application, and in its current directory, or in `sDirectory`.
So it does with every function that starts one. Give the directory to the call: changing the current directory for it changes it for all threads.
A directory that is not there gives `PROCESS_NO_DIRECTORY`. Loading can take long, from a shared drive for example: a form starts with
[`FileOpener::StartAside()`](../Libraries/FileTools.md#opening-files-and-shortcuts), which keeps the forms drawn.

To get the exit code of a started application, call `WaitProcess()` before it exits. Once it has ended, the kernel can free it, and the result is
`PROCESS_NOT_FOUND`.

## Reading what an application prints

`PipedProcess` starts an application whose text does not go to a screen, but to this application:

```cpp
static void ShowPing(const char *sPath)
{
	PipedProcess Process;
	char sText[513];
	uint uBytes;
	int iExitCode;
	if(Process.Start(sPath, "127.0.0.1 1") != PROCESS_EXITED)
	{
		return;
	}
	while((uBytes = Process.Read(sText, sizeof(sText) - 1)) != 0 && uBytes != PIPE_TIMEOUT && uBytes != PIPE_ERROR)
	{
		sText[uBytes] = '\0';
		printf("%s", sText);
	}
	if(Process.Close(&iExitCode) == PROCESS_EXITED)
	{
		printf("\nExit code %d", iExitCode);
	}
}
```

| Function | What it does |
|---|---|
| `uint Start(const char *sPath, const char *sArguments, const void *pInput = NULL, uint uInputBytes = 0, const char *sDirectory = NULL)` | Like `StartApplication()`. The input is optional, up to `PIPE_MAX_INPUT` (16 MB) |
| `uint StartWithInput(const char *sPath, const char *sArguments, uint uInputId, const char *sDirectory = NULL)` | The input comes while it runs, see [below](#giving-an-application-its-input) |
| `uint Read(void *pOut, uint uBytes, uint uTimeout = WAIT_FOREVER)` | Waits for text, and returns the bytes. 0 when the process has exited and all was read, `PIPE_TIMEOUT` if the time was up or after Ctrl+C, or `PIPE_ERROR` |
| `uint Close(int *pExitCode = NULL)` | How it ended, a [result](#processresult). If it still runs, this ends it and returns `PROCESS_RUNNING`. The destructor does the same |
| `uint Id() const` | Its id, 0 if there is none |
| `uint GetPipeInput(void *pOut, uint uBytes)` | For the application that was started: the next bytes of its input. Waits until there are some. 0 at the end, if there is none, or after Ctrl+C |
| `bool HasPipeInput()` | This application has an input |
| `bool IsOutputPiped()` | What this application prints goes to another one or to a file. Then leave out questions, progress and colors |

It also gets the text of the applications that this one runs with `RunApplication()`. Colors and positions on the screen are lost. An application that
prints more than 16 KB waits until that is read. When this process exits, so does the other one.

## Giving an application its input

A `ProcessInput` is what `|` and `<` of [the shell](../Guide/Shell.md#pipes-and-files) use. The other application reads while this one still writes:

```cpp
ProcessInput Input;
PipedProcess Process;
if(Input.Create() && Process.StartWithInput(sPath, "", Input.Id()) == PROCESS_EXITED)
{
	Input.Write("b\na\n", 4);
	Input.End();
}
```

| Function | What it does |
|---|---|
| `bool Create(uint uSize = 65536)` | Holds this many bytes that were not read yet. `false` without memory |
| `bool Write(const void *pIn, uint uBytes)` | Waits while it is full. `false` after Ctrl+C, or if nobody reads it any more |
| `void End()` | That was all: the other application gets the rest, and then the end. It can also be started after this |
| `void Close()` | Nothing will be started with it any more: the process that has it still gets the rest. The destructor does this too |
| `uint Id() const` | For `StartWithInput()` and `RunApplication()` |

- Who writes a lot and also reads the text of that process has to do one of them in a thread. Otherwise both wait for each other.
- An application that asks for a line with [`Keyboard::GetText()`](Keyboard.md) gets it from its input, without a change. For a filter, `TextInput` in
  [Files](Files.md#lines-of-text) reads lines of any length.

## PROCESSRESULT

| Result | Value | Meaning |
|---|---|---|
| `PROCESS_EXITED` | 0 | It ended by itself. From `StartApplication()`: it was started |
| `PROCESS_CRASHED` | 1 | It did something wrong, and the kernel terminated it. Its console and the log display why |
| `PROCESS_FILE_ERROR` | 2 | The file could not be read, see `FileSystem::LastErrorText()` |
| `PROCESS_INVALID` | 3 | The file is not an application, or it is damaged |
| `PROCESS_TOO_OLD` | 4 | It was built for an older Major version of TightOS, and has to be built again, see [Compatibility](../Kernel/Compatibility.md) |
| `PROCESS_TOO_NEW` | 5 | It needs a newer TightOS |
| `PROCESS_NO_MEMORY` | 6 | There is not enough memory |
| `PROCESS_KILLED` | 7 | `KillProcess()` ended it |
| `PROCESS_RUNNING` | 8 | It has not ended yet |
| `PROCESS_NOT_FOUND` | 9 | There is no application with that id |
| `PROCESS_NO_LIBRARY` | 10 | A [library](../Kernel/Libraries.md) that it uses is missing |
| `PROCESS_WRONG_LIBRARY` | 11 | It was built with another version of a library |
| `PROCESS_LONG_ARGUMENTS` | 12 | The arguments are longer than `PROCESS_MAX_ARGUMENTS` |
| `PROCESS_NO_DIRECTORY` | 13 | The directory that it should start in is not there |

`StartErrorText(uResult)` makes a text of it, to put after the name of the application: "needs the library CARDS.BXL, which is missing".

## PROCESSINFO

| Member | Meaning |
|---|---|
| `uint uId`<br>`uint uParentId` | Its id, and the one of the application that started it. 0 is the kernel |
| `uint uState` | `PROCESSSTATE_RUNNING` (0): on a CPU. `PROCESSSTATE_READY` (1): wants a CPU and has not got one. `PROCESSSTATE_IDLE` (2): does not want one, it waits for input, the network, a disk, time or a process that it runs |
| `uint uCpu` | The CPU that it is on, or was on last, from 0 |
| `ui64 uCpuTime` | Milliseconds that it has used, all threads together |
| `uint uThreads`<br>`ui64 uMemory` | How many threads, and how many bytes |
| `char sPath[PROCESSINFO_PATH]` | Its file, cut off at `PROCESSINFO_PATH` (128) |
| `uint uConsoleHost` | The process that displays its console, see [HostedConsole](Desktop.md#hostedconsole). 0 for none |
| `uint uConsoleFlags` | `PROCESSCONSOLE_ATTACHABLE` (1): `HostedConsole::Attach()` works. `PROCESSCONSOLE_GRAPHICS` (2): in graphics mode. `PROCESSCONSOLE_ELSEWHERE` (4): another system displays it, or its text goes into a pipe |

## Paths

| Function | What it does |
|---|---|
| `const char *GetApplicationPath()` | The file of this application, like `C:\Apps\Edit.bxe` |
| `const char *GetCurrentDirectory()` | The current directory. Empty if there is none |
| `bool SetCurrentDirectory(const char *sPath)` | Changes it, for this application only. The path can be relative. It gets the capitals that it has on the disk |
| `bool FullPath(const char *sPath, char *sOut)` | Makes a complete path of one that can be relative to the current directory, with `.` and `..`. Does not look if it exists |
| `bool FindApplication(const char *sName, char *sOut)` | Finds an application like the shell: a path, or a name in the current directory and in the `PATH`, or a service with a directory of its own like `webserv`. Adds `.bxe`. `x86_64-elf-ld.exe` finds `ld`, see [Batch files](../Guide/BatchFiles.md#different-from-windows) |
| `bool FindBatchFile(const char *sName, char *sOut)` | The same for a [batch file](../Guide/BatchFiles.md). Only the shell can run it |
| `bool FindInstalledApplication(const char *sName, char *sOut)` | The same, and then `FindSystemApplication()`: for what starts applications with forms, which are not in the `PATH`. A path without a disk, like `Apps\Explore\Explore.bxe`, can also be one of `FindSystemFile()` |
| `bool FindSystemApplication(const char *sName, char *sOut)` | One that comes with TightOS, by its name: `Paint` is `Apps\Paint\Paint.bxe`, and `Edit` is `Apps\Edit.bxe`, on a disk of `FindSystemFile()`. Then the services: `WebServ` is `Services\WebServ\WebServ.bxe`, and `SshServ` is `Services\SshServ.bxe` |
| `bool FindSystemFile(const char *sName, char *sOut)` | A file or directory that comes with TightOS, like `System\Fonts`: on the disk of this application, next to one of the directories that it is in, or else on the disk that TightOS started from, `C:`, the CD or `X:` |

`sOut` needs room for `APPLICATION_MAX_PATH` (512) characters. `APPLICATION_EXTENSION` is `".bxe"`, `APPS_DIRECTORY` is `"Apps"`, and `SERVICES_DIRECTORY` is `"Services"`.

`GetArguments()`, `GetApplicationPath()` and `GetCurrentDirectory()` return the same memory every time: copy it to keep it.

## Environment variables

| Function | What it does |
|---|---|
| `bool GetEnv(const char *sName, char *sOut, uint uMaxSize)` | The value. `false` if there is no such variable |
| `char *GetEnv(const char *sName)` | The same, of any length, for `free()`. `NULL` if there is none |
| `bool SetEnv(const char *sName, const char *sValue)` | Sets it, and an empty value removes it. `false` if the name is not valid, or there is no room |
| `char *GetEnvAt(uint uIndex)` | `NAME=value` of each, from 0, for `free()`. `NULL` after the last |

Names are letters, digits and `_`, up to `ENV_MAX_NAME` (32) with the 0. Capitals do not matter. All together can be `ENV_MAX_SIZE` (32 KB). An application has its own copy: changes are only seen by applications that it starts afterwards.

## The names of the commands of the shell

For what has to know whether a text is a command line, `Common/Application/ShellCommands.h` has the names, each list as strings with commas:

| What | Names |
|---|---|
| `SHELL_COMMAND_NAMES` | The built-in commands, like `Ver`, `Set`, `Ps` and `Start` |
| `SHELL_STATEMENT_NAMES` | `Goto`, `Call`, `Echo`, `If`, `For`, `Rem` |
| `SHELL_FILE_COMMAND_NAMES` | The commands for files and directories, like `Dir`, `Copy` and `Del` |
