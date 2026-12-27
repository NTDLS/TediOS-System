# The Trash Bin

`Source/Common/Trash`. Deleted files and directories that can be restored. [Explore](../Guide/Applications.md#explore), [Desktop](../Guide/Desktop.md#the-trash-bin) and
Visual Dev put there what the user deletes, and any application can. It needs no forms. Name `Trash` in the [project](../Guide/Building.md#the-project-of-an-application).

```cpp
#include "Common/Application/API.h"
#include "Common/STDLib.H"
#include "Common/Trash/Trash.h"

extern "C" int ApplicationMain(void)
{
	FILEOPERATION Operation;
	memset(&Operation, 0, sizeof(Operation));
	if(!TrashBin::Put("C:\\Notes.txt", &Operation))
	{
		printf("\n%s %s: %s.", Operation.sFailed, Operation.sPath, FileSystem::ErrorText(Operation.uError));
		return 1;
	}
	TrashList Items;
	if(TrashBin::List(&Items) && Items.Count())
	{
		const TRASHITEM *pItem = Items.Get(0);	//The newest one.
		printf("\n%s, %u bytes, is in %s now.", pItem->sOriginal, (uint)pItem->uSize, pItem->sPath);
		return TrashBin::Restore(pItem) ? 0 : 1;	//To where it was.
	}
	return 1;
}
```

| Member of `TrashBin` | What it does |
|---|---|
| `void Directory(char *sOut)` | The directory of the trash, like `C:\Trash`, also when it is not there yet. Room for `APPLICATION_MAX_PATH` |
| `bool Prepare()` | Makes that directory if it is not there |
| `bool IsTrash(const char *sPath)`<br>`bool IsInside(const char *sPath)` | Is it that directory, or something in it? |
| `bool CanPut(const char *sPath)` | Can it go to the trash? Not what is there already, not a directory that has the trash in it, and nothing when the disk of the trash can not be written |
| `bool Put(const char *sPath, FILEOPERATION *pOperation = NULL)` | Moves a file, or a directory with everything in it, to the trash |
| `bool List(TrashList *pOut)` | What is in it, the newest first |
| `bool IsEmpty()` | Quick, for an icon |
| `uint Signature()` | Another number when something was added or taken away. Quick, for a timer |
| `bool Restore(const TRASHITEM *pItem, const char *sTo = NULL, FILEOPERATION *pOperation = NULL)` | Moves it back to where it was, or to `sTo`. Makes directories of the path that are gone. Never replaces anything: that is `SFSERROR_EXISTS` |
| `bool FreePath(const char *sPath, char *sOut)` | A name that is free: `Notes (2).txt` when `Notes.txt` is there |
| `bool Delete(const TRASHITEM *pItem, FILEOPERATION *pOperation = NULL)`<br>`bool Empty(FILEOPERATION *pOperation = NULL)` | Deletes one, or everything, for good |

All paths are complete ones. `pOperation` is a [`FILEOPERATION`](Files.md#copying-moving-and-deleting), and can be left out: it has the reason when the result is `false`, and its
`OnProgress()` can display how far it is, or stop it. What is on another disk than the trash is copied and then deleted, which can take long.

| Member of `TRASHITEM` | Meaning |
|---|---|
| `uint uId` | Its number. No other one ever gets it |
| `char sOriginal[APPLICATION_MAX_PATH]` | The complete path that it had |
| `char sPath[APPLICATION_MAX_PATH]` | Where it is now |
| `bool bDirectory` | Is it a directory? |
| `ui64 uSize` | In bytes. Of a directory: of everything in it |
| `SYSFILETIME Deleted` | When it was put there, a `SYSFILETIME` |

| Member of `TrashList` | What it does |
|---|---|
| `uint Count() const` | How many there are |
| `const TRASHITEM *Get(uint uIndex) const` | One of them, from 0 to `Count() - 1` |
| `const TRASHITEM *Find(const char *sPath) const` | By where it is now. `NULL` if there is none |
| `TRASHITEM *Add()` | For `TrashBin` itself: a new one, all zeros. `NULL` without memory |
| `void Clear()` | Makes the list empty |

`FileSystem::DeleteFile()`, `DeleteTree()` and the commands of the shell do not use the trash: they delete for good.

## In forms

[FileCommands](../Libraries/FileTools.md#the-trash-bin) has all of this for the user, with the questions, and `TrashView` is the list.

## On the disk

`trashDirectory` in [`System\Preferences.yaml`](Preferences.md) is the directory, `C:\Trash` if it is not there. It is made when something is deleted for the first time.

| Path | What it is |
|---|---|
| `C:\Trash\17\Notes.txt` | Something that was deleted. Each has a directory of its own, with its number, so that two files with the same name can be there |
| `C:\Trash\Trash.db` | A hidden [SQLite](../Libraries/SQLite.md) database with where each of them was |

The table of the database:

```sql
CREATE TABLE Items (Id INTEGER PRIMARY KEY AUTOINCREMENT, Original TEXT NOT NULL, Name TEXT NOT NULL,
	Directory INTEGER NOT NULL, Size INTEGER NOT NULL, Deleted TEXT NOT NULL);
```

Several applications can use the trash at the same time. The files are what counts: when the database is damaged it becomes `Damaged.db`, and a new one is made. What has
no row in it is still listed, and is restored to the directory `Restored` of that disk.
