# CodeTools: clangd and projects

Asks [clangd](Clangd.md), which knows C and C++ like a compiler: what can be at the cursor, where something is defined and used, and what is wrong. And it reads and writes the projects of
[Visual Dev](../Guide/VisualDev.md). Visual Dev, `vdbuild` and [McpServ](../Guide/McpServ.md) use it.

In `Build.bat`: `Text BuildTools FormFiles CodeTools`.

| Include | What it has |
|---|---|
| `CodeTools/CodeClient.h` | `CodeClient`: talks to `clangd` |
| `CodeTools/Project.h` | `Project`: a `.vdproj` file |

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
| `bool Tell(const String &Path, FILEKIND eKind, uint uVersion, const char *pText, uint uLength)` | The text of a file, which does not have to be on the disk. It starts `clangd` when it does not run. Nothing happens if it has this version already. `false` if `clangd` is not there, or has crashed three times |
| `void Forget(const String &Path)` | The file was closed. What `clangd` found in it stays, also for questions about other files |
| `void Recheck(const String &Path)` | Other files have changed: looks for problems again, in all files that need it |
| `bool Read(uint uTimeout)` | Handles what has come, and waits up to `uTimeout` milliseconds if there is nothing. `false` if `clangd` has ended: everything is forgotten then. Without `Read()` nothing is received |
| `bool IsRunning() const` | `clangd` was started |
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

The files of an application and how it is built. What each setting means is in [Visual Dev](../Guide/VisualDev.md). Paths are from the directory of the project.

| Member | What it does |
|---|---|
| `bool Load(const char *sPath, String *pWhy)` | `false` with the reason, a whole sentence. The project is empty then |
| `bool Save(String *pWhy) const` | Writes it to `Path` |
| `void Clear()`<br>`bool IsOpen() const` | Empties it, and whether it has a `Path` |
| `String Directory() const`<br>`String FullPath(const String &Relative) const`<br>`String RelativePath(const String &Full) const` | Where it is, and the paths of its files. `FullPath()` is empty if it would be too long |
| `String OutputPath() const`<br>`bool IsLibrary() const` | What it makes. It is a library when the output ends with `PROJECT_LIBRARY` (`.bxl`) |
| `String ResourcesPath() const` | Of its `Resources.yaml`, empty without one |
| `List<String> MadeFrom(const String &Relative) const`<br>`bool IsMade(const String &Relative) const` | The header and the source that are made from a form or `Resources.yaml`, and whether a file is one of them |
| `bool FindFile(const String &Relative, uint *pFolder = NULL, uint *pFile = NULL) const`<br>`ProjectFolder *FindFolder(const char *sName, bool bCreate)` | A file or a folder in it. `NULL` if there is no such folder |
| `void AddFile(const String &Relative, const char *sFolder = NULL)`<br>`void RemoveFile(uint uFolder, uint uFile)`<br>`void RemoveFolder(uint uFolder)` | Changes the list. Without a folder, a new file goes to the one for its kind: `FOLDER_SOURCES`, `FOLDER_HEADERS` or `FOLDER_OTHERS` |
| `static FILEKIND KindOf(const String &Path)`<br>`static bool IsCompiled(FILEKIND eKind)` | By the extension: `FILEKIND_CPP`, `FILEKIND_C`, `FILEKIND_GAS`, `FILEKIND_NASM`, `FILEKIND_HEADER` or `FILEKIND_OTHER` |
| `String Path`<br>`String Name`<br>`String Output`<br>`String Intermediate` | The `.vdproj` file (`PROJECT_EXTENSION`), the name, the file that it makes, and the directory for the objects |
| `List<ProjectFolder> Folders` | Each `ProjectFolder` has a `String Name` and a `List<String> Files`. It is not a directory on the disk |
| `List<String> Headers`<br>`List<String> Defines`<br>`List<String> Libraries`<br>`List<String> LibraryDirectories` | Where `#include` looks, `NAME` or `NAME=value`, and libraries that are not in the SDK |
| `OPTIMIZE eOptimize`<br>`bool bWarnings`<br>`bool bDebug`<br>`String Standard` | `OPTIMIZE_NONE`, `OPTIMIZE_SPEED` or `OPTIMIZE_SIZE` (there are `OPTIMIZE_COUNT`), all useful warnings, for the debugger, and the version of C++, like `gnu++17` |
| `String CompilerOptions`<br>`String LinkerOptions`<br>`String Arguments` | As they are typed. The arguments are for running it |
