# The Trash Bin

`Source/Common/Trash`. Deleted files and directories that can be restored. [Explore](../Guide/Applications.md#explore), [Desktop](../Guide/Desktop.md#the-trash-bin) and
Visual Dev put there what the user deletes, and any application can. It needs no forms. Name `Trash` in the [`Build.bat`](../Guide/Building.md).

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
| `Directory(sOut)` | The directory of the trash, like `C:\Trash`, also when it is not there yet. Room for `APPLICATION_MAX_PATH` |
| `Prepare()` | Makes that directory if it is not there |
| `IsTrash(sPath)`, `IsInside(sPath)` | Is it that directory, or something in it? |
| `CanPut(sPath)` | Can it go to the trash? Not what is there already, not a directory that has the trash in it, and nothing when the disk of the trash can not be written |
| `Put(sPath, pOperation)` | Moves a file, or a directory with everything in it, to the trash |
| `List(&Items)` | What is in it, the newest first |
| `IsEmpty()` | Quick, for an icon |
| `Signature()` | Another number when something was added or taken away. Quick, for a timer |
| `Restore(pItem, sTo, pOperation)` | Moves it back to where it was, or to `sTo`. Makes directories of the path that are gone. Never replaces anything: that is `SFSERROR_EXISTS` |
| `FreePath(sPath, sOut)` | A name that is free: `Notes (2).txt` when `Notes.txt` is there |
| `Delete(pItem, pOperation)`, `Empty(pOperation)` | Deletes one, or everything, for good |

All paths are complete ones. `pOperation` is a [`FILEOPERATION`](Files.md#copying-moving-and-deleting), and can be left out: it has the reason when the result is `false`, and its
`OnProgress()` can display how far it is, or stop it. What is on another disk than the trash is copied and then deleted, which can take long.

| Member of `TRASHITEM` | Meaning |
|---|---|
| `uId` | Its number. No other one ever gets it |
| `sOriginal` | The complete path that it had |
| `sPath` | Where it is now |
| `bDirectory` | Is it a directory? |
| `uSize` | In bytes. Of a directory: of everything in it |
| `Deleted` | When it was put there, a `SYSFILETIME` |

`TrashList` has `Count()`, `Get(uIndex)` and `Find(sPath)`, which looks for a path in the trash.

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
