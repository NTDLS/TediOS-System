# System calls

The contract between the kernel and the processes is one file, `Source/Common/SysCall.H`: every call, structure and constant. Processes use the
functions of the [API](README.md), which make these calls. This page is for changing the kernel, and for knowing what is underneath.

## A call

| Function | What it does |
|---|---|
| `uintptr_t SysCall(uint uNumber, uintptr_t uP1 = 0, uintptr_t uP2 = 0, uintptr_t uP3 = 0, uintptr_t uP4 = 0, uintptr_t uP5 = 0)` | Calls the kernel. A parameter and the result can be a number or an address. It exists in `SystemCall.S` |

A process calls the kernel with the instruction `syscall`: the number in EAX, up to five parameters in RSI, RDX, R10, R8 and R9. The result
comes back in RAX. RCX and R11 are lost, because the processor uses them for the way back. All other registers stay as they were. An unknown
number gives `SYSCALL_INVALID`. `API/SystemCall.h` has the function for it:

```cpp
uintptr_t SysCall(uint uNumber, uintptr_t uP1 = 0, uintptr_t uP2 = 0, uintptr_t uP3 = 0, uintptr_t uP4 = 0, uintptr_t uP5 = 0);
```

```cpp
uint uTicks = SysCall(SYS_TIME_GETTICKS);
SysCall(SYS_SCREEN_PUTS, (uintptr_t)"Hello");
```

A parameter and the result can be a number or an address, so they are `uintptr_t`: as large as a pointer.

## Rules

- Processes run in user mode. They can not use privileged instructions or I/O ports, or touch memory that is not theirs. The kernel terminates a
  process that tries.
- The kernel never calls back into a process.
- The kernel never returns a pointer to its own data. It fills in a buffer of the caller, and checks first that the whole buffer belongs to
  the process. A process that gives a wrong one is terminated.
- The numbers are fixed, and so are the parameters and structures: see [Applications on a newer TightOS](../Kernel/Compatibility.md).
- A structure that goes in has reserved fields. Set the whole structure to 0 before filling it in: the kernel refuses a reserved field that is not 0.
  It also refuses flags that it does not know.
- A number that the kernel does not know returns `SYSCALL_INVALID`.

`WAIT_FOREVER` (0xFFFFFFFF) is a timeout without a limit.

## All calls

"(parameters) -> result". A number is `0xGGNN`: the group, and the call in it. A new call gets the next free one of its group, and a number is
never used again.

### Memory

| Number | Call | Parameters, result and notes |
|---|---|---|
| 0x0101 | `SYS_MEM_GROWHEAP` | `(uint uPages)` -> address of the new zeroed pages or 0. The first call returns `PROCESS_HEAP_ADDRESS`, every next call continues where the last one ended. |
| 0x0102 | `SYS_MEM_GETINFO` | `(SYSMEMORYINFO *pOut)` |

### Screen

| Number | Call | Parameters, result and notes |
|---|---|---|
| 0x0201 | `SYS_SCREEN_PUTCH` | `(uint uCharacter, bool bScroll)`: a Unicode code point. The text of `SYS_SCREEN_PUTS` is UTF-8 |
| 0x0202 | `SYS_SCREEN_PUTS` | `(const char *sText)` |
| 0x0203 | `SYS_SCREEN_GOTOXY` | `(ushort uX, ushort uY)` |
| 0x0204 | `SYS_SCREEN_SETATTRIB` | `(ushort uAttrib)` |
| 0x0205 | `SYS_SCREEN_CLS` | `()` |
| 0x0206 | `SYS_SCREEN_SHOWCURSOR` | `(bool bShow)` |
| 0x0207 | `SYS_SCREEN_GETINFO` | `(SYSSCREENINFO *pOut)` |
| 0x0208 | `SYS_SCREEN_READ` | `(void *pOut, uint uBytes)` -> bool |
| 0x0209 | `SYS_SCREEN_WRITE` | `(const void *pIn, uint uBytes)` -> bool |

### Graphics

Every process starts in text mode, and the kernel returns to it when the process exits or starts another one. Text that is printed in graphics mode becomes visible after that.

| Number | Call | Parameters, result and notes |
|---|---|---|
| 0x0301 | `SYS_GRAPHICS_GETMODE` | `(uint uIndex, GRAPHICSMODE *pOut)` -> bool, false if there are no more modes |
| 0x0302 | `SYS_GRAPHICS_START` | `(uint uWidth, uint uHeight)` -> bool, only the sizes of `SYS_GRAPHICS_GETMODE` |
| 0x0303 | `SYS_GRAPHICS_STOP` | `()` |
| 0x0304 | `SYS_GRAPHICS_DRAW` | `(const GRAPHICSIMAGE *pImage)` -> bool, false in text mode or if it does not fit on the screen |
| 0x0305 | `SYS_GRAPHICS_GETFONT` | `(void *pOut)` -> bool, the font of the BIOS, `GRAPHICS_FONT_BYTES` in size |

### Desktops and forms

See [Desktop and forms](Desktop.md). A process belongs to the desktop of the process that started it, or joins the one that runs.

| Number | Call | Parameters, result and notes |
|---|---|---|
| 0x0401 | `SYS_DESKTOP_CREATE` | `(uint uWidth, uint uHeight, uint uColor)` -> bool. Turns the console of this process into a desktop, in a size of `SYS_GRAPHICS_GETMODE`. False if it is on a desktop already. |
| 0x0402 | `SYS_DESKTOP_GETINFO` | `(SYSDESKTOPINFO *pOut)` -> bool, false if this process is on no desktop. |
| 0x0403 | `SYS_DESKTOP_LIST` | `(SYSFORMINFO *pOut, uint uMaxCount)` -> number of forms on the desktop of this process, from the top down, also those that did not fit. |
| 0x0404 | `SYS_DESKTOP_SETWORKAREA` | `(int iX, int iY, uint uWidth, uint uHeight)` -> bool. For the owner of the desktop: the part of the screen that maximized forms get, all but the taskbar. |
| 0x0405 | `SYS_FORM_CREATE` | `(const FORMCREATE *pIn)` -> the handle of a new form, 0 if it failed. It is hidden. |
| 0x0406 | `SYS_FORM_DESTROY` | `(uint uForm)` -> bool |
| 0x0407 | `SYS_FORM_SETBOUNDS` | `(uint uForm, int iX, int iY, uint uWidth, uint uHeight)` -> bool. A new size keeps the pixels at the top left, and it is displayed in that size when it is drawn. |
| 0x0408 | `SYS_FORM_SETSTATE` | `(uint uForm, uint uState)` -> bool, `FORMSTATE_*`. Also for the owner of the desktop. |
| 0x0409 | `SYS_FORM_SETTITLE` | `(uint uForm, const char *sTitle)` -> bool |
| 0x040A | `SYS_FORM_ACTIVATE` | `(uint uForm)` -> bool. To the top of its layer, it gets the keys. For any form of the desktop that this process is on, a minimized one is displayed again. |
| 0x040B | `SYS_FORM_GETPIXELS` | `(uint uForm)` -> address of the pixels of the form, `uWidth * uHeight` of 0x00RRGGBB. The kernel uses the same memory. It moves when the form gets a new size. |
| 0x040C | `SYS_FORM_DRAW` | `(uint uForm, uint uX, uint uY, uint uWidth, uint uHeight)` -> bool. Displays a part of the form, after the process has changed its pixels. |
| 0x040D | `SYS_FORM_WAITEVENT` | `(FORMEVENT *pOut, uint uTimeout)` -> bool, false if the time was up or CTRL+C came. For all forms of this process. |
| 0x0411 | `SYS_DRAG_START` | `(uint uForm, const void *pIn, uint uBytes, uint uButton)` -> bool. While this button is down on a form of this process: drags files, in the format of `CLIPBOARD_FILES`. See [`StartDrag()`](Desktop.md) |
| 0x0412 | `SYS_DRAG_GET` | `(uint uId, void *pOut, uint uBytes)` -> how many bytes were dragged, also if they did not fit. 0 if something else is dragged since then |
| 0x0413 | `SYS_FORM_SETPREVIEW` | `(uint uForm, const FORMPREVIEW *pIn)` -> bool. Displays where a form that is dragged would go, below it and over all other forms. `NULL` or the end of the form removes it. A desktop has one |
| 0x0414 | `SYS_DESKTOP_CAPTURE` | `(uint uForm, uint *pOut, uint uWidth, uint uHeight)` -> bool. The pixels of any form of the desktop, also when others cover it or when it is minimized. 0 for the whole screen, without the pointer. False if it has another size than that |
| 0x0415 | `SYS_FORM_DESCRIBE` | `(uint uForm, char *pOut, uint uBytes, uint uTimeout)` -> the length of the [text](../Forms/FormDescription.md), also if it did not fit. 0 if the form does not answer. Any form: its process gets a `FORMEVENT_DESCRIBE`. |
| 0x0416 | `SYS_FORM_ANSWER` | `(uint uId, const char *pIn, uint uBytes)` -> bool, the answer to that event. `false` if nobody waits for it any more. |
| 0x0417 | `SYS_FORM_REQUESTCLOSE` | `(uint uForm)` -> bool. As if the user closes it: it can ask a question first. Any form. |
| 0x0418 | `SYS_FORM_SETICON` | `(uint uForm, const uint *pIn)` -> bool. `FORM_ICON_SIZE * FORM_ICON_SIZE` pixels of 0xAARRGGBB, for the taskbar. `NULL` for none. |
| 0x0419 | `SYS_FORM_GETICON` | `(uint uForm, uint *pOut)` -> bool, `false` if it has none. Any form of the desktop. |
| 0x041A | `SYS_FORM_SETPOINTER` | `(uint uForm, uint uShape)` -> bool. What the [pointer](Mouse.md#pointer-shapes), `POINTER_*`, looks like while this form of the process gets the mouse. |
| 0x041B | `SYS_FORM_SETLAYER` | `(uint uForm, uint uLayer)` -> bool. 0, `FORM_BOTTOM` or `FORM_TOPMOST`: the form of the process goes to the top of that layer. |
| 0x041C | `SYS_FORM_SETTRAY` | `(uint uForm, const SYSTRAYICON *pIn)` -> bool. An icon of this form of the process beside the clock, also while it is hidden or minimized. `NULL` removes it. |
| 0x041D | `SYS_FORM_GETTRAY` | `(uint uForm, SYSTRAYICON *pOut)` -> bool, `false` if it has none. Any form of the desktop. |
| 0x041E | `SYS_FORM_CLICKTRAY` | `(uint uForm, uint uWhat, int iX, int iY)` -> bool. Only for the owner of the desktop: the form gets a `FORMEVENT_TRAY`. |
| 0x040F | `SYS_DESKTOP_SETSIZE` | `(uint uWidth, uint uHeight)` -> bool. For the owner of the desktop: another size of `SYS_GRAPHICS_GETMODE`. The forms stay, and get a `FORMEVENT_SCREENSIZE`. False if it could not be set: it keeps the size that it had. |
| 0x0410 | `SYS_DESKTOP_PREFERENCES` | `()` -> bool, false if this process is on no desktop. Each process with a form on it gets a `FORMEVENT_PREFERENCES`. |
| 0x040E | `SYS_DESKTOP_JOIN` | `(bool bJoin)` -> bool, false if no desktop runs. With `bJoin`, a process that is on no desktop gets on the one that runs, else it only looks. |

### Keyboard

| Number | Call | Parameters, result and notes |
|---|---|---|
| 0x050B | `SYS_KBD_BREAKASKEY` | `(bool bKey)` -> previous value. With `true`, Ctrl+C is a key for this process like all others. |
| 0x0501 | `SYS_KBD_GETTEXT` | `(char *sText, int iMaxSize, LINEINPUT *pLine)` -> bool, false if CTRL+C cancelled it, or Ctrl+Z on an empty line ended the input. With `LINEINPUT_TAB` it also returns for Tab, and can go on with a changed line |
| 0x0502 | `SYS_KBD_GETKEY` | `(KEYPRESS *pOut, bool bWait)` -> bool, false if no key has been pressed and bWait is false |
| 0x050C | `SYS_KBD_HASKEY` | `()` -> bool, there is a key for `SYS_KBD_GETKEY`. It stays there. |
| 0x0503 | `SYS_KBD_GETBREAK` | `()` -> bool, CTRL+C has been pressed |
| 0x0504 | `SYS_KBD_SETBREAK` | `(bool bValue)` -> previous value |
| 0x0505 | `SYS_KBD_GETSTATE` | `(KEYSTATE *pOut)` -> bool, the keys that are down now. False, and no keys, if another process has the keyboard: its console must be in front, or on a desktop, the active form must be its own. |

### Mouse

Only in graphics mode.

| Number | Call | Parameters, result and notes |
|---|---|---|
| 0x0506 | `SYS_MOUSE_SHOWPOINTER` | `(bool bShow)` -> bool, false if there is no mouse. Every process starts without the pointer. |
| 0x0507 | `SYS_MOUSE_GETEVENT` | `(MOUSEEVENT *pOut)` -> bool, false if nothing has happened. Does not wait. |
| 0x0508 | `SYS_MOUSE_CAPTURE` | `(bool bCapture)` -> bool. Hides the pointer and keeps it where it is, for `SYS_MOUSE_GETMOTION`. Only for the process that has the keyboard, see `SYS_KBD_GETSTATE`. Ends when another form or console gets it. |
| 0x0509 | `SYS_MOUSE_GETMOTION` | `(MOUSEMOTION *pOut)` -> bool, how far the mouse moved since the last time. False when it is not captured (anymore). |
| 0x050A | `SYS_INPUT_WAIT` | `()` Waits for a key or a mouse event, which the process can then get without waiting. Also returns when CTRL+C has been pressed, see `SYS_KBD_GETBREAK`. |

### Serial ports

0 is COM1. The log of the kernel stops while a process uses COM1. The kernel closes the ports when the process exits or starts another one.

| Number | Call | Parameters, result and notes |
|---|---|---|
| 0x0601 | `SYS_SERIAL_OPEN` | `(uint uPort)` -> bool, false if there is no such port |
| 0x0602 | `SYS_SERIAL_CLOSE` | `(uint uPort)` |
| 0x0603 | `SYS_SERIAL_READ` | `(uint uPort, void *pOut, uint uBytes)` -> bytes read. Does not wait. |
| 0x0604 | `SYS_SERIAL_WRITE` | `(uint uPort, const void *pIn, uint uBytes)` -> bool |
| 0x0605 | `SYS_SERIAL_WAIT` | `(uint uMilliseconds)` Waits until there is something to read, or CTRL+C has been pressed. |

### Time

| Number | Call | Parameters, result and notes |
|---|---|---|
| 0x0701 | `SYS_TIME_GETTIME` | `(SystemTime *pOut)` |
| 0x0702 | `SYS_TIME_GETDATE` | `(SystemDate *pOut)` |
| 0x0703 | `SYS_TIME_GETTICKS` | `()` -> milliseconds since boot |
| 0x0704 | `SYS_TIME_SLEEP` | `(milliseconds)` -> 1, or 0 when CTRL+C ended it early. Uses no CPU meanwhile. |
| 0x0705 | `SYS_TIME_GETUTC` | `(SYSFILETIME *pOut)`: now, in UTC like the times of files |

### Physical disks

| Number | Call | Parameters, result and notes |
|---|---|---|
| 0x2001 | `SYS_ATA_GETCHANNELCOUNT` | `()` -> count |
| 0x2002 | `SYS_ATA_GETCHANNEL` | `(ushort uChannel, SYSCHANNELINFO *pOut)` -> bool |
| 0x2003 | `SYS_ATA_GETDISK` | `(ushort uChannel, ushort uDisk, ATADISKINFO *pOut)` -> bool |
| 0x2004 | `SYS_ATA_ZEROSECTORS` | `(ushort uChannel, ushort uDisk, uint uStartSector, uint uCount)` -> bool, uCount <= 255 |
| 0x2005 | `SYS_ATA_DEBUG` | `()` |
| 0x2006 | `SYS_ATA_READSECTORS` | `(ushort uChannel, ushort uDisk, uint uStartSector, uint uCount, void *pOut)` -> bool, uCount <= ATA_RAW_SECTORS |
| 0x2007 | `SYS_ATA_WRITESECTORS` | `(ushort uChannel, ushort uDisk, uint uStartSector, uint uCount, const void *pData)` -> bool. The disk loses its drive letter until `SYS_ATA_RESCAN`. Not for the disk that TightOS started from |
| 0x2008 | `SYS_ATA_RESCAN` | `(ushort uChannel, ushort uDisk)` -> bool, looks for a file system on the disk again |

### File system

| Number | Call | Parameters, result and notes |
|---|---|---|
| 0x2101 | `SYS_SFS_GETDISK` | `(const char *sPath, SYSSFSDISKINFO *pOut)` -> bool |
| 0x2102 | `SYS_SFS_FORMATSTEP` | `(ushort uChannel, ushort uDisk, uint uStep, uint *uTotalSteps)` -> bool. Call with uStep from 0 to (uTotalSteps - 1) to format a disk. |
| 0x2103 | `SYS_SFS_GETFREE` | `(const char *sPath, ui64 *uBytes)` -> bool, free space on the disk |
| 0x2104 | `SYS_SFS_GETERROR` | `()` -> `SFSERROR_*`, the reason that the last of the calls below failed |
| 0x2105 | `SYS_SFS_LISTDISKS` | `(SYSDISKINFO *pOut, uint uMaxCount)` -> count, all disks with a letter, by letter |
| 0x2106 | `SYS_SFS_WRITEBOOT` | `(const char *sPath, const void *pCode, uint uBytes, bool bUefi)` -> bool, writes the boot loader "boot\diskboot.bin" to the disk of the path, so that the BIOS can start TightOS from it. With `bUefi`, it is "boot\efiboot.bin" for UEFI. `SFSERROR_DISK_FULL` if formatting has not left room for that, which 0 bytes only ask |
| 0x2107 | `SYS_SFS_READBLOCKS` | `(const char *sPath, uint uBlock, uint uCount, void *pOut)` -> bool, blocks of the disk [as they are](../Kernel/SFS-Format.md). At most `SFS_MAX_READ_BLOCKS` (64). Block 0 has the size of a block |
| 0x2108 | `SYS_SFS_GETCHANGES` | `(const char *sPath)` -> a number that changes when anything is written to the disk |
| 0x2109 | `SYS_SFS_REPAIR` | `(const char *sPath, SFSREPAIR *pInOut)` -> bool, changes the map, a directory entry or a block of a disk directly, see [Repairing](../Kernel/SFS-Format.md#repairing-a-disk). Refused while a file on the disk is open |
| 0x210A | `SYS_SFS_RECOVER` | `(ushort uChannel, ushort uDisk, bool bWrite)` -> bool. Makes the superblock of a disk again, from what else is on it. Without bWrite, only says if a disk without a letter needs it and if it can be done |
| 0x210B | `SYS_SFS_MOVE` | `(const char *sPath, SFSMOVE *pInOut)` -> bool, moves blocks of a file or directory to free ones, see [Moving files](../Kernel/SFS-Format.md#moving-files). Refused while a file on the disk is open |
| 0x210C | `SYS_SFS_SYNC` | `(const char *sPath)` -> bool, returns when everything written to the disk of the path is on it, see [the write cache](../Kernel/DiskCache.md). NULL or "" for all disks |
| 0x210D | `SYS_SFS_GETCACHE` | `(SYSIOCACHEINFO *pOut)`, the settings of the write cache and what it has done |
| 0x210E | `SYS_SFS_SETCACHE` | `(const SYSIOCACHESETTINGS *pIn)` -> bool, sets the write cache until the system restarts. Writes what it has first: `false` with `SFSERROR_DISK_ERROR` if that failed, `SFSERROR_NO_MEMORY` if the memory was not there (then it is off) |

### Files and directories

Paths look like "C:\Folder\File.txt". A path without a drive letter is relative to the current directory of the process, with "." and "..", and one that starts
with '\' is from the root of that disk. The kernel completes it, for these calls, for `SYS_SFS_*` and for the application that a call starts.

| Number | Call | Parameters, result and notes |
|---|---|---|
| 0x2201 | `SYS_FILE_OPEN` | `(const char *sPath, uint uMode)` -> handle, or 0 if it failed |
| 0x2202 | `SYS_FILE_CLOSE` | `(uint uHandle)` -> bool |
| 0x2203 | `SYS_FILE_READ` | `(uint uHandle, void *pOut, uint uBytes)` -> bytes read, 0 at the end of the file, or `FILE_ERROR` |
| 0x2204 | `SYS_FILE_WRITE` | `(uint uHandle, const void *pIn, uint uBytes)` -> bytes written, less than uBytes if it failed |
| 0x2205 | `SYS_FILE_SEEK` | `(uint uHandle, ui64 uPosition)` -> bool, not past the end of the file |
| 0x2206 | `SYS_FILE_SETSIZE` | `(uint uHandle, ui64 uSize)` -> bool, makes an open file smaller. Needs `FILE_WRITE` |
| 0x2207 | `SYS_FILE_GETINFO` | `(const char *sPath, SYSFILEINFO *pOut)` -> bool, also for directories |
| 0x2208 | `SYS_FILE_DELETE` | `(const char *sPath)` -> bool |
| 0x2209 | `SYS_DIR_CREATE` | `(const char *sPath)` -> bool |
| 0x220A | `SYS_DIR_DELETE` | `(const char *sPath)` -> bool, only if it is empty |
| 0x220B | `SYS_FILE_RENAME` | `(const char *sFrom, const char *sTo)` -> bool, renames or moves a file or directory. Only on the same disk, and never into a file that exists. |
| 0x220C | `SYS_FILE_SETTIME` | `(const char *sPath, const SYSFILETIME *pModified)` -> bool, when a file or directory was changed |
| 0x220D | `SYS_FILE_SETATTRIBUTES` | `(const char *sPath, uint uAttributes)` -> bool, which of `FILEATTRIB_READONLY` and `FILEATTRIB_HIDDEN` a file or directory has. The others stay as they are |
| 0x220E | `SYS_FILE_GETSIZE` | `(uint uHandle)` -> `ui64`, the size of the open file now, also after another handle changed it, or `FILE_NO_SIZE`. |
| 0x220F | `SYS_FILE_LOCK` | `(uint uHandle, ui64 uStart, ui64 uLength, uint uMode, uint uTimeout)` -> bool. Locks the bytes with `FILE_LOCK_SHARED` or `FILE_LOCK_EXCLUSIVE`, or unlocks them with `FILE_LOCK_NONE`. When another handle has a lock there, waits up to uTimeout ms for it to go (0 does not wait, `WAIT_FOREVER` until then): `false` with `SFSERROR_LOCKED` when the time ran out or CTRL+C ended the wait. See [Sharing a file](Files.md#sharing-a-file). |
| 0x2210 | `SYS_FILE_SYNC` | `(uint uHandle)` -> bool, returns when what was written to the disk of the file is on it. SQLite calls it at the end of each transaction |
| 0x2211 | `SYS_FILE_WAITUNLOCK` | `(uint uTimeout)` -> bool, waits until any handle unlocks, locks, or closes with a lock, without locking anything. `false` when the time ran out first. For waiting on several locks, then trying them again. |
| 0x2212 | `SYS_DIR_READ` | `(const char *sPath, uint *uPosition, SYSFILEINFO *pOut, uint uMaxCount)` -> count, 0 at the end. Start with `*uPosition` = 0, the kernel updates it. Returns `FILE_ERROR` if it failed. |
| 0x2213 | `SYS_FILE_WATCH` | `(const char *sPath, uint uFlags)` -> handle of a channel that gets a `SYSFILEEVENT` for every change of the directory, 0 if it failed. `FILEWATCH_SUBTREE` for everything below it. See [Watching a directory](Files.md#watching-a-directory). |

### Processes

| Number | Call | Parameters, result and notes |
|---|---|---|
| 0x0801 | `SYS_PROCESS_RUN` | `(const char *sPath, const char *sArguments, int *pExitCode, uint uInputId, const char *sDirectory)` -> PROCESSRESULT, returns when the process exits. pExitCode can be `NULL`. `sDirectory`, the last argument of each call that starts a process, is the current directory that it starts in: a complete path of a directory that exists, or `NULL` for that of this process |
| 0x0802 | `SYS_PROCESS_GETARGUMENTS` | `(char *sOut, uint uMaxSize)` the text that `SYS_PROCESS_RUN` was called with. Returns its whole length, also when it did not fit |
| 0x0803 | `SYS_PROCESS_GETPATH` | `(char *sOut, uint uMaxSize)` the file of the process, like "C:\Apps\FileMan.bxe". |
| 0x0804 | `SYS_PROCESS_GETDIRECTORY` | `(char *sOut, uint uMaxSize)` the current directory, like "C:\Folder". Empty if it has none. |
| 0x0805 | `SYS_PROCESS_SETDIRECTORY` | `(const char *sPath)` -> bool, the path of a directory that exists. A process starts in the current directory of the process that started it, unless that one says another when it starts it. |
| 0x0806 | `SYS_PROCESS_START` | `(const char *sPath, const char *sArguments, uint *pId, 0, const char *sDirectory)` -> PROCESSRESULT, `PROCESS_EXITED` if it started. It runs at the same time, on a console of its own: see `SYS_PROCESS_SHOW`. |
| 0x0807 | `SYS_PROCESS_WAIT` | `(uint uId, uint uTimeout, int *pExitCode)` -> PROCESSRESULT of the process when it exited, `PROCESS_RUNNING` if the time was up or CTRL+C came first. `PROCESS_NOT_FOUND` once the kernel has freed a started process: wait before it exits to get its result. |
| 0x0808 | `SYS_PROCESS_KILL` | `(uint uId)` -> bool. Terminates the process, and the processes that it runs and waits for. For a process that exited and whose console this one hosts: throws that away. |
| 0x0809 | `SYS_PROCESS_SHOW` | `(uint uId)` -> bool. Brings the console of the process to the front, false if there is no such process. Alt+F1 goes back to the console of the shell. |
| 0x080A | `SYS_PROCESS_LIST` | `(PROCESSINFO *pOut, uint uMaxCount)` -> number of processes, also those that did not fit. Nothing is kept of a process that has exited. |
| 0x080B | `SYS_PROCESS_GETID` | `()` -> the id of this process. |

### Hosted consoles

A process that displays the console of another one, see [HostedConsole](Desktop.md#hostedconsole). `uId` is the process that `SYS_CONSOLE_START` started. Only its host can use these. When the host ends, so does that process.

| Number | Call | Parameters, result and notes |
|---|---|---|
| 0x0901 | `SYS_CONSOLE_START` | `(const char *sPath, const char *sArguments, uint *pId, const SYSCONSOLESTART *pOptions, const char *sDirectory)` -> PROCESSRESULT, like `SYS_PROCESS_START`, but this process is the host of its console. A process on it that uses graphics gets the whole screen until it stops. |
| 0x0902 | `SYS_CONSOLE_GETINFO` | `(uint uId, SYSCONSOLEINFO *pOut)` -> bool. After this, the next change of the console posts a `FORMEVENT_CONSOLE`. False once it was killed, its text is gone then. |
| 0x0903 | `SYS_CONSOLE_READ` | `(uint uId, uint uLine, uint uCount, SCREENCELL *pOut)` -> bool. Lines as SYSCONSOLEINFO counts them, uWidth cells each. |
| 0x0904 | `SYS_CONSOLE_SENDKEY` | `(uint uId, const KEYPRESS *pKey)` -> bool, false if it ended or does not read its keys. |
| 0x0905 | `SYS_CONSOLE_BREAK` | `(uint uId)` -> bool. CTRL+C, for the process that runs on the console now. |
| 0x0906 | `SYS_CONSOLE_WAIT` | `(uint uId, uint uTimeout)` -> bool. Waits for the next change after `SYS_CONSOLE_GETINFO`, for a process without forms. False if the time was up, or the console is gone. |

### Pipes

A process whose text goes to the process that started it, instead of to the screen: see [PipedProcess](Applications.md#reading-what-an-application-prints). `uId` is the process that `SYS_PIPE_START` started. Only the process that started it can use these, except the last one. When that process exits, so does the other one.

| Number | Call | Parameters, result and notes |
|---|---|---|
| 0x0907 | `SYS_PIPE_START` | `(const char *sPath, const char *sArguments, uint uInputId, uint *pId, const char *sDirectory)` -> PROCESSRESULT, like `SYS_PROCESS_START`. The id is of `SYS_INPUT_CREATE`, `INPUT_OWN` for the input of this process, or `INPUT_NONE`. |
| 0x0908 | `SYS_PIPE_READ` | `(uint uId, void *pOut, uint uBytes, uint uTimeout)` -> bytes read, 0 when the process exited and all was read, `PIPE_TIMEOUT` if the time was up or CTRL+C came, or `PIPE_ERROR`. |
| 0x0909 | `SYS_PIPE_CLOSE` | `(uint uId, int *pExitCode)` -> PROCESSRESULT, `PROCESS_RUNNING` if it had not ended: this ends it. |
| 0x090A | `SYS_PIPE_GETINPUT` | `(void *pOut, uint uBytes)` -> bytes, 0 at the end, without input, or when CTRL+C came. Waits until there are some. For the process that was started. |
| 0x090B | `SYS_PIPE_GETSTATE` | `()` -> `PIPESTATE_OUTPUT` (1) if the text of this process goes to a pipe, and `PIPESTATE_INPUT` (2) if it has an input. |

### Inputs

Bytes that this process writes and another one reads with `SYS_PIPE_GETINPUT`, both at the same time: see [ProcessInput](Applications.md#giving-an-application-its-input). A process gets its input when it starts, and so do those that it runs.

| Number | Call | Parameters, result and notes |
|---|---|---|
| 0x090C | `SYS_INPUT_CREATE` | `(uint uSize)` -> id, or 0 without memory. It holds uSize bytes that were not read yet, at most `PIPE_MAX_INPUT`. |
| 0x090D | `SYS_INPUT_WRITE` | `(uint uId, const void *pIn, uint uBytes)` -> bool. Waits while it is full. False if CTRL+C came, or if every process that had it has ended. |
| 0x090E | `SYS_INPUT_END` | `(uint uId)`, that was all. It is freed once nobody reads it any more. When no process had it yet, it waits for one: then a second call frees it. |

### Consoles that run already

See [HostedConsole](Desktop.md#hostedconsole).

| Number | Call | Parameters, result and notes |
|---|---|---|
| 0x090F | `SYS_CONSOLE_ATTACH` | `(uint uProcessId, uint *pId)` -> bool. This process becomes the host of the console that the process is on. `*pId` is its id for the other `SYS_CONSOLE_*` calls. False for the first console, one of a desktop, one with a host, in graphics mode, or with a pipe. |
| 0x0910 | `SYS_CONSOLE_DETACH` | `(uint uId)` -> bool. Lets go of an attached console, its processes go on. The same happens when the host ends. |

### Disks of a process

See [A disk of your own](DriveServer.md).

| Number | Call | Parameters, result and notes |
|---|---|---|
| 0x0F01 | `SYS_DRIVE_CREATE` | `(SYSDISKINFO *pInOut, bool bHidden)` -> id, or 0 if it failed. `cLetter` is the one it should have, and becomes the one that it got. |
| 0x0F02 | `SYS_DRIVE_REMOVE` | `(uint uId)` -> bool. Everything that somebody waits for on it fails with `SFSERROR_NO_DISK`. |
| 0x0F03 | `SYS_DRIVE_SETSPACE` | `(uint uId, ui64 uCapacity, ui64 uFree)` -> bool. |
| 0x0F04 | `SYS_DRIVE_NEXT` | `(uint uId, DRIVEREQUEST *pOut, void *pData, uint uTimeout)` -> bool. `pData` has `DRIVE_MAX_DATA` bytes. |
| 0x0F05 | `SYS_DRIVE_ANSWER` | `(uint uId, const DRIVEANSWER *pIn, const void *pData)` -> bool, false if nobody waits for it any more. |

### Clipboard

| Number | Call | Parameters, result and notes |
|---|---|---|
| 0x0B0B | `SYS_CLIPBOARD_SET` | `(const void *pIn, uint uBytes, uint uKind)` -> what `SYS_CLIPBOARD_GETCHANGES` is with this, or 0 if it failed. One for all processes. The kind is `CLIPBOARD_TEXT`, `CLIPBOARD_FILES`: `"C\n"` for copying or `"M\n"` for moving, and then each path with a `"\n"`, or `CLIPBOARD_PICTURE`: a `CLIPPICTURE` and then the pixels. 0 bytes make it empty. At most `CLIPBOARD_MAX_SIZE`. |
| 0x0B0C | `SYS_CLIPBOARD_GET` | `(void *pOut, uint uBytes, uint uKind)` -> how many bytes it has, also if they did not fit. 0 if it has another kind. |
| 0x0B0D | `SYS_CLIPBOARD_GETCHANGES` | `()` -> a number that is another one after each `SYS_CLIPBOARD_SET`, never 0. |

### Remote screen

See [Remote screen](RemoteScreen.md). `SYS_REMOTE_POINTER` (0x0D07) is `(uint uShape, SYSPOINTERIMAGE *pOut)` -> bool, the picture of the mouse pointer.

| Number | Call | Parameters, result and notes |
|---|---|---|
| 0x0D01 | `SYS_REMOTE_START` | `()` -> bool, false if another process does this. |
| 0x0D02 | `SYS_REMOTE_STOP` | `()` |
| 0x0D03 | `SYS_REMOTE_READ` | `(SYSSCREENSTATE *pOut, uint *pPixels, uint uWidth, uint uHeight, SCREENCELL *pText)` -> bool. `pPixels` has `uWidth * uHeight` of them, and `pText` `SCREEN_TEXT_BYTES`. |
| 0x0D04 | `SYS_REMOTE_INPUT` | `(const SCREENINPUT *pIn, bool bForce)` -> bool, false if there is no room for more keys, but not with `bForce`. |
| 0x0D05 | `SYS_REMOTE_SETSIZE` | `(uint uWidth, uint uHeight)` -> bool. The size of the desktops, 0 for their own one. False if this process does not have the screen, or for a size that is not possible. |
| 0x0D06 | `SYS_REMOTE_CAPTURE` | `(SYSSCREENSTATE *pOut, uint *pPixels, uint uWidth, uint uHeight, SCREENCELL *pText)` -> bool. All of the screen, with the parameters of `SYS_REMOTE_READ`, but without `SYS_REMOTE_START`. The pixels only if the size is right. `uTiles` is not used. |

### Sound

See [Sound](Sound.md). A frame is `SOUND_CHANNELS` samples, each a `short`. None of these waits.

| Number | Call | Parameters, result and notes |
|---|---|---|
| 0x0E01 | `SYS_SOUND_OPEN` | `(uint uFrames)` -> id of a stream with a buffer for that many, at most `SOUND_MAX_BUFFER`. 0 without memory, or when there are `SOUND_MAX_STREAMS`. |
| 0x0E02 | `SYS_SOUND_WRITE` | `(uint uId, const short *pIn, uint uFrames)` -> how many there was room for, or `SOUND_ERROR`. |
| 0x0E03 | `SYS_SOUND_PENDING` | `(uint uId)` -> frames that were not played yet, or `SOUND_ERROR`. |
| 0x0E04 | `SYS_SOUND_CONTROL` | `(uint uId, uint uWhat, uint uValue)` -> bool. `SOUNDCONTROL_VOLUME`, `SOUNDCONTROL_PAUSE` or `SOUNDCONTROL_CLEAR`. |
| 0x0E05 | `SYS_SOUND_CLOSE` | `(uint uId, bool bFinish)` -> bool. With `bFinish`, what is left is still played, unless the process ends. |
| 0x0E06 | `SYS_SOUND_SETVOLUME` | `(uint uVolume, bool bMuted)` -> bool. Of everything, 0 to `SOUND_MAX_VOLUME`. |
| 0x0E07 | `SYS_SOUND_GETSTATE` | `(SYSSOUNDSTATE *pOut)` |
| 0x0E08 | `SYS_SOUND_LISTEN` | `(uint uMode)` -> bool, false if another process does this, or without memory. `SOUNDLISTEN_ALONE`: the sound card is silent meanwhile. `SOUNDLISTEN_TOO`: it is not. `SOUNDLISTEN_STOP` ends it. |
| 0x0E09 | `SYS_SOUND_READ` | `(short *pOut, uint uFrames)` -> frames of everything together that were played since the last time, or `SOUND_ERROR`. Half a second is kept, older ones are lost. |

### Libraries

| Number | Call | Parameters, result and notes |
|---|---|---|
| 0x0B07 | `SYS_LIBRARY_LIST` | `(LIBRARYINFO *pOut, uint uMaxCount)` -> number of [libraries](../Kernel/Libraries.md) in memory, also those that did not fit. |
| 0x0B0E | `SYS_DRIVER_LIST` | `(DRIVERLISTITEM *pOut, uint uMaxCount)` -> number of [drivers](../Kernel/Drivers.md) in `System\Drivers`, also those that did not fit. |
| 0x0B08 | `SYS_LIBRARY_GETFAILED` | `(char *sOut, uint uMaxSize)`, the library that made `SYS_PROCESS_RUN` or `START` return `PROCESS_NO_LIBRARY` or `PROCESS_WRONG_LIBRARY`, like `FORMS`. |
| 0x0B09 | `SYS_SYSTEM_GETBOOTDISK` | `()` -> the drive letter of the disk that TightOS started from, 0 if it is not known. It is the CD, or the disk that has the files that the boot loader loaded, byte for byte. `FileSystem::GetBootDisk()`. |
| 0x0B0A | `SYS_SYSTEM_ISUEFI` | `()` -> bool, has the PC started TightOS with UEFI? Otherwise with a BIOS. `IsUefi()`. |
| 0x0B12 | `SYS_SYSTEM_GETVERSION` | `()` -> `TIGHTOS_VERSION(major, minor)` of the system that runs. `GetSystemVersion()`. |

### Threads of a process

They share its memory, files and console, and run on all CPUs at once. The [functions and classes](Threads.md) only make these calls when a thread has to wait.

| Number | Call | Parameters, result and notes |
|---|---|---|
| 0x0A01 | `SYS_THREAD_CREATE` | `(uintptr_t uEntryAddress, uintptr_t uStackAddress, uintptr_t uArgument, uint *pId)` -> bool. The thread starts at the entry address, with RSP at the stack address and the argument in RDI. The process provides the stack. |
| 0x0A02 | `SYS_THREAD_EXIT` | `(int iExitCode)` ends this thread. The process exits when its last thread did, or when any thread calls `SYS_PROCESS_EXIT` or crashes. |
| 0x0A03 | `SYS_THREAD_WAIT` | `(uint uId, uint uTimeout, int *pExitCode)` -> PROCESSRESULT: `PROCESS_EXITED` once the thread ended, then its id is gone. `PROCESS_RUNNING` if the time was up or CTRL+C came, `PROCESS_NOT_FOUND` if this process has no such thread. |
| 0x0A04 | `SYS_THREAD_GETID` | `()` -> the id of this thread, unique in the whole system. |
| 0x0A05 | `SYS_THREAD_WAITON` | `(const uint *pAddress, uint uExpected, uint uTimeout)` -> `WAITON_*`. Waits until `SYS_THREAD_WAKE` for the address, if it still holds uExpected. A wake can also come for another address: check again. |
| 0x0A06 | `SYS_THREAD_WAKE` | `(const uint *pAddress)` wakes every thread of this process that waits on the address. |
| 0x0A07 | `SYS_THREAD_YIELD` | `()` gives the rest of the time slice to another thread that is ready. |
| 0x0A08 | `SYS_THREAD_SETBASE` | `(void *pBase)` -> bool. The address in the register FS while this thread runs, 0 at its start. The compiler reads `thread_local` variables through it, see [Threads](Threads.md#variables-of-a-thread). `false` if it is not an address of a process. |
| 0x0A09 | `SYS_THREAD_CPUCOUNT` | `()` -> the number of CPUs that run threads, 1 or more. That many threads can run at once. |
| 0x0B01 | `SYS_CPU_GETINFO` | `(SYSCPUINFO *pOut, uint uMaxCount)` -> number of CPUs, also those that did not fit. Two calls tell how busy each one was in between: what it was not idle. |
| 0x0B02 | `SYS_CPU_GETFEATURES` | `()` -> CPUFEATURE_*, what a process may use. |
| 0x0B03 | `SYS_INTERRUPT_GETINFO` | `(uint uIndex, SYSINTERRUPTINFO *pOut)` -> bool, false after the last one. An interrupt, the CPU that gets it, and how often each CPU got it since the start. |
| 0x0B04 | `SYS_INTERRUPT_SETCPU` | `(uint uIrq, uint uCpu)` -> bool. That CPU handles the interrupts of the device from now on. False if there is no such CPU, or for one that can not move (`bCanMove`), like the timer. |

### Environment variables

Like PATH. Each process has its own, and starts with a copy of those of the process that started it. Names are not case sensitive.

| Number | Call | Parameters, result and notes |
|---|---|---|
| 0x080C | `SYS_ENV_GET` | `(const char *sName, char *sOut, uint uMaxSize)` -> the length of the value, also if it did not fit. 0 if there is no such variable. With `uMaxSize` 0, `sOut` is not used |
| 0x080D | `SYS_ENV_SET` | `(const char *sName, const char *sValue)` -> bool, an empty value removes it. False if the name is not valid (letters, digits and _) or there is no room. |
| 0x080E | `SYS_ENV_ENUM` | `(uint uIndex, char *sOut, uint uMaxSize)` -> the same for "NAME=value" of each, 0 after the last |

### Network

TCP/IP over the first network card that is found. An IP address is a `uint` with its 4 numbers as the bytes in memory order, so 10.0.0.1 is 0x0100000A. Ports are normal numbers. A timeout is in milliseconds, and every wait also stops when CTRL+C is pressed. Connections are closed when the process that opened them exits.

| Number | Call | Parameters, result and notes |
|---|---|---|
| 0x3001 | `SYS_NET_GETINFO` | `(SYSNETINFO *pOut)` -> bool, false if there is no network card |
| 0x3002 | `SYS_NET_CONFIGURE` | `(const SYSNETINFO *pIn)` -> bool, sets uIp, uMask, uGateway and uDns. With uIp 0, asks DHCP and waits up to 10 seconds for an address. False if none came. uDns is then used instead of the DNS servers of DHCP, if it has any. |
| 0x3003 | `SYS_NET_PING` | `(uint uIp, uint uTimeout, uint uSequence)` -> round trip in milliseconds, or `NET_TIMEOUT` |
| 0x3004 | `SYS_NET_RESOLVE` | `(const char *sName, uint *pIp)` -> bool, a name like "example.com", or "10.0.0.1" |
| 0x3005 | `SYS_NET_CONNECT` | `(uint uIp, uint uPort, uint uTimeout, uint uFlags)` -> handle of a TCP connection, 0 if it failed. With `NET_NOWAIT` the handle comes at once, and `SYS_NET_POLL` says when it is connected. |
| 0x3006 | `SYS_NET_LISTEN` | `(uint uPort)` -> handle that waits for TCP connections, 0 if it failed. Port 0 picks a free one. |
| 0x3007 | `SYS_NET_ACCEPT` | `(uint uHandle, uint uTimeout)` -> handle of the next connection, 0 if none came in time |
| 0x3008 | `SYS_NET_SEND` | `(uint uHandle, const void *pIn, uint uBytes, uint uFlags)` -> uBytes, or `NET_ERROR`. Returns when the data is in the send buffer, which can mean waiting for the other side. With `NET_NOWAIT` it returns the bytes that had room, or `NET_TIMEOUT` if none had. |
| 0x3009 | `SYS_NET_RECEIVE` | `(uint uHandle, void *pOut, uint uMaxBytes, uint uTimeout)` -> bytes, 0 when the other side has closed the connection and everything was read, `NET_TIMEOUT` or `NET_ERROR` |
| 0x300A | `SYS_NET_CLOSE` | `(uint uHandle)` -> bool, sends what is left and closes the connection, does not wait |
| 0x300B | `SYS_NET_GETPEER` | `(uint uHandle, SYSNETPEER *pOut)` -> bool, both ends of a connection. For UDP: the local port, and where the last datagram came from. |
| 0x300C | `SYS_NET_UDP_OPEN` | `(uint uPort)` -> handle for UDP on this local port, 0 picks a free one. 0 if it failed. `SYS_NET_CLOSE` closes it. |
| 0x300D | `SYS_NET_UDP_SEND` | `(uint uHandle, uint uIp, uint uPort, const void *pIn, uint uBytes)` -> uBytes, `NET_TIMEOUT` if the receiver was not found, or `NET_ERROR`. At most `NET_UDP_MAX_DATA` bytes. |
| 0x300E | `SYS_NET_UDP_RECEIVE` | `(uint uHandle, void *pOut, uint uMaxBytes, uint uTimeout, SYSNETPEER *pFrom)` -> bytes of one datagram, cut off at uMaxBytes, or `NET_TIMEOUT` / `NET_ERROR`. pFrom can be NULL. |
| 0x3101 | `SYS_NET_POLL` | `(NETPOLL *pItems, uint uCount, uint uTimeout)` -> how many are ready, after waiting for the first one. uTimeout can be `WAIT_FOREVER` or 0. At most `NETPOLL_MAX` (1024). A `NETPOLL` is `{ uint uHandle; ushort uWanted; ushort uReady; }` with `NETPOLL_IN` (1), `NETPOLL_OUT` (4), and in uReady also `NETPOLL_ERROR` (8), `NETPOLL_HANGUP` (0x10) and `NETPOLL_INVALID` (0x20). |
| 0x3102 | `SYS_NET_SHUTDOWN` | `(uint uHandle)` -> bool, sends no more on a connection. It can still receive. |
| 0x1018 | `SYS_NET_LIST` | `(NETCONNECTIONINFO *pOut, uint uMaxCount)` -> count, also those that did not fit. TCP and UDP of all processes. |

[Wi-Fi](Network.md#wifi). None of these waits.

| Number | Call | Parameters, result and notes |
|---|---|---|
| 0x1101 | `SYS_WIFI_GETSTATUS` | `(WIFISTATUS *pOut)` -> bool, `false` if there is no adapter for Wi-Fi |
| 0x1102 | `SYS_WIFI_SEARCH` | `()` -> bool. Looks for all networks, which takes about 3 seconds. A connection stays. |
| 0x1103 | `SYS_WIFI_LIST` | `(WIFINETWORK *pOut, uint uMaxCount)` -> count, also those that did not fit. What was found, the strongest first. |
| 0x1104 | `SYS_WIFI_CONNECT` | `(const WIFICONNECT *pIn)` -> bool, `false` if the password can not be one, or there is no adapter. It is tried until `SYS_WIFI_DISCONNECT`, or until the password was wrong. |
| 0x1105 | `SYS_WIFI_DISCONNECT` | `()` -> bool. The system does not join another network by itself until its next start, or the adapter is plugged in again. |
| 0x1106 | `SYS_WIFI_FORGET` | `(const char *sName)` -> bool. Removes a saved network. `false` if there was none. |

### System

| Number | Call | Parameters, result and notes |
|---|---|---|
| 0x0B05 | `SYS_RANDOM_GET` | `(void *pOut, uint uBytes)` random numbers that nobody can guess, for keys. |
| 0x0B06 | `SYS_REBOOT` | `()` At once, without asking the forms. Does not return. |
| 0x080F | `SYS_EXIT` | `(int iExitCode)` Terminates the process, does not return. |
| 0x0810 | `SYS_ABORT` | `(const char *sReason)` Terminates the process as crashed, does not return. |
| 0x0B0F | `SYS_SHUTDOWN` | `(bool bRestart)` Returns at once. Every form is asked to close, and the processes are terminated after at most 15 seconds. Then the system turns off, or restarts. |
| 0x0811 | `SYS_INSTANCE_CLAIM` | `(const char *sKey)` -> bool. False if another process of the same application, on the same desktop, has this key: its form comes to the front. Otherwise the key is that of this process now. |
| 0x0812 | `SYS_INSTANCE_SETKEY` | `(const char *sKey)` -> bool. Another key for this process. |
| 0x0813 | `SYS_PROCESS_GETFAILEDVERSION` | `()` -> the `TIGHTOS_VERSION()` that the application needs for which starting one last returned `PROCESS_TOO_OLD` or `PROCESS_TOO_NEW`. |
| 0x0103 | `SYS_MEM_RESERVE` | `(uintptr_t uAt, uintptr_t uBytes, uintptr_t uAlignment)` -> the address, 0 if it failed. Keeps addresses free for the process, without memory. See [Memory](Memory.md). |
| 0x0104 | `SYS_MEM_COMMIT` | `(uintptr_t uAddress, uintptr_t uBytes, uint uAccess)` -> bool. Zeroed memory for the reserved pages that have none. |
| 0x0105 | `SYS_MEM_DECOMMIT` | `(uintptr_t uAddress, uintptr_t uBytes)` -> bool. Frees the memory, the addresses stay reserved. |
| 0x0106 | `SYS_MEM_PROTECT` | `(uintptr_t uAddress, uintptr_t uBytes, uint uAccess)` -> bool. Changes the access of committed pages. |
| 0x0107 | `SYS_MEM_RELEASE` | `(uintptr_t uAddress, uintptr_t uBytes)` -> bool. Frees the memory and the addresses. |
| 0x0A0A | `SYS_THREAD_SUSPEND` | `(uint uId)` -> bool. Another thread of this process does not run its own code until it is resumed. |
| 0x0A0B | `SYS_THREAD_RESUME` | `(uint uId)` -> bool, false if it was not suspended. |
| 0x0A0C | `SYS_THREAD_GETREGISTERS` | `(uint uId, DEBUGREGISTERS *pOut)` -> bool. Of a suspended thread of this process. |
| 0x0B10 | `SYS_POWER_GETINFO` | `(SYSPOWERINFO *pOut)` -> bool. Battery, lid and brightness, see [PowerStatus](PowerStatus.md). |
| 0x0B11 | `SYS_POWER_SETBRIGHTNESS` | `(uint uPercent)` -> bool, false if the brightness can not be set. |
| 0x0A0D | `SYS_THREAD_GETCPUTIME` | `(ui64 *pOut)` -> bool. The microseconds of CPU that the calling thread has used. |

### Channels and shared memory

[Channel and SharedMemory](Channels.md) have a function for each. Handles belong to a process, and are closed when it ends.

| Number | Call | Parameters, result and notes |
|---|---|---|
| 0x0C01 | `SYS_CHANNEL_CREATE` | `(uint *pTwo)` -> bool. The handles of the two ends of a new channel. |
| 0x0C02 | `SYS_CHANNEL_START` | `(const char *sPath, const char *sArguments, uint *pChannel, uint *pId, const char *sDirectory)` -> PROCESSRESULT, like `SYS_PROCESS_START`, with a channel to the new process. |
| 0x0C03 | `SYS_CHANNEL_GETPARENT` | `()` -> the channel to the process that started this one with `SYS_CHANNEL_START`, 0 if none did. |
| 0x0C04 | `SYS_CHANNEL_SEND` | `(uint uChannel, const CHANNELMESSAGE *pMessage, uint uTimeout)` -> `CHANNEL_*`. A channel in `pHandles` moves, shared memory is shared. |
| 0x0C05 | `SYS_CHANNEL_RECEIVE` | `(uint uChannel, CHANNELMESSAGE *pMessage, uint uTimeout)` -> `CHANNEL_*`. `uBytes` and `uHandles` are the room, and then what came or is needed. |
| 0x0C06 | `SYS_CHANNEL_WAIT` | `(const uint *pChannels, uint uCount, uint uTimeout)` -> the index of one with a message or a closed other end, or `CHANNEL_WAIT_NONE`. |
| 0x0C07 | `SYS_SHARED_CREATE` | `(uintptr_t uBytes)` -> the handle of new shared memory, zeroed, 0 if it failed. |
| 0x0C08 | `SYS_SHARED_MAP` | `(uint uShared, uint uAccess)` -> its address in this process, 0 if it failed. `SYS_MEM_RELEASE` of all of it takes it away. |
| 0x0C09 | `SYS_SHARED_GETSIZE` | `(uint uShared)` -> its bytes, 0 if it is not shared memory. |
| 0x0C0A | `SYS_HANDLE_CLOSE` | `(uint uHandle)` -> bool. A channel or shared memory. |
| 0x0C0B | `SYS_SHARED_DUPLICATE` | `(uint uShared)` -> another handle of the same shared memory, 0 if it failed. |

```cpp
typedef struct _tag_Channel_Message {
	void *pData;
	uint uBytes;		//To send. To receive: the room, and then what came.
	uint *pHandles;		//Can be NULL without handles.
	uint uHandles;		//Like uBytes.
} CHANNELMESSAGE;
```

`CHANNEL_MAX_BYTES` 65536, `CHANNEL_MAX_HANDLES` 64, `CHANNEL_MAX_QUEUED` 1 MB, `CHANNEL_MAX_MESSAGES` 1024, `CHANNEL_MAX_WAIT` 64,
`HANDLE_MAX_OWNED` 4096, `SHARED_MAX_BYTES` 1 GB.

### Debugging

[ProcessDebugger](Debugging.md) has a function for each. All but `SYS_DEBUG_WAIT` and `SYS_DEBUG_BREAK` need a process that is stopped.

| Number | Call | Parameters, result and notes |
|---|---|---|
| 0x1001 | `SYS_DEBUG_EXPECT` | `(const char *sPath)` The next process with this file, which this process or one that it started starts, stops before its first instruction: `DEBUGEVENT_STARTED`. Result: an id, 0 if there are 16 already. |
| 0x1002 | `SYS_DEBUG_WAIT` | `(uint uId, uint uTimeout, DEBUGEVENT *pOut)` The next thing that happens. Then all threads of the process are stopped. `false` if the time was up. |
| 0x1003 | `SYS_DEBUG_CONTINUE` | `(uint uId, const DEBUGCONTINUE *pIn)` Until the next breakpoint, or one step. |
| 0x1004 | `SYS_DEBUG_BREAK` | `(uint uId)` Stops it: `DEBUGEVENT_BREAK`. `false` if it is stopped already, or did not start yet. |
| 0x1005 | `SYS_DEBUG_END` | `(uint uId, bool bKill)` The process goes on by itself, or is terminated. It is also terminated when the process that debugs it exits. |
| 0x1006 | `SYS_DEBUG_READ` | `(uint uId, uintptr_t uAddress, void *pOut, uint uBytes)` Result: how many bytes, less if not all of it is there. At most `DEBUG_MAX_DATA` (64 KB). |
| 0x1007 | `SYS_DEBUG_WRITE` | `(uint uId, uintptr_t uAddress, const void *pIn, uint uBytes)` Also to code. Other processes with the same application do not get the change. |
| 0x1008 | `SYS_DEBUG_GETREGISTERS` | `(uint uId, uint uThread, DEBUGREGISTERS *pOut)` |
| 0x1009 | `SYS_DEBUG_SETREGISTERS` | `(uint uId, uint uThread, const DEBUGREGISTERS *pIn)` Not those of the FPU. |
| 0x100A | `SYS_DEBUG_LISTTHREADS` | `(uint uId, DEBUGTHREAD *pOut, uint uMaxCount)` Result: how many there are, also those that did not fit. The newest is first. |
| 0x100B | `SYS_DEBUG_LISTMODULES` | `(uint uId, DEBUGMODULE *pOut, uint uMaxCount)` The application, and then its libraries. |
| 0x1019 | `SYS_DEBUG_ATTACH` | `(uint uProcess)` A process that runs. Result: an id like that of `SYS_DEBUG_EXPECT`, 0 if it is debugged already, ends, or is this one. It goes on until `SYS_DEBUG_BREAK`, and is not terminated when this process exits. |

### Looking into the system

See [Looking into the system](Diagnostics.md), which has a function for each. They are for any process.

| Number | Call | Parameters, result and notes |
|---|---|---|
| 0x100C | `SYS_LOG_READ` | `(uint uLog, ui64 uFrom, char *pOut, uint uBytes, KERNELLOGINFO *pInfo)` -> bytes. `KERNELLOG_CURRENT`, or `KERNELLOG_PREVIOUS` for the time before the last restart. The bytes are counted from the start of the system: `uFrom` before the oldest one that is left reads from that. |
| 0x100D | `SYS_CRASH_LIST` | `(CRASHINFO *pOut, uint uMaxCount)` -> how many there are, at most `MAX_CRASHES`. The newest first. |
| 0x100E | `SYS_CRASH_SETRESTART` | `(uint uSeconds)` Restart this long after an error of the kernel. 0 stays at the blue screen, as at the start. |
| 0x100F | `SYS_CRASH_KERNEL` | `(const char *sReason)` The blue screen, for a test. Does not return. |
| 0x1010 | `SYS_THREAD_LIST` | `(THREADINFO *pOut, uint uMaxCount)` -> count, also those that did not fit. Those of the kernel too. |
| 0x1011 | `SYS_THREAD_TRACE` | `(uint uThread, ui64 *pOut, uint uMaxCount)` -> count. Where the thread is, then the return addresses of its callers: first in the kernel, then in the process. |
| 0x1012 | `SYS_MODULE_LIST` | `(uint uProcess, DEBUGMODULE *pOut, uint uMaxCount)` -> count, the application first. Like `SYS_DEBUG_LISTMODULES` for any process. |
| 0x1013 | `SYS_MEMORY_READ` | `(uint uSpace, ui64 uAddress, void *pOut, uint uBytes)` -> bytes, less if not all of it is there. A process, also while it runs, or `MEMORYSPACE_*`. At most `DEBUG_MAX_DATA`. |
| 0x1014 | `SYS_MEMORY_WRITE` | `(uint uSpace, ui64 uAddress, const void *pIn, uint uBytes)` -> bool |
| 0x1015 | `SYS_PCI_LIST` | `(PCIINFO *pOut, uint uMaxCount)` -> count, also those that did not fit. |
| 0x1016 | `SYS_HARDWARE_READ` | `(uint uWhat, uint uAddress, ui64 *pOut)` -> bool, `HARDWARE_*`. `false` if there is nothing like that. |
| 0x1017 | `SYS_HARDWARE_WRITE` | `(uint uWhat, uint uAddress, ui64 uValue)` -> bool |

## Applications and libraries

The files of applications (`.bxe`) and libraries (`.BXL`) are ELF files. See [Libraries](../Kernel/Libraries.md) for what is in them and what the
kernel does with them, and `Source/Common/Elf.h` for the structures.

| Constant | Value | Meaning |
|---|---|---|
| `PROCESS_IMAGE_ADDRESS` | 0x8000000000 (512 GB) | Where the application is. Below it, the kernel has the memory of the system |
| `PROCESS_LIMIT_ADDRESS` | 0x8010000000 | The end of its area. Its stack is right below this |
| `PROCESS_STACK_SIZE` | 0x00010000 | What the stack of `ApplicationMain()` starts with |
| `PROCESS_STACK_MAX` | 0x00800000 | What it can grow to. A page fault below the stack gives it the pages up to there, and the instruction runs again |
| `PROCESS_LIBRARY_ADDRESS` | 0x8010000000 | Where the libraries start |
| `PROCESS_LIBRARY_LIMIT` | 0x8070000000 | Where they end |
| `PROCESS_HEAP_ADDRESS` | 0x8080000000 | Where the heap starts |
| `PROCESS_HEAP_LIMIT` | 0xC000000000 | Where it ends |
| `PROCESS_FORMS_ADDRESS` | 0xC000000000 | Where the pixels of its forms start |
| `PROCESS_FORMS_LIMIT` | 0x10000000000 | Where they end |
| `MEMORY_PAGE_SIZE` | 4096 | |
| `BINARY_MAX_LIBRARIES` | 32 | Libraries in one process |

## Structures and constants

They are on the page of the part that uses them:

| What | Page |
|---|---|
| Colors, `SYSSCREENINFO` | [Console](Console.md), and below |
| `KEYPRESS`, `KEYSTATE`, `KEY_*`, `KEYMOD_*` | [Keyboard](Keyboard.md) |
| `MOUSEEVENT`, `MOUSEMOTION`, `MOUSEBUTTON_*` | [Mouse](Mouse.md) |
| `SYSFILEINFO`, `SYSFILETIME`, `SYSDISKINFO`, `FILE_*`, `FILEATTRIB_*`, `DISKTYPE_*`, `SFSERROR_*` | [Files](Files.md) |
| `ATADISKINFO`, `SYSSFSDISKINFO` | [Disks](Disks.md) |
| `DRIVEREQUEST`, `DRIVEANSWER`, `DRIVE_*` | [A disk of your own](DriveServer.md) |
| `SYSIOCACHESETTINGS`, `SYSIOCACHEINFO`, `IOCACHE_*` | [The write cache](../Kernel/DiskCache.md) |
| `PROCESSINFO`, `PROCESSRESULT`, `PROCESSSTATE`, `APPLICATION_MAX_*`, `ENV_MAX_*` | [Processes](Applications.md) |
| `KERNELLOGINFO`, `CRASHINFO`, `CRASHFRAME`, `THREADINFO`, `PCIINFO`, `KERNELLOG_*`, `THREADSTATE_*`, `MEMORYSPACE_*`, `HARDWARE_*` | [Looking into the system](Diagnostics.md) |
| `DEBUGEVENT`, `DEBUGCONTINUE`, `DEBUGREGISTERS`, `DEBUGTHREAD`, `DEBUGMODULE`, `DEBUG_*` | [Debugging](Debugging.md) |
| `SYSMEMORYINFO` | [Memory and system](System.md) |
| `SystemTime`, `SystemDate` | [Time](Time.md) |
| `SYSNETINFO`, `SYSNETPEER`, `NETCONNECTIONINFO`, `NET_*`, `NETSTATE_*` | [Network](Network.md) |
| `GRAPHICSMODE`, `GRAPHICS_FONT_*` | [Graphics](Graphics.md) |
| `SYSDESKTOPINFO`, `SYSFORMINFO`, `FORMEVENT`, `SYSCONSOLEINFO`, `SYSCONSOLESTART`, `FORM_*`, `FORMSTATE_*` | [Desktop and forms](Desktop.md) |

Only these are not used by processes, since the API has them inside:

| Name | What it is |
|---|---|
| `SYSSCREENINFO` | The text screen: `uWidth`, `uHeight`, `uX`, `uY`, `uAttrib`, and `uPageBytes`, the size of the buffer for `SYS_SCREEN_READ` and `SYS_SCREEN_WRITE` |
| `SYSCHANNELINFO` | A channel of the disk controller: `uDisks`, `uMaxDisks`, `bPresent` |
| `GRAPHICSIMAGE` | What to draw: `pPixels`, the image of the whole screen, and the part of it: `uX`, `uY`, `uWidth`, `uHeight` |
| `FORMCREATE` | A new form: `iX`, `iY`, `uWidth`, `uHeight`, `uFlags`, `sTitle` |
| `WAITON_WOKEN`, `WAITON_TIMEOUT`, `WAITON_INTERRUPTED` | 0, 1 and 2, the results of `SYS_THREAD_WAITON`. The last one is Ctrl+C, or that the process is exiting |
