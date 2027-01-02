# StartupFile: what runs when TightOS starts

`StartupFile/StartupFile.h` reads and changes `System\Startup.yaml`. The shell uses it to start the applications, and the application
[Startup](../Guide/Applications.md#startup) to display them. What the file can have is in [the shell](../Guide/Shell.md#startupyaml).

In the [project](../Guide/Building.md#the-project-of-an-application): `Text StartupFile`.

## Example

Adds an application that runs at each start:

```cpp
#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/StartupFile/StartupFile.h"

extern "C" int ApplicationMain(void)
{
	StartupFile *pFile = new StartupFile();	//Too large for the stack.
	char sWhy[STARTUPFILE_WHY_SIZE] = "There is not enough memory.";
	StartupEntry New;
	strcpy(New.sApplication, "notepad");
	New.FillName();
	const bool bAdded = New.SetArguments("C:\\Notes.txt") && pFile->Load(sWhy) && pFile->Add(&New) && pFile->Save(sWhy);
	if(!bAdded)
	{
		printf("%s\n", sWhy);
	}
	delete pFile;
	return bAdded ? 0 : 1;
}
```

## StartupFile

| Member | What it does |
|---|---|
| `bool Load(char *sWhy)` | Reads the file. False when it has a mistake: `sWhy` says which one, and there are no entries. Having no file is right |
| `bool Save(char *sWhy)` | Writes it. False when that failed, the old file is still there then |
| `bool Changed() const` | The file is another one than at the last `Load()` or `Save()` |
| `const char *Path() const`<br>`const char *SearchPath() const` | The path of the file, and the directories for `PATH`, with `;` |
| `uint Count() const`<br>`const StartupEntry *Entry(uint uIndex) const` | The entries, from the first that starts to the last |
| `bool Add(const StartupEntry *pEntry)`<br>`bool Set(uint uIndex, const StartupEntry *pEntry)` | Copy it. False without memory, or with more than `STARTUPFILE_MAX_ENTRIES` (256) |
| `void SetEnabled(uint uIndex, bool bEnabled)`<br>`void Remove(uint uIndex)`<br>`void Swap(uint uIndex, uint uOther)` | Change the list |
| `bool AddPath(const char *sDirectory)`<br>`void RemovePath(const char *sDirectory)` | A directory of `path:`. The comment of the line stays |
| `bool UpdateSearchPath() const` | Puts the directories of `path:` that the `PATH` of this application does not have in front of it. `false` if it could not be changed |
| `static bool FindFile(char *sOut)` | The path of the file on the disk that TightOS started from, or else on `C:` |

Nothing is written before `Save()`. That keeps the comments: only an entry that was changed with `Set()` is written again as a whole, and `SetEnabled()` changes one word. The
new text is read before it replaces the file, to be sure that it gives the same entries.

## StartupEntry

| Member | What it does |
|---|---|
| `char sName[STARTUPFILE_NAME_SIZE]` | What is displayed. When the file has none, it is that of the application |
| `char sApplication[APPLICATION_MAX_PATH]` | A name that is in `PATH`, or a path. Also a batch file |
| `char sDirectory[APPLICATION_MAX_PATH]` | Where it starts, empty for the directory of the shell |
| `bool bEnabled` | It starts |
| `bool bWait` | The next one only starts when this one has exited |
| `bool SetArguments(const char *sArguments)`<br>`const char *Arguments() const` | The arguments, of any length. `false` without memory |
| `bool Copy(const StartupEntry *pFrom)` | Makes it the same as another one. `false` without memory |
| `bool IsSame(const StartupEntry *pOther) const` | All of it is the same |
| `void FillName()` | Without a name it gets that of its application: `Notepad` for `C:\Apps\Notepad\Notepad.bxe` |

| Constant | Value | Meaning |
|---|---|---|
| `STARTUPFILE_NAME` | `System\Startup.yaml` | The file, on the disk of TightOS |
| `STARTUPFILE_NAME_SIZE` | 64 | Characters of a name, with the zero at the end |
| `STARTUPFILE_WHY_SIZE` | 512 | Room for the reason of an error |
| `STARTUPFILE_MAX_ENTRIES` | 256 | The most entries |
