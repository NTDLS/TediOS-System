# CodeTools: clangd and projects

Asks [clangd](Clangd.md), which knows C and C++ like a compiler: what can be at the cursor, where something is defined and used, and what is wrong. And it reads and writes the projects of
[Visual Dev](../Guide/VisualDev.md). Visual Dev, `vdbuild` and [McpServ](../Guide/McpServ.md) use it.

In the [project](../Guide/Building.md#the-project-of-an-application): `Text BuildTools FormFiles CodeTools`.

| Include | What it has |
|---|---|
| `CodeTools/CodeClient.h` | `CodeClient`: talks to `clangd` |
| `CodeTools/Project.h` | `Project`: a `.vdproj` file |
| `CodeTools/Solution.h` | `Solution`: a `.vdsln` file, with several projects |

## Example

Displays what is wrong in a file:

```cpp
#include "Common/sprintf.H"
#include "Common/STDLib.H"
#include "Common/Application/API.h"
#include "Common/CodeTools/CodeClient.h"

class Checker : public CodeClient {
public:
	Checker(void) : bDone(false) { }
	bool bDone;

protected:
	virtual void OnAnswer(uint uQuestion, const DataDocument &Message) { }		//It asks nothing.
	virtual void OnProblems(const String &Path, uint uVersion, const List<CodeProblem> &Problems)
	{
		for(uint uProblem = 0; uProblem < Problems.Count(); uProblem++)
		{
			printf("Line %d: %s\n", Problems[uProblem].iLine + 1, Problems[uProblem].Text.Text());
		}
		this->bDone = true;
	}
};

extern "C" int ApplicationMain(void)
{
	const char *sText = "int main(void)\n{\n\treturn iNothing;\n}\n";
	Checker Check;
	if(!Check.Tell("C:\\Test.cpp", FILEKIND_CPP, 1, sText, strlen(sText)))
	{
		printf("clangd is not there.\n");
		return 1;
	}
	while(!Check.bDone && Check.Read(1000))
	{
	}
	return 0;
}
```

## CodeClient

A class of yours inherits from it, and gets the answers. A line and a column are from 0, and the column is a byte of the text that it was told.

| Member | What it does |
|---|---|
| `static bool IsInstalled()` | Is `clangd` on this system? |
| `void SetProject(const Project *pProject)` | Its settings are for the files in it. The project can change until `Tell()`, and has to stay. `NULL` for none |
| `void SetSolution(const Solution *pSolution)` | The same with several projects: a file gets the settings of the one that it belongs to |
| `bool Tell(const String &Path, FILEKIND eKind, uint uVersion, const char *pText, uint uLength)` | The text of a file, which does not have to be on the disk. It starts `clangd` when it does not run. Nothing happens if it has this version already. `false` if `clangd` is not there, or has crashed three times |
| `void Forget(const String &Path)` | The file was closed. What `clangd` found in it stays, also for questions about other files |
| `void Recheck(const String &Path)` | Other files have changed: looks for problems again, in all files that need it |
| `bool Read(uint uTimeout)` | Handles what has come, and waits up to `uTimeout` milliseconds if there is nothing. `false` if `clangd` has ended: everything is forgotten then. Without `Read()` nothing is received |
| `bool IsRunning() const` | `clangd` was started |
| `const String &WhyNot() const` | After `Tell()` was `false`: why `clangd` does not run, as a sentence for the user |
| `void Stop()` | Terminates it, and forgets everything. The next `Tell()` starts it again |

| For the class that inherits | What it does |
|---|---|
| `uint Ask(const char *sMethod, const String &Path, int iLine, int iColumn, const char *sMore = NULL)` | Sends a question of the Language Server Protocol about a place, like `textDocument/definition`. `sMore`: more parameters as JSON, each with a `,` before it. Returns its number |
| `uint AskSymbols(const String &Query)` | The names in all files that it was told, also those that were closed, and in their headers |
| `void CancelQuestion(uint *puAsked)` | The answer does not matter any more. Nothing if it is 0, and it is 0 afterwards |
| `virtual void OnStarted()` | `clangd` was started |
| `virtual void OnAnswer(uint uQuestion, const DataDocument &Message) = 0` | The answer to a question, in `result`. After an error there is no `result` |
| `virtual void OnProblems(const String &Path, uint uVersion, const List<CodeProblem> &Problems) = 0` | What is wrong in a file, some time after each `Tell()`. It comes without a question, and also when nothing is wrong any more |
| `static const char *TextOf(const DataNode *pNode)` | Its text, `""` if there is none |
| `static String FromUTF8(const char *sText)` | For the font. Line ends stay |
| `static String PathOf(const char *sAddress)` | Of `file:///C:/A.cpp`. Empty if it is not a file |
| `static bool ReadPlace(const DataNode *pPlace, CodePlace *pOut)` | A `Location` of the protocol. `false` if it is not in a file |
| `static uint FindText(const char *pText, uint uLength, uint uFrom, const char *sFind)` | Where it is, `uLength` if it is not there |

`clangd` only knows what is in the files that it was told, and in their headers. So before a question like `textDocument/references`, tell it all files that contain the name, and wait for `OnProblems()` of each.
They can be closed then.

| `CodeProblem` | |
|---|---|
| `bool bError` | `false` for a warning |
| `String Text`<br>`String Note` | What is wrong, and more about it, like where something else with this name is. The note can have several lines, or be empty |
| `int iLine`<br>`int iColumn`<br>`int iEndLine`<br>`int iEndColumn` | Where it starts, and the place after it. Both can be the same |

| `CodePlace` | |
|---|---|
| `String Path`<br>`int iLine`<br>`int iColumn` | A place in a file. The path is complete |

## Project

How an application or library is built, and which files it has. What each setting means is in [Visual Dev](../Guide/VisualDev.md#the-project-file). Paths are from the directory of the project.

```cpp
Project Current;
String Why;
if(!Current.Load("C:\\Projects\\Hello\\Hello.vdproj", &Why))
{
	printf("%s\n", Why.Text());
	return 1;
}
(void)Current.SelectConfiguration("Release");
printf("%s has %u files\n", Current.OutputPath().Text(), Current.Files().Count());
```

| Member | What it does |
|---|---|
| `bool Load(const char *sPath, String *pWhy, bool bFiles = true)` | `false` with the reason, a whole sentence. The project is empty then. `bFiles`: also reads which files there are |
| `bool Save(String *pWhy) const` | Writes it to `Path` |
| `void Clear()`<br>`bool IsOpen() const` | Empties it, and whether it has a `Path` |
| `String Directory() const`<br>`String FullPath(const String &Relative) const`<br>`String RelativePath(const String &Full) const` | Where it is, and the paths of its files. `FullPath()` is empty if it would be too long |

A project has one or more configurations, and one of them is selected:

| Member | What it does |
|---|---|
| `bool SelectConfiguration(const String &Name)`<br>`void SelectConfiguration(uint uIndex)` | `false` if it has none with this name: the first one is selected then |
| `const ProjectConfiguration &Configuration() const`<br>`uint ConfigurationIndex() const` | The one that is selected |
| `String OutputPath() const`<br>`String ObjectsPath() const`<br>`bool IsLibrary() const` | What it makes, and the directory for its objects. It is a library when the output ends with `PROJECT_LIBRARY` (`.bxl`) |
| `List<String> AllDefines() const`<br>`String AllCompilerOptions() const`<br>`String AllLinkerOptions() const` | Those of the project together with those of the configuration |
| `List<String> AllHeaders() const` | The directories for `-I`, for a part of TightOS also those of its source |
| `CODEOPTIONS CodeOptions() const` | For the code that [FormFiles](FormFiles.md) makes |
| `static List<String> ConfigurationNames()` | Those of a new project: *Debug* and *Release* |

Its files are those that are in its directory now:

| Member | What it does |
|---|---|
| `bool ReadFiles()` | Looks again. `true` if they are not the same as before |
| `const List<String> &Files() const`<br>`const List<String> &Directories() const` | Sorted, those of a directory after the directories in it. Empty directories are there too. Not more than `PROJECT_MAX_FILES` |
| `bool FindFile(const String &Relative) const` | Whether it is one of them |
| `bool IsCompiled(const String &Relative) const`<br>`bool IsExcluded(const String &Relative) const`<br>`void SetExcluded(const String &Relative, bool bExcluded)` | A source that is built, and one that is displayed but not built |
| `void HasMoved(const String &From, const String &To)` | A file or directory has another name now: the lists follow. With an empty `To` it is gone |
| `String ResourcesPath(const String &For = String()) const` | Of its `Resources.yaml`, empty without one. `For`: a form, which can have one next to it |
| `static List<String> MadeFrom(const String &Relative)`<br>`bool IsMade(const String &Relative) const` | The header and the source that are made from a form or `Resources.yaml`, and whether a file is one of them |
| `static FILEKIND KindOf(const String &Path)`<br>`static bool IsCompiled(FILEKIND eKind)` | By the extension: `FILEKIND_CPP`, `FILEKIND_C`, `FILEKIND_GAS`, `FILEKIND_NASM`, `FILEKIND_HEADER` or `FILEKIND_OTHER` |
| `static bool Matches(const String &Relative, const List<String> &Patterns, bool bDirectory)`<br>`static const List<String> &UsuallyIgnored()` | Whether one of the patterns is for this path, and what a new project ignores |

| Setting | What it is |
|---|---|
| `String Path`<br>`String Name`<br>`String Intermediate` | The `.vdproj` file (`PROJECT_EXTENSION`), the name, and the directory for the objects |
| `bool bSystem` | It is a part of TightOS, or built like one |
| `List<String> Headers`<br>`List<String> Defines`<br>`List<String> Libraries`<br>`List<String> LibraryDirectories` | Where `#include` looks, `NAME` or `NAME=value`, and libraries that are not in the SDK |
| `bool bWarnings`<br>`String Standard` | All useful warnings, and the version of C++, like `gnu++17` |
| `String CompilerOptions`<br>`String LinkerOptions`<br>`String Arguments` | As they are typed. The arguments are for running it |
| `List<String> Ignored`<br>`List<String> Excluded`<br>`List<String> Links` | Patterns for what does not belong to it and what is not compiled, and files outside of its directory |
| `List<String> SolutionIgnored` | Like `Ignored`, from its solution. Not saved |
| `List<ProjectConfiguration> Configurations` | At least one |

| `ProjectConfiguration` | |
|---|---|
| `String Name`<br>`String Output` | Like `Debug`, and `Bin\Debug\Hello.bxe` |
| `OPTIMIZE eOptimize`<br>`bool bDebug` | `OPTIMIZE_NONE`, `OPTIMIZE_SPEED` or `OPTIMIZE_SIZE` (there are `OPTIMIZE_COUNT`), and information for the debugger |
| `List<String> Defines`<br>`String CompilerOptions`<br>`String LinkerOptions` | Besides those of the project |

What Visual Dev remembers for one person is in a file with `PROJECT_USER_EXTENSION` (`.vduser`).

## Solution

Several projects that belong together. A project that names a library of another one in `Libraries` depends on it.

```cpp
Solution Work;
String Why;
if(Work.Load("C:\\Projects\\Tools.vdsln", &Why) && Work.SelectConfiguration("Release"))
{
	const List<uint> Order = Work.BuildOrder();
	for(uint uProject = 0; uProject < Order.Count(); uProject++)
	{
		printf("%s\n", Work.At(Order[uProject])->Name.Text());
	}
}
```

| Member | What it does |
|---|---|
| `bool Load(const char *sPath, String *pWhy, bool bFiles = true)` | A `.vdsln` file (`SOLUTION_EXTENSION`), or a `.vdproj` file: that is a solution with one project. `false` with the reason, and it is empty then |
| `bool Save(String *pWhy) const` | Only itself, not its projects |
| `void Clear()`<br>`bool IsOpen() const`<br>`bool IsSaved() const` | Empties it, whether there is something in it, and whether it has a file of its own |
| `String Name() const`<br>`String Directory() const`<br>`String MainPath() const` | The path is that of its file, or of the only project |
| `String FullPath(const String &Relative) const`<br>`String RelativePath(const String &Full) const` | From its directory |
| `uint Count() const`<br>`Project *At(uint uProject)`<br>`const Project *At(uint uProject) const` | Its projects |
| `bool IsAvailable(uint uProject) const`<br>`const String &Reason(uint uProject) const` | A project whose file can not be read stays in the list, with the reason |
| `int IndexOf(const Project *pProject) const`<br>`int IndexOfPath(const String &Path) const`<br>`int Find(const String &Name) const` | -1 if it is not there |
| `bool Add(const String &Path, String *pWhy, bool bFiles = true)`<br>`void Remove(uint uProject)`<br>`void Sort()` | Changes the list, but not the file. `Sort()` is by name, and the indexes are others then |
| `bool Reload(uint uProject)` | The file of the project was changed, or is there now. `false`, with `Reason()`, if it can not be read |
| `Project *ProjectOf(const String &Path)`<br>`const Project *ProjectOf(const String &Path) const` | The one that a file belongs to, `NULL` if there is none |
| `uint StartupIndex() const`<br>`Project *Startup()`<br>`void SetStartup(uint uProject)` | The project that runs |
| `List<String> ConfigurationNames() const`<br>`const String &Configuration() const`<br>`bool SelectConfiguration(const String &Name)` | For all projects. `false` if none has it. A project without it takes its first one |
| `List<uint> Dependencies(uint uProject) const`<br>`List<uint> BuildOrder() const` | The projects whose libraries it uses, and all that are available, those that others need first |
| `static bool IsSolutionFile(const String &Path)` | Whether it is a `.vdsln` or a `.vdproj`, by the extension |
| `String Path`<br>`List<String> Ignored` | Its file, and what all its projects ignore |
