# BuildTools: runs compilers

What the applications that build something share: `ApplicationBuilder`, `ImageBuilder` and [Visual Dev](../Guide/VisualDev.md).

In the [project](../Guide/Building.md#the-project-of-an-application): `BuildTools`.

| Include | What it has |
|---|---|
| `BuildTools/Strings.h` | `String`, a text that copies itself, `List<T>`, and `StringSet`, texts that are found fast |
| `BuildTools/Files.h` | `Files`: parts of paths, the files of a directory or a tree, reading, writing and copying |
| `BuildTools/Job.h` | `Job`: one run of a compiler. `RunAll()` runs many on all CPUs. `RunParallel()` does the same with a function |
| `BuildTools/ObjectState.h` | `ObjectState`: knows if an object must be compiled again |
| `BuildTools/Failure.h` | What happens when something goes wrong |

## Example

Compiles a file, but only when it or a header that it includes has changed:

```cpp
#include "Common/sprintf.H"
#include "Common/BuildTools/Files.h"
#include "Common/BuildTools/ObjectState.h"

extern "C" int ApplicationMain(void)
{
	char sCompiler[APPLICATION_MAX_PATH];	//A job needs the complete path.
	if(!FindInstalledApplication("gcc", sCompiler))
	{
		FailBuild("gcc is not there.");
	}
	Job Compile;
	Compile.Name = "Main.c";
	Compile.Executable = sCompiler;
	Compile.Directory = Files::Full(".");
	Compile.Output = Compile.Directory + "\\Main.o";
	Compile.Arguments = String("-c Main.c -o Main.o -MMD -MF ") + ObjectState::ListPath("Main.o");

	ObjectState State;
	if(State.IsCurrent(&Compile))
	{
		printf("Nothing has changed.\n");
		return 0;
	}
	ObjectState::Remove(&Compile);
	List<Job *> Jobs;
	Jobs.Add(&Compile);
	Job::RunAll(Jobs, ObjectState::Save);
	return 0;
}
```

## When something goes wrong

Nothing here returns an error, except `Job::Run()`. When a file is missing, a compiler fails or there is no memory, `FailBuild()` says why and **ends the application** with exit
code 1. So the code that builds does not have to check anything, but an application that must go on after an error can not use these functions for that.

`SetFailureHandler()` sets a function that displays the reason instead, or deletes what is not complete:

```cpp
static void OnFailure(const char *sReason)
{
	printf("*** BUILD FAILED *** %s\n", sReason);
}
```

An application can call `FailBuild()` too. Of two threads that fail at the same time, only the first says why.

| Function | What it does |
|---|---|
| `void FailBuild(const char *sFormat, ...)` | Says why, and ends the application with exit code 1. The format is like that of `printf()` |
| `void SetFailureHandler(void (*pHandler)(const char *sReason))` | What an application does before it ends. Without one, the reason is displayed |

## String

A text that copies itself. Where a `const char *` is needed, `Name.Text()` gives it.

| Member | What it does |
|---|---|
| `String()`<br>`String(const char *sText)`<br>`String(const char *pText, uint uLength)` | An empty one, a copy of a text, or of a part of one |
| `=`, `+`, `+=` | Another text, and putting them together. `+=` also takes a `char` |
| `const char *Text() const`<br>`uint Length() const`<br>`bool IsEmpty() const` | The text, and its length |
| `char Last() const` | The last character, 0 if it is empty |
| `String From(uint uStart) const`<br>`String Start(uint uLength) const` | The part from this character to the end, and the first `uLength` characters |
| `bool Is(const char *sOther) const` | It is the same text. Capitals matter |
| `bool IsSameName(const char *sOther) const` | The same, but capitals do not matter, as in the names of files |

| Function | What it does |
|---|---|
| `int CompareNames(const char *sFirst, const char *sSecond)` | How names are sorted, less than 0, 0 or more than 0. They are compared as capitals, so a `_` comes after all letters, as on Windows |

## List

`List<T>` is an array that grows. `List[uIndex]` is an item, from 0.

| Member | What it does |
|---|---|
| `void Add(const T &Item)`<br>`void Add(const List &Other)` | Adds an item, or all of another list, at the end |
| `void Insert(uint uIndex, const T &Item)` | Adds it before the item `uIndex`. `Count()` is the end |
| `void Remove(uint uIndex)` | The items after it move up |
| `uint Count() const` | How many there are |
| `void Clear()` | Makes it empty |
| `void Sort(int (*Compare)(const T &First, const T &Second))` | Sorts it. `Compare` gives less than 0, 0 or more than 0. Items that are the same stay in their order |

## StringSet

Texts that are found fast, each with a number. `StringSet(true)` is for names of files: capitals do not matter then.

| Member | What it does |
|---|---|
| `bool Add(const char *sText, uint uNumber = 0)` | `false` if it is there already, then nothing changes |
| `bool Has(const char *sText) const` | It is there |
| `const uint *Find(const char *sText) const` | Its number. `NULL` if it is not there |
| `uint Count() const`<br>`const char *Text(uint uIndex) const` | All of them, in the order that they were added |

## Files

Paths can have any length up to the limit of TightOS. All of these end the application when something fails.

| Function | What it does |
|---|---|
| `String Combine(const String &Directory, const String &Path)` | A path from this directory, or `Path` itself if it is complete. Without `.` and `..` |
| `String Full(const char *sPath)` | The complete path, without `.` and `..` |
| `String Relative(const String &Directory, const String &Path)` | The way from a directory to a path, like `..\Common\Gcc`. Both must be complete |
| `String Directory(const String &Path)`<br>`String Name(const String &Path)`<br>`String Extension(const String &Path)`<br>`String WithoutExtension(const String &Path)` | Parts of a path. The directory has no `\` at the end, the extension has its dot and can be empty |
| `bool Exists(const String &Path)`<br>`bool DirectoryExists(const String &Path)` | There is such a file, or directory |
| `bool GetInfo(const String &Path, SYSFILEINFO *pOut)` | The size and the time of a file. `false` if it is not there |
| `List<String> InDirectory(const String &Path, bool bDirectories = false)`<br>`List<String> InTree(const String &Path, bool bDirectories = false)` | The complete paths of the files in it, by name, or of the directories. `InTree()` also looks in the directories in it |
| `void MakeDirectory(const String &Path)` | Makes it, and those that it is in |
| `void Copy(const String &From, const String &To)`<br>`void CopyIfChanged(const String &From, const String &To)` | Copies a file. The second one not if the same file has been copied already |
| `void Delete(const String &Path)` | Nothing if it is not there |
| `String ReadText(const String &Path)`<br>`List<String> ReadLines(const String &Path)`<br>`byte *ReadAll(const String &Path, uint *pBytes)` | The whole file, as a text, as lines, or as bytes for `free()` |
| `void WriteText(const String &Path, const String &Text)` | Makes or replaces the file |
| `ui64 TimeNumber(const SYSFILETIME *pTime)`<br>`ui64 CurrentTime()` | A time as a number: a later one is larger |

## Job

| Member | What it does |
|---|---|
| `String Name` | For messages: the source, or the application |
| `String Executable` | The complete path of the application to run |
| `String Arguments` | As on Windows: a word in double quotes can have spaces, and `\"` is a quote |
| `String Directory` | Where it runs |
| `String Output` | The file that it makes |
| `ui64 uStartTime` | When it started, see `Files::CurrentTime()` |
| `String CommandLine() const` | All of it as one text |
| `bool Run(String *pText)` | Runs only this one. `false` if it failed. `pText` gets what it said, without the line breaks at the end |
| `static void RunAll(const List<Job *> &Jobs, void (*pWhenDone)(const Job *pJob) = NULL)` | Runs jobs at the same time, on all CPUs, and calls `pWhenDone` after each. After one fails no others start, and the application ends when those that run have ended |

| Function | What it does |
|---|---|
| `void RunParallel(uint uCount, void (*pDo)(void *pContext, uint uIndex), void *pContext, uint uMost = 0)` | Calls `pDo` with each number below `uCount`, on all CPUs at once, or on `uMost` of them. Returns when all are done |

## ObjectState

| Member | What it does |
|---|---|
| `bool IsCurrent(const Job *pJob)` | The same command made the object from the same files: it does not have to be compiled again |
| `static void Remove(const Job *pJob)` | Before compiling: what is there is not used again, also if the build is stopped |
| `static void Save(const Job *pJob, bool bSavedBefore)`<br>`static void Save(const Job *pJob)` | After compiling. `bSavedBefore`: a source that was changed in the second in which the job started was saved before that, like when an editor saves and then builds. Without it, such an object is compiled again the next time |
| `static String ListPath(const String &Object)` | The file in which the compiler lists the files that it used, for `-MMD -MF` |
