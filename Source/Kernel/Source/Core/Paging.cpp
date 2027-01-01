////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PAGING_CPP_
#define _PAGING_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Paging, protects the memory of the kernel from processes, and processes from each other. See Paging.H.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"

#include "Efi.h"
#include "Paging.H"
#include "MemoryManager.h"
#include "Scheduler.h"
#include "Smp.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PAGE_PRESENT		0x001u
#define PAGE_WRITABLE		0x002u
#define PAGE_USER			0x004u //Processes have access.
#define PAGE_WRITE_THROUGH	0x008u
#define PAGE_NO_CACHE		0x010u
#define PAGE_WRITE_COMBINING	PAGE_WRITE_THROUGH	//Without PAGE_NO_CACHE, see Processor::EnableWriteCombining().
#define PAGE_LARGE			0x080u //In the third level: a page of 2 MB, not a table.
#define PAGE_SHARED			0x200u //For us, the processor ignores it: the page belongs to a library or to shared memory, and not to the process.
#define PAGE_ADDED			0x400u //For us: Paging_Commit() added it, and takes it back if it can not finish.
#define PAGE_TABLE			(PAGE_PRESENT | PAGE_WRITABLE | PAGE_USER) //The last level decides who has access.
#define PAGE_ADDRESS_MASK	0x000FFFFFFFFFF000ull

#define ENTRIES_PER_TABLE	512u
#define TABLE_SPAN			(ENTRIES_PER_TABLE * MEMORY_PAGE_SIZE) //2 MB, what a table of the last level covers.
#define FIRST_LEVEL_SHIFT	39		//The bits of an address from here up are the entry in the first table.
#define PAGE_SHIFT			12
#define LEVEL_BITS			9
#define SPACE_BITS			47		//Processes can only have addresses below 128 TB.

//Memory that a process can not use up, so that the kernel can keep working.
#define KERNEL_RESERVE		ONEMEGABYTE

#define REGISTER_TABLES		8		//Each is for 512 GB, see Paging_Install().
#define PROCESS_ENTRY		(PROCESS_IMAGE_ADDRESS >> FIRST_LEVEL_SHIFT) //In the first table. Has everything of the process.
#define PROCESS_TABLES		16u		//At most, for a process that starts. Only for the check if there is enough memory.

#if PROCESS_ENTRY < 1 || PROCESS_ENTRY != ((PROCESS_FORMS_LIMIT - 1) >> FIRST_LEVEL_SHIFT) || PROCESS_FORMS_LIMIT % (1ull << FIRST_LEVEL_SHIFT)
	#error "A process must have an entry of the first table for itself: the kernel has nothing in it."
#endif

#if PROCESS_LIBRARY_LIMIT - PROCESS_IMAGE_ADDRESS >= 0x80000000ull
	#error "Code can only reach what is at most 2 GB away, so the applications and libraries stay together."
#endif

/*
	The page tables of a process are only changed with its lock (PROCESS::Lock), or by the thread that makes or frees the process. The ones of the devices
		are only changed when the kernel starts, and with gDisplayLock. Checking the pointers of a process reads them without a lock. That works because:
		- an entry is written at once, and a new table is clear before the entry that points to it is written;
		- the tables of a process are only freed after its last thread has ended;
		- the pages of a process only go away in three places. Paging_Decommit() has the same locks as Paging_UnmapShared(). Paging_GrowHeap() takes back what it could not finish, and *pHeapEnd, which
			IsProcessRange() checks, never had that. Paging_UnmapShared() has the storage lock and those of the network if the process has other threads, see
			SysCall.cpp, so no such call is running then. Any other call that uses the memory after that has a page fault, which ends the process,
			see HandleFault() in ISR.cpp.
*/
static PAGEENTRY *pKernelSpace = NULL; //The first table.
static MUTEX gViewLock;		//For the views of the kernel, see Paging_AllocView(). Others, like gDisplayLock, come before it.

//A zeroed page for a table, the lowest that is free. Tables stay as long as their address space, also when the memory under them was freed
//	long ago. Pages of AllocPage() come from all over memory, so that such tables would leave no large piece of it anywhere.
static PAGEENTRY *AllocTable(void)
{
	return (PAGEENTRY *)Mem->AllocPages(1, 0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void FlushTLB(void)
{
	uintptr_t uDirectory;
	__asm__ __volatile__ ("mov %%cr3, %0; mov %0, %%cr3" : "=r" (uDirectory) : : "memory");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The table that an entry points to.
static PAGEENTRY *TableOf(PAGEENTRY uEntry)
{
	return (PAGEENTRY *)PhysicalToPointer(uEntry & PAGE_ADDRESS_MASK);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Returns the entry of an address in the table of a level: PAGE_SHIFT for a page, PAGE_SHIFT + LEVEL_BITS for 2 MB. Returns
//	NULL if a table on the way there is missing, or there is no memory to create it, or the address is in a large page.
static PAGEENTRY *GetLevelEntry(PAGEENTRY *pSpace, uintptr_t uAddress, uint uLevelShift, bool bCreate)
{
	PAGEENTRY *pTable = pSpace;
	for(uint uShift = FIRST_LEVEL_SHIFT; uShift > uLevelShift; uShift -= LEVEL_BITS)
	{
		PAGEENTRY *pEntry = &pTable[(uAddress >> uShift) % ENTRIES_PER_TABLE];
		if(!(*pEntry & PAGE_PRESENT))
		{
			PAGEENTRY *pNewTable = bCreate ? AllocTable() : NULL;
			if(!pNewTable)
			{
				return NULL;
			}
			*pEntry = PointerToPhysical(pNewTable) | PAGE_TABLE;
		}
		else if(*pEntry & PAGE_LARGE)
		{
			return NULL;
		}
		pTable = TableOf(*pEntry);
	}
	return &pTable[(uAddress >> uLevelShift) % ENTRIES_PER_TABLE];
}

//The entry of one page.
static PAGEENTRY *GetEntry(PAGEENTRY *pSpace, uintptr_t uAddress, bool bCreate)
{
	return GetLevelEntry(pSpace, uAddress, PAGE_SHIFT, bCreate);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Is all of it memory, so that one large page can be used?
static bool IsLargeMemory(uintptr_t uAddress)
{
	for(uint uPage = 0; uPage < ENTRIES_PER_TABLE; uPage++)
	{
		if(!Mem->IsMemory(uAddress + (uPage * MEMORY_PAGE_SIZE)))
		{
			return false;
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Paging_Install(BootStatusMsg bootStatusMsg)
{
	if(!(pKernelSpace = AllocTable()))
	{
	    bootStatusMsg(BMS_FAIL, "Not enough memory for the top page table of the kernel.");
		return false;
	}

	//MemoryManager keeps the physical memory below PROCESS_IMAGE_ADDRESS. Large pages where they fit, but not at the start:
	//	the first page stays away, and the first 2 MB have the memory of the old video modes and the BIOS.
	const uintptr_t uEnd = Mem->EndAddress();
	for(uintptr_t uAddress = MEMORY_PAGE_SIZE; uAddress < uEnd; )
	{
		const bool bLarge = (uAddress % TABLE_SPAN) == 0 && IsLargeMemory(uAddress);
		if(!bLarge && !Mem->IsMemory(uAddress))
		{
			uAddress += MEMORY_PAGE_SIZE; //The hole for the devices.
			continue;
		}
		PAGEENTRY *pEntry = GetLevelEntry(pKernelSpace, uAddress, bLarge ? PAGE_SHIFT + LEVEL_BITS : PAGE_SHIFT, true);
		if(!pEntry)
		{
		    bootStatusMsg(BMS_FAIL, "Not enough memory for the page tables of the physical memory.");
			return false;
		}
		*pEntry = uAddress | PAGE_PRESENT | PAGE_WRITABLE | (bLarge ? PAGE_LARGE : 0);
		uAddress += bLarge ? TABLE_SPAN : MEMORY_PAGE_SIZE;
	}

	//The tables of the devices exist from the start, so that every address space shares them.
	for(uintptr_t uAddress = DEVICE_ADDRESS; uAddress < DEVICE_ADDRESS + DEVICE_MAX_BYTES + TABLE_SPAN; uAddress += TABLE_SPAN)
	{
		if(!GetEntry(pKernelSpace, uAddress, true))
		{
          char sText[96];
          snprintf(sText, sizeof(sText), "Not enough memory for the page tables, mapped up to 0x%llX.", (unsigned long long)uAddress);
          bootStatusMsg(BMS_FAIL, sText);
          return false;
		}
	}

	//The first tables for the registers of devices that are above the memory of the processes. For the first terabytes, where PCs have them. A driver can
	//	still add others before the first process.
	for(uint uTable = 0; uTable < REGISTER_TABLES; uTable++)
	{
		if(!GetLevelEntry(pKernelSpace, REGISTERS_OFFSET + ((uintptr_t)uTable << FIRST_LEVEL_SHIFT), FIRST_LEVEL_SHIFT - LEVEL_BITS, true))
		{
			bootStatusMsg(BMS_FAIL, "Not enough memory for the page tables of the devices.");
			return false;
		}
	}

	//The screen of UEFI stays there. It has the same address in the tables of "Start.asm", which were in use until now.
	const BOOTEFI *pEfi = Efi::Info();
	if(pEfi && pEfi->uScreen && !Paging_MapDevice(pEfi->uScreen, pEfi->uScreenLine * pEfi->uScreenHeight))
	{
		bootStatusMsg(BMS_FAIL, "The memory of the screen can not be mapped.");
		return false;
	}
	__asm__ __volatile__ ("movq %0, %%cr3" : : "r" (PointerToPhysical(pKernelSpace)) : "memory");
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

PAGEENTRY *Paging_KernelSpace(void)
{
	return pKernelSpace;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//What processes can get, in bytes.
static ui64 GetFreeMemory(void)
{
	const ui64 uFreeBytes = (Mem->Pages.uCount - Mem->Pages.uHardware - Mem->UsedPages()) * Mem->Pages.uSize;
	return (uFreeBytes > KERNEL_RESERVE) ? uFreeBytes - KERNEL_RESERVE : 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool MapProcessPages(PAGEENTRY *pSpace, uintptr_t uStartAddress, uintptr_t uEndAddress)
{
	for(uintptr_t uAddress = uStartAddress; uAddress < uEndAddress; uAddress += MEMORY_PAGE_SIZE)
	{
		void *pPage = Mem->AllocPage(MEMORY_PAGE_ATTRIB_PROCESS);
		if(!pPage)
		{
			return false;
		}
		PAGEENTRY *pEntry = GetEntry(pSpace, uAddress, true);
		if(!pEntry)
		{
			Mem->Free(pPage);
			return false;
		}
		*pEntry = PointerToPhysical(pPage) | PAGE_PRESENT | PAGE_WRITABLE | PAGE_USER;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

PAGEENTRY *Paging_CreateSpace(uint uBytes)
{
	const ui64 uRequired = (ui64)uBytes + PROCESS_STACK_SIZE + (PROCESS_TABLES * MEMORY_PAGE_SIZE);
	if(GetFreeMemory() < uRequired)
	{
		return NULL;
	}

	//The first table of the kernel, so everything else of the kernel is shared.
	PAGEENTRY *pSpace = AllocTable();
	if(!pSpace)
	{
		return NULL;
	}
	memcpy(pSpace, pKernelSpace, MEMORY_PAGE_SIZE);

	if(!MapProcessPages(pSpace, PROCESS_LIMIT_ADDRESS - PROCESS_STACK_SIZE, PROCESS_LIMIT_ADDRESS))
	{
		Paging_FreeSpace(pSpace);
		return NULL;
	}
	return pSpace;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Paging_MapImage(PAGEENTRY *pSpace, uintptr_t uAddress, const byte *pMemory, uint uSharedBytes, uint uDataBytes, uint uMemoryBytes)
{
	for(uint uOffset = 0; uOffset < uSharedBytes; uOffset += MEMORY_PAGE_SIZE)
	{
		PAGEENTRY *pEntry = GetEntry(pSpace, uAddress + uOffset, true);
		if(!pEntry)
		{
			return false;
		}
		//pMemory is a view, so its pages are not one after the other, see Paging_AllocView().
		*pEntry = (*GetEntry(pKernelSpace, (uintptr_t)pMemory + uOffset, false) & PAGE_ADDRESS_MASK) | PAGE_PRESENT | PAGE_USER | PAGE_SHARED;
	}

	if(!MapProcessPages(pSpace, uAddress + uSharedBytes, uAddress + uMemoryBytes))
	{
		return false;
	}
	for(uint uOffset = uSharedBytes; uOffset < uDataBytes; uOffset += MEMORY_PAGE_SIZE)
	{
		//All pages of pMemory are whole, the rest of the last one has zeros.
		memcpy(PhysicalToPointer(*GetEntry(pSpace, uAddress + uOffset, false) & PAGE_ADDRESS_MASK), pMemory + uOffset, MEMORY_PAGE_SIZE);
	}
	return true;
}

#define FREE_AT_ONCE	64	//Pages of a process that are freed with one lock of the memory. Their addresses are on the stack.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Frees a table and everything under it, but not the pages of libraries. uLevelShift is as in GetLevelEntry().
static void FreeTable(PAGEENTRY *pTable, uint uLevelShift)
{
	void *pPages[FREE_AT_ONCE];
	uint uPages = 0;
	for(uint uEntry = 0; uEntry < ENTRIES_PER_TABLE; uEntry++)
	{
		if(!(pTable[uEntry] & PAGE_PRESENT))
		{
			continue;
		}
		if(uLevelShift > PAGE_SHIFT)
		{
			FreeTable(TableOf(pTable[uEntry]), uLevelShift - LEVEL_BITS);
		}
		else if(!(pTable[uEntry] & PAGE_SHARED))
		{
			pPages[uPages++] = PhysicalToPointer(pTable[uEntry] & PAGE_ADDRESS_MASK);
			if(uPages == FREE_AT_ONCE)
			{
				Mem->FreeMany(pPages, uPages);
				uPages = 0;
			}
		}
	}
	Mem->FreeMany(pPages, uPages);
	Mem->Free(pTable);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Paging_FreeSpace(PAGEENTRY *pSpace)
{
	if(pSpace[PROCESS_ENTRY] & PAGE_PRESENT)
	{
		FreeTable(TableOf(pSpace[PROCESS_ENTRY]), FIRST_LEVEL_SHIFT - LEVEL_BITS);
	}
	Mem->Free(pSpace);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Paging_IsStackRoom(uintptr_t uAddress)
{
	return uAddress >= PROCESS_LIMIT_ADDRESS - PROCESS_STACK_MAX && uAddress < PROCESS_LIMIT_ADDRESS;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The entry of the page at *pAddress, or NULL after moving *pAddress to the next 2 MB, where no page of this one has a table. So a large range that was
//	never committed takes no time.
static PAGEENTRY *EntryOrSkip(PAGEENTRY *pSpace, uintptr_t *pAddress)
{
	PAGEENTRY *pEntry = GetEntry(pSpace, *pAddress, false);
	if(!pEntry)
	{
		*pAddress = *pAddress - (*pAddress % TABLE_SPAN) + TABLE_SPAN;
	}
	return pEntry;
}

//A page without access is present for the kernel only: it keeps what is in it, and is freed like every other.
static PAGEENTRY AccessFlags(uint uAccess)
{
	return PAGE_PRESENT | (uAccess == MEMORYACCESS_NONE ? 0 : PAGE_USER) | (uAccess == MEMORYACCESS_WRITE ? PAGE_WRITABLE : 0);
}

//No CPU remembers the old entries of the process after this.
static void FlushEverywhere(void)
{
	FlushTLB();
	Smp::FlushOthers();
}

bool Paging_Commit(PAGEENTRY *pSpace, uintptr_t uStart, uintptr_t uEnd, uint uAccess, uint *pAdded)
{
	uint uMissing = 0;
	for(uintptr_t uAddress = uStart; uAddress < uEnd; )
	{
		const uintptr_t uHere = uAddress;
		const PAGEENTRY *pEntry = EntryOrSkip(pSpace, &uAddress);
		if(pEntry)
		{
			uMissing += (*pEntry & PAGE_PRESENT) ? 0 : 1;
			uAddress += MEMORY_PAGE_SIZE;
		}
		else{
			uMissing += (uint)(((uAddress < uEnd ? uAddress : uEnd) - uHere) / MEMORY_PAGE_SIZE);
		}
	}
	//With the tables, as in Paging_GrowHeap().
	*pAdded = 0;
	if(((ui64)uMissing + uMissing / ENTRIES_PER_TABLE + 4) * MEMORY_PAGE_SIZE > GetFreeMemory())
	{
		return uMissing == 0;
	}

	bool bOK = true;
	for(uintptr_t uAddress = uStart; uAddress < uEnd && bOK; uAddress += MEMORY_PAGE_SIZE)
	{
		PAGEENTRY *pEntry = GetEntry(pSpace, uAddress, true);
		if(pEntry && !(*pEntry & PAGE_PRESENT))
		{
			void *pPage = Mem->AllocPage(MEMORY_PAGE_ATTRIB_PROCESS);
			if(pPage)
			{
				*pEntry = PointerToPhysical(pPage) | AccessFlags(uAccess) | PAGE_ADDED;
			}
			bOK = pPage != NULL;
		}
		else{
			bOK = pEntry != NULL;
		}
	}

	//Other processes can have taken the memory in between: then what this added goes again.
	for(uintptr_t uAddress = uStart; uAddress < uEnd; )
	{
		PAGEENTRY *pEntry = EntryOrSkip(pSpace, &uAddress);
		if(!pEntry)
		{
			continue;
		}
		if(*pEntry & PAGE_ADDED)
		{
			*pEntry &= ~(PAGEENTRY)(PAGE_ADDED | (bOK ? 0 : PAGE_PRESENT));
			*pAdded += bOK ? 1 : 0;
		}
		uAddress += MEMORY_PAGE_SIZE;
	}
	if(!bOK)
	{
		(void)Paging_Decommit(pSpace, uStart, uEnd);
	}
	return bOK; //Nothing was at these addresses before, so no CPU remembers an old entry.
}

//A page is first made not present, and only freed once no CPU remembers it. It is the only kind of entry that is not present and not zero.
uint Paging_Decommit(PAGEENTRY *pSpace, uintptr_t uStart, uintptr_t uEnd)
{
	uint uPresent = 0;
	for(uintptr_t uAddress = uStart; uAddress < uEnd; )
	{
		PAGEENTRY *pEntry = EntryOrSkip(pSpace, &uAddress);
		if(pEntry)
		{
			uPresent += (*pEntry & PAGE_PRESENT) ? 1 : 0;
			*pEntry &= ~(PAGEENTRY)PAGE_PRESENT;
			uAddress += MEMORY_PAGE_SIZE;
		}
	}
	FlushEverywhere();

	uint uFreed = 0;
	for(uintptr_t uAddress = uStart; uAddress < uEnd; )
	{
		PAGEENTRY *pEntry = EntryOrSkip(pSpace, &uAddress);
		if(pEntry)
		{
			if(*pEntry)
			{
				Mem->Free(PhysicalToPointer(*pEntry & PAGE_ADDRESS_MASK));
				*pEntry = 0;
				uFreed++;
			}
			uAddress += MEMORY_PAGE_SIZE;
		}
	}
	return uFreed; //Including the ones that Paging_Commit() took back, which were not present any more.
}

bool Paging_Protect(PAGEENTRY *pSpace, uintptr_t uStart, uintptr_t uEnd, uint uAccess)
{
	for(uintptr_t uAddress = uStart; uAddress < uEnd && uAccess != MEMORYACCESS_NONE; uAddress += MEMORY_PAGE_SIZE)
	{
		const PAGEENTRY *pEntry = GetEntry(pSpace, uAddress, false);
		if(!pEntry || !(*pEntry & PAGE_PRESENT))
		{
			return false;
		}
	}
	for(uintptr_t uAddress = uStart; uAddress < uEnd; )
	{
		PAGEENTRY *pEntry = EntryOrSkip(pSpace, &uAddress);
		if(pEntry)
		{
			if(*pEntry & PAGE_PRESENT)
			{
				*pEntry = (*pEntry & (PAGE_ADDRESS_MASK | PAGE_SHARED)) | AccessFlags(uAccess);
			}
			uAddress += MEMORY_PAGE_SIZE;
		}
	}
	FlushEverywhere();
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////

//From the top down, one page at a time: when the memory runs out, *pStackStart is still where the mapped pages start.
bool Paging_GrowStack(PAGEENTRY *pSpace, uintptr_t *pStackStart, uintptr_t uAddress)
{
	const uintptr_t uLowest = PROCESS_LIMIT_ADDRESS - PROCESS_STACK_MAX + MEMORY_PAGE_SIZE; //The page below it stays unmapped.
	if(uAddress < uLowest || uAddress >= *pStackStart)
	{
		return false;
	}
	const uintptr_t uStart = uAddress - (uAddress % MEMORY_PAGE_SIZE);
	if(((*pStackStart - uStart) / MEMORY_PAGE_SIZE + 4) * MEMORY_PAGE_SIZE > GetFreeMemory())
	{
		return false;
	}
	while(*pStackStart > uStart)
	{
		if(!MapProcessPages(pSpace, *pStackStart - MEMORY_PAGE_SIZE, *pStackStart))
		{
			return false;
		}
		*pStackStart -= MEMORY_PAGE_SIZE;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uintptr_t Paging_GrowHeap(PAGEENTRY *pSpace, uintptr_t *pHeapEnd, uint uPages)
{
	if(uPages < 1 || uPages > (PROCESS_HEAP_LIMIT - *pHeapEnd) / MEMORY_PAGE_SIZE)
	{
		return 0;
	}

	//With the tables: one for every 2 MB, and what is above them.
	if(((ui64)uPages + uPages / ENTRIES_PER_TABLE + 4) * MEMORY_PAGE_SIZE > GetFreeMemory())
	{
		return 0;
	}

	const uintptr_t uStartAddress = *pHeapEnd;
	uintptr_t uEndAddress = uStartAddress; //*pHeapEnd only changes when all of it is there.

	for(uint uPage = 0; uPage < uPages; uPage++)
	{
		PAGEENTRY *pEntry = GetEntry(pSpace, uEndAddress, true);
		void *pPage = pEntry ? Mem->AllocPage(MEMORY_PAGE_ATTRIB_PROCESS) : NULL;
		if(!pPage)
		{
			//Undo, the heap only grows by the full amount. Another thread of the process can have used the pages, although it should not: they are
			//	only free once no CPU remembers them.
			for(uintptr_t uAddress = uStartAddress; uAddress < uEndAddress; uAddress += MEMORY_PAGE_SIZE)
			{
				*GetEntry(pSpace, uAddress, false) &= ~(PAGEENTRY)PAGE_PRESENT;
			}
			FlushTLB();
			Smp::FlushOthers();
			for(uintptr_t uAddress = uStartAddress; uAddress < uEndAddress; uAddress += MEMORY_PAGE_SIZE)
			{
				pEntry = GetEntry(pSpace, uAddress, false);
				Mem->Free(PhysicalToPointer(*pEntry & PAGE_ADDRESS_MASK));
				*pEntry = 0;
			}
			return 0;
		}

		*pEntry = PointerToPhysical(pPage) | PAGE_PRESENT | PAGE_WRITABLE | PAGE_USER;
		uEndAddress += MEMORY_PAGE_SIZE;
	}

	*pHeapEnd = uEndAddress;
	FlushTLB();
	return uStartAddress;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Paging_HasFreeMemory(ui64 uBytes)
{
	return uBytes <= GetFreeMemory();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Paging_MapPages(PAGEENTRY *pSpace, uintptr_t uStart, void *const *ppPages, uint uCount, uint uAccess)
{
	for(uint uPage = 0; uPage < uCount; uPage++)
	{
		PAGEENTRY *pEntry = GetEntry(pSpace, uStart + (uintptr_t)uPage * MEMORY_PAGE_SIZE, true);
		if(!pEntry)
		{
			Paging_UnmapPages(pSpace, uStart, uStart + (uintptr_t)uPage * MEMORY_PAGE_SIZE);
			return false;
		}
		*pEntry = PointerToPhysical(ppPages[uPage]) | AccessFlags(uAccess) | PAGE_SHARED;
	}
	return true; //Nothing was at these addresses before, so no CPU remembers an old entry.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//As in Paging_Decommit(): first not present, and only then is anything freed.
void Paging_UnmapPages(PAGEENTRY *pSpace, uintptr_t uStart, uintptr_t uEnd)
{
	for(uintptr_t uAddress = uStart; uAddress < uEnd; )
	{
		PAGEENTRY *pEntry = EntryOrSkip(pSpace, &uAddress);
		if(pEntry)
		{
			*pEntry &= ~(PAGEENTRY)PAGE_PRESENT;
			uAddress += MEMORY_PAGE_SIZE;
		}
	}
	FlushEverywhere();
	for(uintptr_t uAddress = uStart; uAddress < uEnd; )
	{
		PAGEENTRY *pEntry = EntryOrSkip(pSpace, &uAddress);
		if(pEntry)
		{
			if(*pEntry && !(*pEntry & PAGE_SHARED))
			{
				Mem->Free(PhysicalToPointer(*pEntry & PAGE_ADDRESS_MASK));
			}
			*pEntry = 0;
			uAddress += MEMORY_PAGE_SIZE;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The first place from uStart to uLimit that has room for uPages pages, and 0 if there is none. The tables that are missing are made on the way.
static uintptr_t FindRoom(PAGEENTRY *pSpace, uintptr_t uStart, uintptr_t uLimit, uint uPages)
{
	for(uintptr_t uAddress = uStart; uAddress < uStart + (uPages * MEMORY_PAGE_SIZE); uAddress += MEMORY_PAGE_SIZE)
	{
		PAGEENTRY *pEntry = (uAddress < uLimit) ? GetEntry(pSpace, uAddress, true) : NULL;
		if(!pEntry)
		{
			return 0;
		}
		if(*pEntry & PAGE_PRESENT)
		{
			uStart = uAddress + MEMORY_PAGE_SIZE;
		}
	}
	return uStart;
}

//Takes the pages of a view away and frees them. With gViewLock.
static void FreeViewPages(uintptr_t uView, uint uPages)
{
	for(uint uPage = 0; uPage < uPages; uPage++)
	{
		*GetEntry(pKernelSpace, uView + (uPage * MEMORY_PAGE_SIZE), false) &= ~(PAGEENTRY)PAGE_PRESENT; //Still says which page.
	}
	FlushTLB();
	Smp::FlushOthers();
	for(uint uPage = 0; uPage < uPages; uPage++)
	{
		PAGEENTRY *pEntry = GetEntry(pKernelSpace, uView + (uPage * MEMORY_PAGE_SIZE), false);
		Mem->Free(PhysicalToPointer(*pEntry & PAGE_ADDRESS_MASK));
		*pEntry = 0;
	}
}

//Takes zeroed pages from anywhere, and gives the kernel them one after the other. Returns 0 without memory. With gViewLock. The tables
//	of the views are under an entry of the first table that every address space has, see Paging_Install(), so all of them see a view.
static uintptr_t MakeView(uint uPages, uint uAttributes)
{
	const uintptr_t uView = Paging_HasFreeMemory((ui64)uPages * MEMORY_PAGE_SIZE)
		? FindRoom(pKernelSpace, SHARED_VIEW_ADDRESS, SHARED_VIEW_LIMIT, uPages) : 0;
	for(uint uPage = 0; uView && uPage < uPages; uPage++)
	{
		void *pPage = Mem->AllocPage(uAttributes); //Zeroed.
		if(!pPage)
		{
			FreeViewPages(uView, uPage);
			return 0;
		}
		*GetEntry(pKernelSpace, uView + (uPage * MEMORY_PAGE_SIZE), false) = PointerToPhysical(pPage) | PAGE_PRESENT | PAGE_WRITABLE;
	}
	return uView; //Nothing was there before, so no CPU can remember an old entry.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void *Paging_AllocView(uint uBytes)
{
	const uint uPages = (uBytes + MEMORY_PAGE_SIZE - 1) / MEMORY_PAGE_SIZE;
	if(uBytes < 1 || uBytes > SHARED_VIEW_LIMIT - SHARED_VIEW_ADDRESS)
	{
		return NULL;
	}
	MutexGuard Guard(&gViewLock);
	return (void *)MakeView(uPages, 0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Paging_FreeView(void *pView, uint uBytes)
{
	MutexGuard Guard(&gViewLock);
	FreeViewPages((uintptr_t)pView, (uBytes + MEMORY_PAGE_SIZE - 1) / MEMORY_PAGE_SIZE);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The pages can be anywhere in physical memory: a large form can not count on that much of it in one piece. Both the kernel and the process
//	have them one after the other.
void *Paging_MapShared(PAGEENTRY *pSpace, uint uBytes, uintptr_t *pProcessAddress)
{
	const uint uPages = (uBytes + MEMORY_PAGE_SIZE - 1) / MEMORY_PAGE_SIZE;
	if(uBytes < 1 || uBytes > PROCESS_FORMS_LIMIT - PROCESS_FORMS_ADDRESS)
	{
		return NULL;
	}

	const uintptr_t uStart = FindRoom(pSpace, PROCESS_FORMS_ADDRESS, PROCESS_FORMS_LIMIT, uPages);
	if(!uStart)
	{
		return NULL;
	}

	MutexGuard Guard(&gViewLock);
	const uintptr_t uView = MakeView(uPages, MEMORY_PAGE_ATTRIB_PROCESS);
	if(!uView)
	{
		return NULL;
	}
	for(uint uPage = 0; uPage < uPages; uPage++)
	{
		const PAGEENTRY uEntry = *GetEntry(pKernelSpace, uView + (uPage * MEMORY_PAGE_SIZE), false);
		*GetEntry(pSpace, uStart + (uPage * MEMORY_PAGE_SIZE), false) = (uEntry & PAGE_ADDRESS_MASK) | PAGE_PRESENT | PAGE_WRITABLE | PAGE_USER;
	}
	*pProcessAddress = uStart;
	return (void *)uView;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Paging_UnmapView(void *pView, uint uBytes)
{
	MutexGuard Guard(&gViewLock);
	const uint uPages = (uBytes + MEMORY_PAGE_SIZE - 1) / MEMORY_PAGE_SIZE;
	for(uint uPage = 0; uPage < uPages; uPage++)
	{
		*GetEntry(pKernelSpace, (uintptr_t)pView + (uPage * MEMORY_PAGE_SIZE), false) = 0;
	}
	FlushTLB();
	Smp::FlushOthers();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Paging_UnmapShared(PAGEENTRY *pSpace, uintptr_t uProcessAddress, uint uBytes)
{
	const uint uPages = (uBytes + MEMORY_PAGE_SIZE - 1) / MEMORY_PAGE_SIZE;
	for(uint uPage = 0; uPage < uPages; uPage++)
	{
		*GetEntry(pSpace, uProcessAddress + (uPage * MEMORY_PAGE_SIZE), false) &= ~(PAGEENTRY)PAGE_PRESENT; //Still says which page.
	}

	//Other threads of the process can run on other CPUs, which remember the old entries. Only then it can be used again.
	FlushTLB();
	Smp::FlushOthers();
	for(uint uPage = 0; uPage < uPages; uPage++)
	{
		PAGEENTRY *pEntry = GetEntry(pSpace, uProcessAddress + (uPage * MEMORY_PAGE_SIZE), false);
		Mem->Free(PhysicalToPointer(*pEntry & PAGE_ADDRESS_MASK));
		*pEntry = 0;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void *Paging_MapDevice(uintptr_t uPhysicalAddress, uint uBytes)
{
	//The offset in 2 MB is the same as without paging, see Efi::ScreenMemory().
	const uint uOffset = uPhysicalAddress % TABLE_SPAN;
	const uint uEndPage = (uOffset + uBytes + MEMORY_PAGE_SIZE - 1) / MEMORY_PAGE_SIZE;

	if(uBytes < 1 || uBytes > DEVICE_MAX_BYTES || uPhysicalAddress + (uBytes - 1) < uPhysicalAddress)
	{
		return NULL;
	}

	//The tables exist and are shared, see Paging_Install().
	bool bOther = false; //Something else was there, which other CPUs can remember.
	for(uint uPage = uOffset / MEMORY_PAGE_SIZE; uPage < uEndPage; uPage++)
	{
		PAGEENTRY *pEntry = GetEntry(pKernelSpace, DEVICE_ADDRESS + (uPage * MEMORY_PAGE_SIZE), false);
		const PAGEENTRY uNew = (uPhysicalAddress - uOffset + (uPage * MEMORY_PAGE_SIZE)) | PAGE_PRESENT | PAGE_WRITABLE | PAGE_WRITE_COMBINING;
		bOther |= (*pEntry & PAGE_PRESENT) && (*pEntry & PAGE_ADDRESS_MASK) != (uNew & PAGE_ADDRESS_MASK);
		*pEntry = uNew;
	}

	FlushTLB();
	if(bOther)
	{
		Smp::FlushOthers();
	}
	return (void *)((uintptr_t)DEVICE_ADDRESS + uOffset);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void *Paging_MapRegisters(uintptr_t uPhysicalAddress)
{
	const uintptr_t uPage = uPhysicalAddress & PAGE_ADDRESS_MASK;
	if(uPage >= REGISTERS_OFFSET || Mem->IsMemory(uPage))
	{
		return NULL; //Memory is there, or the address is too high.
	}
	//A new entry in the first table is not in the address spaces that exist already.
	const uintptr_t uAddress = (uintptr_t)RegistersToPointer(uPage);
	if(!(pKernelSpace[uAddress >> FIRST_LEVEL_SHIFT] & PAGE_PRESENT) && Scheduler::IsRunning() && Scheduler::Current()->pProcess)
	{
		return NULL;
	}
	PAGEENTRY *pEntry = GetEntry(pKernelSpace, uAddress, true);
	if(!pEntry)
	{
		return NULL;
	}
	if(*pEntry & PAGE_PRESENT)
	{
		return RegistersToPointer(uPhysicalAddress); //Its driver has it already.
	}
	*pEntry = uPage | PAGE_PRESENT | PAGE_WRITABLE | PAGE_WRITE_THROUGH | PAGE_NO_CACHE;
	FlushTLB();
	return RegistersToPointer(uPhysicalAddress);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Paging_IsKernelPage(uintptr_t uAddress)
{
	if((uAddress >> SPACE_BITS) || (uAddress >> FIRST_LEVEL_SHIFT) == PROCESS_ENTRY)
	{
		return false;
	}
	const PAGEENTRY *pLarge = GetLevelEntry(pKernelSpace, uAddress, PAGE_SHIFT + LEVEL_BITS, false);
	if(!pLarge || !(*pLarge & PAGE_PRESENT) || (*pLarge & PAGE_LARGE))
	{
		return pLarge && (*pLarge & PAGE_PRESENT);
	}
	const PAGEENTRY *pEntry = GetEntry(pKernelSpace, uAddress, false);
	return pEntry && (*pEntry & PAGE_PRESENT);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Paging_IsProcessRange(PAGEENTRY *pSpace, uintptr_t uAddress, uintptr_t uBytes, bool bWrite)
{
	const uint uRequired = PAGE_PRESENT | PAGE_USER | (bWrite ? PAGE_WRITABLE : 0);

	uintptr_t uLastAddress = uAddress + (uBytes > 0 ? uBytes - 1 : 0);
	if(uLastAddress < uAddress || (uLastAddress >> SPACE_BITS) != 0)
	{
		return false; //Wraps around the end of memory, or is above what a process can have.
	}

	uintptr_t uPage = uAddress / MEMORY_PAGE_SIZE;
	for(; uPage <= uLastAddress / MEMORY_PAGE_SIZE; uPage++)
	{
		PAGEENTRY *pEntry = GetEntry(pSpace, uPage * MEMORY_PAGE_SIZE, false);
		if(!pEntry || (*pEntry & uRequired) != uRequired)
		{
			return false;
		}
	}

	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The entry of a page that the process has. NULL if there is none.
static PAGEENTRY *ProcessEntry(PAGEENTRY *pSpace, uintptr_t uAddress)
{
	PAGEENTRY *pEntry = (uAddress >> SPACE_BITS) ? NULL : GetEntry(pSpace, uAddress, false);
	return (pEntry && (*pEntry & PAGE_PRESENT) && (*pEntry & PAGE_USER)) ? pEntry : NULL;
}

//The bytes from the address to the end of its page, at most uBytes.
static uint BytesInPage(uintptr_t uAddress, uint uBytes)
{
	const uint uRest = MEMORY_PAGE_SIZE - (uint)(uAddress % MEMORY_PAGE_SIZE);
	return (uBytes < uRest) ? uBytes : uRest;
}

uint Paging_ReadSpace(PAGEENTRY *pSpace, uintptr_t uAddress, void *pOut, uint uBytes)
{
	uint uDone = 0;
	while(uDone < uBytes)
	{
		const PAGEENTRY *pEntry = ProcessEntry(pSpace, uAddress + uDone);
		if(!pEntry)
		{
			break;
		}
		const uint uPart = BytesInPage(uAddress + uDone, uBytes - uDone);
		memcpy((byte *)pOut + uDone, (const byte *)PhysicalToPointer(*pEntry & PAGE_ADDRESS_MASK) + (uAddress + uDone) % MEMORY_PAGE_SIZE, uPart);
		uDone += uPart;
	}
	return uDone;
}

bool Paging_WriteSpace(PAGEENTRY *pSpace, uintptr_t uAddress, const void *pIn, uint uBytes)
{
	bool bFlush = false;
	uint uDone = 0;
	while(uDone < uBytes)
	{
		PAGEENTRY *pEntry = ProcessEntry(pSpace, uAddress + uDone);
		if(!pEntry)
		{
			break;
		}
		if((*pEntry & PAGE_SHARED) && !(*pEntry & PAGE_WRITABLE)) //Shared memory that is written to stays shared.
		{
			void *pCopy = (GetFreeMemory() > MEMORY_PAGE_SIZE) ? Mem->AllocPage(MEMORY_PAGE_ATTRIB_PROCESS) : NULL;
			if(!pCopy)
			{
				break;
			}
			memcpy(pCopy, PhysicalToPointer(*pEntry & PAGE_ADDRESS_MASK), MEMORY_PAGE_SIZE);
			*pEntry = PointerToPhysical(pCopy) | (*pEntry & ~(PAGE_ADDRESS_MASK | PAGE_SHARED));
			bFlush = true;
		}
		const uint uPart = BytesInPage(uAddress + uDone, uBytes - uDone);
		memcpy((byte *)PhysicalToPointer(*pEntry & PAGE_ADDRESS_MASK) + (uAddress + uDone) % MEMORY_PAGE_SIZE, (const byte *)pIn + uDone, uPart);
		uDone += uPart;
	}
	if(bFlush)
	{
		FlushTLB();
		Smp::FlushOthers(); //One that ran the process can remember the old page.
	}
	return uDone == uBytes;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uintptr_t Paging_FaultAddress(void)
{
	uintptr_t uAddress;
	__asm__ __volatile__ ("mov %%cr2, %0" : "=r" (uAddress));
	return uAddress;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
