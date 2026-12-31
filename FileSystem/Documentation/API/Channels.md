# Channels and shared memory

How processes work together. A **channel** carries messages between two ends. **Shared memory** is memory that several processes have at the same
time. Both are named by a handle: a number, never 0, that only the process that has it can use. All that a process has is closed when it ends.

```cpp
#include "Common/Application/API.h"
```

## Channel

```cpp
namespace Channel {
	bool Create(uint *pFirst, uint *pSecond);
	uint Start(const char *sPath, const char *sArguments, uint *pChannel, uint *pProcessId = NULL, const char *sDirectory = NULL);
	uint Parent(void);
	uint Send(uint uChannel, const void *pData, uint uBytes, const uint *pHandles = NULL, uint uHandles = 0, uint uTimeout = WAIT_FOREVER);
	uint Receive(uint uChannel, void *pData, uint *puBytes, uint *pHandles = NULL, uint *puHandles = NULL, uint uTimeout = WAIT_FOREVER);
	uint Wait(const uint *pChannels, uint uCount, uint uTimeout = WAIT_FOREVER);
	bool Close(uint uChannel);
}
```

| Function | What it does |
|---|---|
| `Create()` | The two ends of a new channel. `false` without memory, or if the process has too many handles |
| `Start()` | Starts an application like `StartApplication()`, with a channel between the two. `*pChannel` is the end of this process. Returns a `PROCESSRESULT`, `PROCESS_EXITED` if it started. It runs on a console that is not displayed, and in `sDirectory`, or with `NULL` in the current directory of this process |
| `Parent()` | For an application that was started with `Start()`: its end of that channel. 0 otherwise |
| `Send()` | One message, of up to `CHANNEL_MAX_BYTES`, with up to `CHANNEL_MAX_HANDLES` handles. Waits while the other end has too much that it did not receive |
| `Receive()` | The next message. `*puBytes` is the room in `pData`, and then what came. `*puHandles` is the same for `pHandles` |
| `Wait()` | Waits for several channels, up to `CHANNEL_MAX_WAIT`. Returns the index of the first one that has a message or whose other end is closed, `CHANNEL_WAIT_NONE` when the time is up or if one of them is not a channel |
| `Close()` | Closes one end. The other end gets what was sent, and then `CHANNEL_CLOSED` |

`Send()` and `Receive()` return:

| Result | Meaning |
|---|---|
| `CHANNEL_OK` | Done |
| `CHANNEL_CLOSED` | The other end is closed. `Receive()` first gets all that was sent before |
| `CHANNEL_TIMEOUT` | The time was up. With `uTimeout` 0 they do not wait |
| `CHANNEL_TOO_SMALL` | The message does not fit, and stays. `*puBytes` and `*puHandles` are what it needs |
| `CHANNEL_INVALID` | Not a channel of this process, a handle that can not be sent, or too much at once |
| `CHANNEL_NO_MEMORY` | The kernel has no memory for the message |

- `CHANNEL_CLOSED` says that the other one is gone, not how it ended. `WaitProcess()` only has the exit code of a started process when it is
  already waiting as that ends.
- Each message arrives whole, in the order in which it was sent. Both ends can send and receive, also from several threads.
- An end holds `CHANNEL_MAX_MESSAGES` messages with `CHANNEL_MAX_QUEUED` bytes. Two processes that both only send, and do not receive, wait for
  each other: give `Send()` a time, or receive in another thread.
- A **channel end** in `pHandles` moves: the sender does not have it any more. A **shared memory** handle stays with the sender, and the receiver
  gets one of its own. Close what was received.
- These can not be sent: the two ends of the channel that is sent on, the same channel twice, and a channel that has a channel waiting to be
  received. Otherwise two channels could be in a message of each other, where nobody could close them.

```cpp
//The process that starts another one.
uint uChannel;
if(Channel::Start("C:\\Apps\\Worker.bxe", "", &uChannel) == PROCESS_EXITED)
{
	Channel::Send(uChannel, "Hello", 5);
}

//In Worker.bxe.
char sText[64];
uint uBytes = sizeof(sText);
if(Channel::Receive(Channel::Parent(), sText, &uBytes) == CHANNEL_OK)
{
	//uBytes characters, without a null at the end.
}
```

## SharedMemory

```cpp
namespace SharedMemory {
	uint Create(uintptr_t uBytes);
	void *Map(uint uShared, uint uAccess = MEMORYACCESS_WRITE);
	bool Unmap(void *pAddress, uintptr_t uBytes);
	uintptr_t Size(uint uShared);
	bool Close(uint uShared);
	uint Duplicate(uint uShared);
}
```

| Function | What it does |
|---|---|
| `Create()` | New zeroed memory, rounded up to whole pages, at most `SHARED_MAX_BYTES` (1 GB). Returns its handle, 0 if it failed |
| `Map()` | Where all of it is in this process from now on, `NULL` if it failed. `uAccess` is `MEMORYACCESS_READ` or `MEMORYACCESS_WRITE`. Each call makes another mapping |
| `Unmap()` | Takes a mapping away. It has to be all of it: the address of `Map()` and the size of `Size()` |
| `Size()` | Its bytes, 0 if the handle is not shared memory |
| `Close()` | Closes the handle. The mappings stay |
| `Duplicate()` | Another handle of the same memory, for a second owner that closes it on its own. 0 if it failed |

The memory is freed once no process has a handle or a mapping of it, and no message that waits has it. What one process writes, the others see at
once: use [atomic functions](Threads.md) or messages to say when something is there. A mapping is among the addresses of [Memory](Memory.md), where
`Protect()` works on it, and `Commit()` and `Decommit()` do not.

`ipctest` tests all of this.
