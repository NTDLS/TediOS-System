# Files

`API/File.h` reads and writes a file. `API/FileSystem.h` has everything else: copying, moving, deleting, directories,
names, sizes and disks.

A path can be complete, like `C:\Folder\File.txt`, or relative to the current directory of the application, like `File.txt` or `..\File.txt`. One that starts
with `\` is from the root of the current disk. [FullPath()](Applications.md#paths) makes a complete one, for example to display or to keep it.

## Example

```cpp
#include "Common/Application/API.h"
#include "Common/STDLib.H"
#include "Common/sprintf.H"

//Lists a directory, the current one if none is given.
static void List(const char *sDirectory)
{
	SYSFILEINFO Info[16];
	uint uPosition = 0;				//The kernel keeps its place in here.
	uint uCount;
	while((uCount = FileSystem::ReadDirectory(sDirectory, &uPosition, Info, 16)) != 0 && uCount != FILE_ERROR)
	{
		for(uint uFile = 0; uFile < uCount; uFile++)
		{
			const SYSFILEINFO *pInfo = &Info[uFile];
			printf("\n%04d-%02d-%02d %10llu %s%s", pInfo->Modified.uYear, pInfo->Modified.uMonth, pInfo->Modified.uDay,
				pInfo->uSize, pInfo->sName, (pInfo->uAttributes & FILEATTRIB_DIRECTORY) ? "\\" : "");
		}
	}
	if(uCount == FILE_ERROR)
	{
		printf("\n%s: %s", sDirectory, FileSystem::LastErrorText());
	}
}

extern "C" int ApplicationMain(void)
{
	char sPath[APPLICATION_MAX_PATH];
	char sName[APPLICATION_MAX_PATH];
	if(!GetFileArgument(sName) || !FullPath(sName, sPath))
	{
		return 1;
	}
	List(sPath);

	//Add a line to a log.
	File Log;
	const char *sLine = "Listed a directory.\r\n";
	if(!Log.Open("C:\\List.log", FILE_WRITE | FILE_CREATE | FILE_APPEND) || Log.Write(sLine, strlen(sLine)) != strlen(sLine))
	{
		printf("\nC:\\List.log: %s", FileSystem::LastErrorText());
		return 1;
	}
	return 0;						//Log closes itself.
}
```

## File

| Member | What it does |
|---|---|
| `File()`<br>`File(const char *sPath, uint uMode)` | Closed, or opened at once: ask `IsOpen()` |
| `bool Open(const char *sPath, uint uMode)` | Opens it, after closing the one that was open. `false` if it failed |
| `void Close()` | Closes it. The destructor does too |
| `bool IsOpen()` | It is open |
| `uint Read(void *pOut, uint uBytes)` | Returns how many bytes it read, 0 at the end, or `FILE_ERROR` |
| `uint Write(const void *pIn, uint uBytes)` | Returns how many bytes it wrote. Fewer than asked, or `FILE_ERROR`, means that it failed, like on a full disk |
| `bool Seek(ui64 uPosition)` | Goes to a byte, from 0. `false` past the end. Positions and sizes are `ui64`: files can be larger than 4 GB |
| `bool SetSize(ui64 uSize)` | Makes the file smaller: what is after that is gone. Needs `FILE_WRITE` |
| `ui64 Size()` | How large it is now, also after another handle changed it. `FILE_NO_SIZE` when it is not open |
| `bool Lock(ui64 uStart, ui64 uLength, uint uMode, uint uTimeout = 0)` | [Locks bytes](#sharing-a-file), or unlocks them. `false` when another handle still has a lock there after `uTimeout` ms (default 0: it does not wait) |
| `bool Sync()` | Returns when what was written is on the disk. Without it, the [write cache](../Kernel/DiskCache.md) writes it within 2 seconds. For what must survive the power going out, like the end of a transaction |

| Mode | Meaning |
|---|---|
| `FILE_READ` | To read |
| `FILE_WRITE` | To write |
| `FILE_CREATE` | Makes the file if it does not exist |
| `FILE_TRUNCATE` | Empties it first. Needs `FILE_WRITE` |
| `FILE_APPEND` | Starts at the end |
| `FILE_SHARED` | Others can have it open at the same time with `FILE_SHARED`, also to write. See [Sharing a file](#sharing-a-file) |

| To | Use |
|---|---|
| Read a file | `FILE_READ` |
| Write a new one, or replace it | `FILE_WRITE \| FILE_CREATE \| FILE_TRUNCATE` |
| Add to it | `FILE_WRITE \| FILE_CREATE \| FILE_APPEND` |
| Change a part of it | `FILE_READ \| FILE_WRITE`, with `Seek()` |

A file can be open several times to read, or once to write, unless all of them use `FILE_SHARED`. Lines end with `\n` or `\r\n`: the bytes are
read and written as they are.

### Sharing a file

With `FILE_SHARED`, several handles, of one process or of several, can read and write the same file. Each sees what the others wrote as soon as
the call returns, and `Size()` says how large the file is now. A handle without `FILE_SHARED` still gets `SFSERROR_IN_USE` while a shared one
is open, and the other way around.

Locks say who may do what. They are on bytes, and can be past the end of the file:

| Mode | Meaning |
|---|---|
| `FILE_LOCK_SHARED` | Others can also have a shared lock on these bytes, but no exclusive one |
| `FILE_LOCK_EXCLUSIVE` | Others can have no lock on them |
| `FILE_LOCK_NONE` | Unlocks them. Also a part of a lock |

```cpp
File Data("C:\\Shop\\Stock.dat", FILE_READ | FILE_WRITE | FILE_SHARED);
if(!Data.Lock(0, 1, FILE_LOCK_EXCLUSIVE, 5000))	//Byte 0 says: I change the file. Waits up to 5 seconds for others.
{
	return false;
}
Data.Seek(Data.Size());
Data.Write(sLine, strlen(sLine));
Data.Lock(0, 1, FILE_LOCK_NONE);
```

- A lock belongs to the handle: two handles of one process keep each other out too. Closing the handle unlocks everything, also when the
  process exits or crashes.
- Locking a range again changes it: an exclusive lock can become a shared one, and the other way around when nobody else has one there.
- Reading and writing do not look at locks. They only work when every handle locks before it reads or writes.
- A handle has at most `FILE_MAX_LOCKS` (8) ranges. Ranges are 64 bits, like positions.
- A lock that waits wakes up as soon as any handle unlocks, closes with a lock, or locks something (the range may be free in another way
  then), and tries again. It does not wait in a queue: who gets the lock after a wait is chance. Ending the process ends the wait.
- `SYS_FILE_WAITUNLOCK` waits only for that moment, up to a time, without locking. SQLite's busy handler uses it.
- A handle whose file another handle made smaller reads nothing past the new end, and can not write there before it uses `Seek()`.
- On a CD every lock works: nobody can change the file.

[SQLite](../Libraries/SQLite.md) uses this, so that several connections can use one database.

## FileSystem

| Member | What it does |
|---|---|
| `bool OtherFile(const char *sPath, bool (*pIsWanted)(const char *sName), int iStep, char *sOut)` | The next file of the directory of `sPath` by name (1), or the one before (-1), of those for which `pIsWanted(sName)` is `true`. After the last one comes the first one. `false` if there is none |
| `bool GetFileInfo(const char *sPath, SYSFILEINFO *pOut)` | Everything about a file or directory, a `SYSFILEINFO`. `false` if it does not exist |
| `uint ReadDirectory(const char *sPath, uint *uPosition, SYSFILEINFO *pOut, uint uMaxCount)` | The next files of a directory: how many, 0 at the end, or `FILE_ERROR`. Start with `uPosition = 0`. In no particular order, without `.` and `..` |
| `bool CreateDirectory(const char *sPath)` | Makes a directory. The one it is in must exist |
| `bool DeleteFile(const char *sPath)` | Deletes a file, for good. What a user deletes should go to the [Trash Bin](Trash.md) |
| `bool DeleteDirectory(const char *sPath)` | Deletes an empty directory |
| `CopyFile()`, `CopyTree()`, `CountTree()`, `DeleteTree()`, `Move()` | [Files and whole directories](#copying-moving-and-deleting) |
| `bool Rename(const char *sFrom, const char *sTo)` | Renames or moves a file or directory, on the same disk. Never replaces one that exists. `Move()` also goes to another disk |
| `bool SetFileTime(const char *sPath, const SYSFILETIME *pModified)` | When it was changed last, in UTC. The file must be closed |
| `bool SetAttributes(const char *sPath, uint uAttributes)` | Which of `FILEATTRIB_HIDDEN` and `FILEATTRIB_READONLY` it has now. Take those of `GetFileInfo()` and change one |
| `bool MakeTemporary(const char *sPath, char *sOut)`<br>`bool Replace(const char *sTemporary, const char *sPath)` | [Saving safely](#saving-without-losing-the-old-file) |
| `uint LastError()`<br>`const char *LastErrorText()`<br>`const char *ErrorText(uint uError)` | Why the last call failed, see [Errors](#errors) |
| `uint ListDisks(SYSDISKINFO *pOut, uint uMaxCount)` | All disks with a letter, as `SYSDISKINFO`. Returns how many |
| `char GetBootDisk()` | The drive letter of the disk that TightOS started from: the CD, or the disk with the files of the boot loader. 0 if it is not known |
| `bool GetFreeSpace(const char *sPath, ui64 *uBytes)` | The free space of the disk of a path |
| `bool Sync(const char *sPath = NULL)` | Returns when what was written to the disk of a path is on it. NULL: all disks |
| `void GetCache(SYSIOCACHEINFO *pOut)`<br>`bool SetCache(const SYSIOCACHESETTINGS *pSettings)` | The [write cache](../Kernel/DiskCache.md): its settings and counters, and new settings until the system restarts |
| `bool GetDisk(const char *sPath, SYSSFSDISKINFO *pOut)`<br>`bool FormatDisk(ushort uChannel, ushort uDisk, DISKPROGRESSCALLBACK pCallback, void *pUserData)`<br>`bool WriteBootCode(const char *sPath, const void *pCode, uint uBytes, bool bUefi)` | See [Disks](Disks.md) |

While a directory is read, do not make or delete files in it: collect the names first.

### SYSFILEINFO

| Member | Meaning |
|---|---|
| `char sName[FILE_MAX_NAME]` | The name, without the path. UTF-8, up to `FILE_MAX_NAME` (256) bytes with the 0 |
| `uint uAttributes` | `FILEATTRIB_DIRECTORY` (2), `FILEATTRIB_READONLY` (4), `FILEATTRIB_HIDDEN` (8). `FILEATTRIB_USED` (1) is always there |
| `ui64 uSize` | In bytes, 0 for a directory |
| `SYSFILETIME Created`<br>`SYSFILETIME Modified` | A `SYSFILETIME`: `uYear`, `uMonth`, `uDay`, `uHour`, `uMinute`, `uSecond`. In UTC, see [Preferences](Preferences.md) for the clock of the user |

Explore and Desktop only display a hidden file when the [user wants to see those](../Guide/Desktop.md#hidden-files). Nothing else treats it differently: it can be opened, and `dir` lists it.
A copy of a hidden file is hidden too, and so is the new file after `Replace()`.

### SYSDISKINFO

| Member | Meaning |
|---|---|
| `char cLetter` | Like `'C'` |
| `byte uType` | `DISKTYPE_HARD` (1), `DISKTYPE_CD` (2), `DISKTYPE_BOOT` (3), or `DISKTYPE_SERVED` (4): one that [an application provides](DriveServer.md) |
| `bool bReadOnly` | It can not be written |
| `ui64 uCapacity` | In bytes, 0 if it is not known, like for a CD |
| `ui64 uFree` | In bytes |
| `char sName[DISK_NAME_SIZE]` | Of `DISKTYPE_SERVED`, like `C on LAPTOP`. Empty for the others |

`CD_DISK_LETTER` is `'D'`, and `BOOT_DISK_LETTER` is `'X'`.

## Watching a directory

A program that shows what is in a directory asks the kernel to tell it about changes, and does not read the directory again and again:

```cpp
const uint uWatch = FileSystem::Watch("C:\\Temp");
SYSFILEEVENT Event;
while(FileSystem::NextChange(uWatch, &Event))	//Waits for the next one. Ctrl+C ends it.
{
	printf("\n%u %s", Event.uAction, Event.sName);
}
FileSystem::StopWatching(uWatch);
```

| Function | What it does |
|---|---|
| `uint FileSystem::Watch(const char *sPath, uint uFlags = 0)` | Starts watching a directory. With `FILEWATCH_SUBTREE` also everything below it. 0 if it is no directory |
| `bool FileSystem::NextChange(uint uWatch, SYSFILEEVENT *pOut, uint uTimeout = WAIT_FOREVER)` | The next event, `false` when the time is up. A timeout of 0 does not wait |
| `bool FileSystem::HasChanged(uint uWatch)` | Takes all events that wait, `true` if there was one. For a timer that reads the directory again |
| `void FileSystem::StopWatching(uint uWatch)` | Ends it. It also ends with the process |

A watch is a [channel](Channels.md), so `Channel::Wait()` waits for several watches and other channels at once.

| `uAction` | `sName`, within the watched directory |
|---|---|
| `FILEEVENT_ADDED` | A new file or directory |
| `FILEEVENT_REMOVED` | One that was deleted |
| `FILEEVENT_CHANGED` | A file that was written or made shorter, or whose time or attributes were set. It comes while the file is still open |
| `FILEEVENT_RENAMED_FROM`, `FILEEVENT_RENAMED_TO` | The old and the new name. Something moved in from elsewhere is only the second one |
| `FILEEVENT_OVERFLOW` | Empty. More than `FILEWATCH_MAX_QUEUED` (256) events waited and some are lost: read the directory again |
| `FILEEVENT_GONE` | Empty. The watched directory was deleted or renamed, nothing more comes |

The same event twice in a row, like many writes to one file, is kept once. Events are about what programs do: not about what the kernel
writes itself, like its log, nor about a disk that is formatted, repaired or taken out. `FileSystem::GetChanges()` of a
[disk](Disks.md) notices those too.

## Copying, moving and deleting

| Member | What it does |
|---|---|
| `bool CopyFile(const char *sFrom, const char *sTo, FILEOPERATION *pOperation = NULL)` | Copies a file, and replaces `sTo`. When it fails or is stopped, `sTo` is deleted: never half a file |
| `bool CopyTree(const char *sFrom, const char *sTo, FILEOPERATION *pOperation = NULL)` | Also a directory, with everything in it. `sTo` is the new name. A directory that exists is added to |
| `bool CountTree(const char *sPath, FILEOPERATION *pOperation)` | Adds the size of everything in it to `uTotal`, to display how far a copy is |
| `bool DeleteTree(const char *sPath, FILEOPERATION *pOperation = NULL)` | Also a directory, with everything in it, for good |
| `bool Move(const char *sFrom, const char *sTo, FILEOPERATION *pOperation = NULL)` | Renames on the same disk. To another disk it copies, and then deletes the original. Never replaces anything |

`pOperation` can be left out. With it, the application knows why it failed, can display how far it is, and can stop it:

```cpp
static bool ShowProgress(FILEOPERATION *pOperation)
{
	printf("\n%s, %llu KB", pOperation->sPath, pOperation->uDone / 1024);
	return !Keyboard::KillCommand();	//Ctrl+C stops it.
}

static bool Backup(void)
{
	FILEOPERATION Operation;
	memset(&Operation, 0, sizeof(Operation));
	Operation.OnProgress = ShowProgress;
	if(!FileSystem::CopyTree("C:\\Pictures", "D:\\Pictures", &Operation))
	{
		printf("\n%s %s: %s", Operation.sFailed, Operation.sPath, FileSystem::ErrorText(Operation.uError));
		return false;
	}
	return true;
}
```

| Member of `FILEOPERATION` | Meaning |
|---|---|
| `bool (*OnProgress)(FILEOPERATION *pOperation)` | Called for every 64 KB of a copy, everything that is deleted, and every directory that is counted. Return `false` to stop. Can be `NULL` |
| `void *pUserData` | For `OnProgress()` |
| `bool bKeepTimes` | The copies get the times of what they are copied from, as if it was moved |
| `ui64 uDone` | The bytes that were copied. It is only added to, so that one operation can count several calls |
| `ui64 uTotal` | What `CountTree()` counted, in bytes |
| `uint uError` | Why it failed. `SFSERROR_CANCELED` when `OnProgress()` stopped it |
| `const char *sFailed` | What failed, like `Could not read`. `sPath` follows |
| `char sPath[APPLICATION_MAX_PATH]` | Where it failed. In `OnProgress()`, what is copied or deleted now |

Do not use `LastError()` after these: cleaning up has changed it. When `CopyTree()` fails, the files that were already copied stay. `Move()` takes
them away again, and the original is only deleted after everything was copied.

## Names with * and ?

`*` stands for any characters, and `?` for one. Capitals do not matter. The [file commands](../Guide/Shell.md#files) of the shell use this.

| Function of `FileSystem` | What it does |
|---|---|
| `bool HasPattern(const char *sPath)` | There is a `*` or a `?` in it |
| `bool MatchesPattern(const char *sName, const char *sPattern)` | `MatchesPattern("Notes.txt", "*.txt")` is `true` |
| `SYSFILEINFO *ListMatches(const char *sPath, uint *pCount)` | The files and directories that match the last part of a complete path, like `C:\Folder\*.txt`, by name, as `SYSFILEINFO`. Release them with `free()`. `NULL` if the directory can not be read |
| `void RealCase(char *sPath)` | Gives each name in a complete path the capitals that it has on the disk: `c:\apps` becomes `C:\Apps`. What is not there stays as it is |

## Lines of text

`TextInput` reads a file, or the input of the application, line by line:

```cpp
TextInput Input;
const char *sLine;
uint uLength;
if(Input.Open(sPath))			//NULL for the input.
{
	while((sLine = Input.ReadLine(&uLength)) != NULL)
	{
		//Without its end, but with a null.
	}
}
```

| Member | What it does |
|---|---|
| `bool Open(const char *sPath)` | A complete path, or `NULL` for what comes from a `\|` or `<` |
| `const char *ReadLine(uint *pLength)` | The next line, of any length. It stays until the next call. `NULL` at the end |
| `uint Read(void *pOut, uint uBytes)` | Bytes instead of lines. Do not mix the two |
| `bool Failed() const` | The end came too early: the file could not be read, or there was no memory |

## Saving without losing the old file

Writing over a file loses it when the disk is full or the power goes off. Write a new one next to it first:

```cpp
static bool SaveText(const char *sPath, const char *sText)
{
	char sTemporary[APPLICATION_MAX_PATH];
	if(!FileSystem::MakeTemporary(sPath, sTemporary))
	{
		return false;
	}
	File Out;
	const uint uLength = strlen(sText);
	const bool bOk = Out.Open(sTemporary, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE) && Out.Write(sText, uLength) == uLength;
	Out.Close();
	if(!bOk || !FileSystem::Replace(sTemporary, sPath))
	{
		FileSystem::DeleteFile(sTemporary);
		return false;
	}
	return true;
}
```

`MakeTemporary()` only makes up a name that does not exist yet, another one for each thread and process that asks. `Replace()` gives the new file the name of the old one.
`TextFile::Save()`, `ScintillaEditor::SaveFile()` and `ImageWriter::Save()` do all of this.

## Errors

`LastErrorText()` is a sentence to display to the user. `LastError()` is one of these. Ask right after the call that failed, before closing
or deleting anything: each call changes it. Each thread has its own.

| Error | Value | Meaning |
|---|---|---|
| `SFSERROR_NONE` | 0 | It worked |
| `SFSERROR_NO_DISK` | 1 | There is no formatted disk with that letter |
| `SFSERROR_NOT_FOUND` | 2 | The file does not exist |
| `SFSERROR_PATH_NOT_FOUND` | 3 | One of the directories in the path does not exist |
| `SFSERROR_INVALID_NAME` | 4 | The name is not valid |
| `SFSERROR_EXISTS` | 5 | There is a file or directory with that name |
| `SFSERROR_IS_DIRECTORY` | 6 | It is a directory, not a file |
| `SFSERROR_NOT_DIRECTORY` | 7 | It is a file, not a directory |
| `SFSERROR_NOT_EMPTY` | 8 | The directory is not empty |
| `SFSERROR_IN_USE` | 9 | The file is open |
| `SFSERROR_READ_ONLY` | 10 | The file or the disk can not be written |
| `SFSERROR_DISK_FULL` | 11 | The disk is full |
| `SFSERROR_DISK_ERROR` | 12 | The disk could not be read or written |
| `SFSERROR_DAMAGED` | 13 | The file system on the disk is damaged |
| `SFSERROR_TOO_MANY_FILES` | 14 | There is no memory for another open file. There is no other limit |
| `SFSERROR_INVALID_PARAMETER` | 15 | Something else in the call is wrong |
| `SFSERROR_NO_DISC` | 16 | The CD drive is empty |
| `SFSERROR_NOT_SUPPORTED` | 17 | The disc has another kind of contents, like music |
| `SFSERROR_NOT_SAME_DISK` | 18 | Moving to another disk: copy and delete instead |
| `SFSERROR_INTO_ITSELF` | 19 | Moving or copying a directory into itself, or a directory in it |
| `SFSERROR_NO_MEMORY` | 20 | Only in a `FILEOPERATION`: there is not enough memory |
| `SFSERROR_CANCELED` | 21 | Only in a `FILEOPERATION`: `OnProgress()` stopped it |
| `SFSERROR_CHANGED` | 22 | Only from `FileSystem::Repair()`: the disk has changed since it was checked |
| `SFSERROR_LOCKED` | 23 | Another handle has a lock on those bytes, see [Sharing a file](#sharing-a-file) |
| `SFSERROR_TOO_MANY_LOCKS` | 24 | The handle has `FILE_MAX_LOCKS` ranges already |
| `SFSERROR_NOT_ALLOWED` | 25 | Only on a drive of another system: its user is not allowed to do this there |

## Names

Up to 255 bytes of UTF-8. `\` and `/` separate directories, so a name can not have them, and neither a `:` or control characters. `.` and `..` are not
names for the kernel: `FullPath()` takes them out. Capitals are kept, but `Notes.txt` and `NOTES.TXT` are the same file. The
[format of the disk](../Kernel/SFS-Format.md) has the details.

## The version of a file

Since 1.3. What an application, library or driver says about itself, from `version` in its [Resources.yaml](../Guide/Resources.md#the-version). From
`Common/Application/API.h`.

```cpp
FILEVERSION Version;
if(FileVersion::Read("C:\\System\\Libraries\\FORMS.BXL", &Version))
{
	printf("%s %s\n", Version.sName, Version.sNumber);
}
```

| Function | |
|---|---|
| `bool FileVersion::Read(const char *sPath, FILEVERSION *pOut)` | Without starting or loading the file. `false` if it can not be read or has no version. A text that is longer than its room is cut off |
| `int FileVersion::Compare(const char *sLeft, const char *sRight)` | Negative if `sLeft` is older, positive if it is newer, 0 if they are the same. Each part is a number, so 1.10.0 is newer than 1.9.0 |
| `byte *ElfSection::Read(File *pFile, const char *sName, uint uMaximum, uint *pBytes)` | A section of an ELF file that is not loaded into memory, like `FILEVERSION_SECTION`, for `free()`, with a 0 after it. `NULL` if there is none, or it is larger than `uMaximum` |

| Type | |
|---|---|
| `FILEVERSION` | `char sNumber[FILEVERSION_NUMBER_SIZE]`, `sName[FILEVERSION_TEXT_SIZE]`, `sPublisher[FILEVERSION_TEXT_SIZE]`, `sDescription[FILEVERSION_LONG_SIZE]`, `sUrl[FILEVERSION_LONG_SIZE]` |
