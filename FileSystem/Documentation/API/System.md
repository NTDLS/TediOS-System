# Memory and system

## The heap

`API/Heap.h`. All threads can use it.

| Function | What it does |
|---|---|
| `void *malloc(size_t uBytes)` | Memory that is not cleared. `NULL` if there is none |
| `void *calloc(size_t uElementCount, size_t uElementSize)` | `uCount * uSize` bytes, all 0 |
| `void *realloc(void *pAddress, size_t uTotalBytes)` | Makes it larger or smaller, and can move it. `pAddress` can be `NULL`. If it fails it returns `NULL`, and the old memory is still there |
| `void free(void *pAddress)` | Gives it back. `NULL` does nothing |
| `char *DuplicateText(const char *sText)` | A copy of a text. `NULL` if there is not enough memory |
| `void *AllocateAligned(size_t uAlignment, size_t uBytes)` | At a multiple of `uAlignment`, a power of 2. `realloc()` does not keep that |
| `size_t GetAllocationSize(void *pAddress)` | How many bytes there are, which can be some more than you asked for |
| `new`, `new[]`, `delete`, `delete[]` | The same heap, with constructors and destructors. `new` never returns `NULL`: without memory, the process exits with a message |

Use `malloc()` when the size comes from outside, like a file, and tell the user when there is not enough. Use `new` for objects.

Every address is a multiple of 16 (`BLOCK_ALIGNMENT` in `Heap.cpp`). The heap grows by at least 64 KB (`MIN_GROW_PAGES`, 16 pages) and does
not give memory back to the kernel until the process exits. It can use all the memory that the PC has, and one block can be as large as that.

It is as fast with a hundred thousand blocks in use as with none: free blocks are in lists by size, and only those are searched. All threads
share one lock, which is held for a moment only.

The heap ends the process with a message when it sees that an application damaged it: when memory is freed twice, when something wrote past the
end of a block that is then freed, or wrote to memory after freeing it. It only looks at the blocks that it needs, so it can notice this later
than it happened.

## Ending

`API/System.h`.

| Function | What it does |
|---|---|
| `void Exit(int iExitCode)` | Terminates the process from anywhere. Destructors do not run |
| `void Abort(const char *sReason)` | Ends it as crashed, with a message |
| `void ShutDown(bool bRestart)` | Turns the PC off, or restarts it. Returns at once: every form is [asked to close](../Kernel/HyperV.md#shutting-down) first, also those of this application |
| `void Reboot()` | Restarts the PC, at once and without asking anybody. Save and close files first |

## Random numbers

`void GetRandomBytes(void *pOut, uint uBytes)` gives random numbers that nobody can guess, for keys and passwords. The kernel makes them from the moments of
interrupts and from the `rdrand` of the processor. For a game, `rand()` is enough and faster.

## The memory of the PC

`void GetMemoryInfo(SYSMEMORYINFO *pOut)` fills a `SYSMEMORYINFO`:

| Member | Meaning |
|---|---|
| `Physical.uBase`, `uExtended`, `uShadow`, `uTotal`, `uUnreserved` | What the BIOS reports, in bytes. `uExtended` is everything above 1 MB, also above 4 GB |
| `Status.uBytesTotal`, `uBytesUsed`, `uBytesFree` | What the kernel gives out |
| `uint uPageCount`<br>`uint uUsedPages`<br>`uint uManagerPages`<br>`uint uPageSize` | The same in pages of `uPageSize` (128) bytes |

The bytes are `ui64`: a PC can have more than 4 GB.

```cpp
#include "Common/Application/API.h"
#include "Common/String.H"
#include "Common/sprintf.H"

extern "C" int ApplicationMain(void)
{
	SYSMEMORYINFO Info;
	char sFree[32];
	GetMemoryInfo(&Info);
	printf("\n%s free", FriendlySize(sFree, sizeof(sFree), Info.Status.uBytesFree, 1));
	return 0;
}
```

## BIOS or UEFI

`bool IsUefi()` is `true` when the PC started TightOS with [UEFI](../Kernel/Boot.md#uefi).

## The version

`Common/OS.h` has `OS_NAME` and `OS_VERSION`, which `ver` and the start of the system display. `OS_VERSION` is `TIGHTOS_ABI_MAJOR`,
`TIGHTOS_ABI_MINOR` and `TIGHTOS_ABI_PATCH` of `Common/Version.h` as text, like `1.5.0`: TightOS has no other version number.

`uint GetSystemVersion()` is the version of the system that the application runs on, which can be newer than the one that it was built for, see
[Compatibility](../Kernel/Compatibility.md). Compare it with `TIGHTOS_VERSION(1, 3)`, or take it apart with `TIGHTOS_VERSION_MAJOR()` and
`TIGHTOS_VERSION_MINOR()`, all from `Common/Version.h`.
