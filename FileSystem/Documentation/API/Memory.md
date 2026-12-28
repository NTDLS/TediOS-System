# Memory

The heap, `malloc()` and `new`, is what an application normally uses. `Memory` is for what manages memory itself, like an allocator, a garbage
collector or a compiler from others: it first **reserves** addresses, which costs no memory, then **commits** the pages that it uses.

```cpp
#include "Common/Application/API.h"
```

```cpp
namespace Memory {
	void *Reserve(uintptr_t uBytes, uintptr_t uAlignment = 0, void *pAt = NULL);
	bool Commit(void *pAddress, uintptr_t uBytes, uint uAccess = MEMORYACCESS_WRITE);
	bool Decommit(void *pAddress, uintptr_t uBytes);
	bool Protect(void *pAddress, uintptr_t uBytes, uint uAccess);
	bool Release(void *pAddress, uintptr_t uBytes);
}
```

| Function | What it does |
|---|---|
| `Reserve()` | Keeps addresses free for the application. `uAlignment` is a power of 2, 0 for a page. `pAt` is where they have to be, `NULL` for anywhere. Returns `NULL` if it failed |
| `Commit()` | Zeroed memory for the reserved pages that have none. Those that have memory keep what is in it, and their access. All or nothing: `false` without memory |
| `Decommit()` | Frees the memory. The addresses stay reserved, and `Commit()` gives zeroed pages again |
| `Protect()` | Changes the access of committed pages. With `MEMORYACCESS_NONE` they keep what is in them, and pages that are not committed are allowed |
| `Release()` | Frees the memory and the addresses, of all of a reservation or a part of it, also of one in the middle. A mapping of [shared memory](Channels.md#sharedmemory) only as a whole |

- Addresses are those of whole pages, `MEMORY_PAGE_SIZE` (4 KB). Sizes are rounded up to whole pages.
- `uAccess` is `MEMORYACCESS_NONE`, `MEMORYACCESS_READ` or `MEMORYACCESS_WRITE`, which includes reading. Code can run from every page that can be read.
- The addresses are from `PROCESS_MEMORY_ADDRESS` to `PROCESS_MEMORY_LIMIT`: 128 GB. Everything is freed when the process ends.
- Using a page without memory or without the access that it takes ends the process, like every bad address. So does a system call that is writing to memory
  that another thread takes away.

```cpp
//1 GB of addresses, of which the first 64 KB are used.
byte *pArea = (byte *)Memory::Reserve(1024 * 1024 * 1024);
if(pArea && Memory::Commit(pArea, 65536))
{
	pArea[0] = 1;
}
Memory::Release(pArea, 1024 * 1024 * 1024);
```

Code from others can use `mmap()` and `mprotect()` of [Newlib](../Libraries/Newlib.md), which are these. `memtest` tests them.
