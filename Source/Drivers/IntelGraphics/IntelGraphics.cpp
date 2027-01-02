////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The graphics processor of Intel's "Bay Trail" chips (Atom, Celeron and Pentium of 2013 and 2014), Intel's "Gen7". Only its copy engine is used, the
        blitter: it fills and copies rectangles.

    The processor finds memory through a table of its own (the global GTT), with an entry for each page. The firmware has set up the start of it for
        the screen, which stays as it is. The driver takes a window far above that. The engine reads commands from a ring of memory, up to the place
        that the register TAIL says. Each batch ends with a command that writes a number, which says that all before it is done.

    The registers, and their names, are those of the driver "i915" of Linux.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "IntelGraphics.h"

using namespace Intel;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Registers, in the first half of the first memory range. The second half is the table, see GTT_OFFSET.
#define GFX_FLSH_CNTL			0x101008	//1 makes the processor see the changes of the table.
#define FORCEWAKE				0x1300B0	//Keeps the part with the engines powered. The upper 16 bits say which bits are written.
#define FORCEWAKE_ACK			0x1300B4
#define BLT_HWS_PGA				0x4280		//A page that the engine writes its state to.
#define BLT_TAIL				0x22030
#define BLT_HEAD				0x22034
#define BLT_START				0x22038
#define BLT_CTL					0x2203C
#define BLT_MI_MODE				0x2209C

#define MASKED_ON(b)			(((b) << 16) | (b))
#define MASKED_OFF(b)			((b) << 16)
#define MI_MODE_IDLE			0x0200
#define MI_MODE_STOP			0x0100
#define HEAD_ADDRESS			0x001FFFFC
#define CTL_VALID				0x0001

//Entries of the table: the page is there, can be written, and the caches of the CPU are looked at. Bits 39 to 32 of its address are in bits 11 to 4.
#define PTE_FLAGS				0x7

//Commands. The last part is how many more words there are, less one.
#define MI_NOOP					0
#define MI_FLUSH_DW				(0x26 << 23 | 2)
#define MI_STORE				(1 << 14)
#define MI_INVALIDATE_TLB		(1 << 18)
#define MI_USE_GTT				(1 << 2)	//In the word of the address.
#define XY_COLOR_BLT			0x54300004	//Both write all 32 bits of a pixel.
#define XY_SRC_COPY_BLT			0x54F00006
#define BLT_FILL				0x03F00000	//32 bits per pixel, copies the color.
#define BLT_COPY				0x03CC0000	//The same, copies the source.

//The window in the table: 64 MB from 128 MB.
#define WINDOW_ADDRESS			0x08000000
#define WINDOW_PAGES			16384
#define OWN_PAGES				3			//The first ones of the window: the ring, the page of the engine, and the numbers that are written.
#define RING_BYTES				MEMORY_PAGE_SIZE

#define TIMEOUT_MS				200

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uintptr_t guRegisters;				//Physical.
static MUTEX gLock;
static byte gUsed[WINDOW_PAGES];			//Which pages of the window are taken.
static uint gNothing;						//What an entry of the window had before, which points to a page that is there for that.
static uint *gpRing;
static volatile uint *gpDone;
static uint guTail;
static uint guNumber;
static bool gbDead;							//The engine did not finish something: nothing more is given to it.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static volatile uint *Register(uint uOffset)
{
	return (volatile uint *)RegistersToPointer(guRegisters + uOffset);
}

uint Intel::Read(uint uOffset)
{
	return *Register(uOffset);
}

void Intel::Write(uint uOffset, uint uValue)
{
	*Register(uOffset) = uValue;
}

bool Intel::MapRegisters(uint uOffset, uint uBytes)
{
	for(uint uPage = uOffset & ~(MEMORY_PAGE_SIZE - 1); uPage < uOffset + uBytes; uPage += MEMORY_PAGE_SIZE)
	{
		if(!Paging_MapRegisters(guRegisters + uPage))
		{
			return false;
		}
	}
	return true;
}

//Waits until the bits of a register are as wanted.
static bool WaitFor(uint uRegister, uint uBits, uint uWanted)
{
	const uint uStart = GetTickCount();
	while((Read(uRegister) & uBits) != uWanted)
	{
		if(GetTickCount() - uStart > TIMEOUT_MS)
		{
			return false;
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void SetEntry(uint uPage, uint uValue)
{
	Write(GTT_OFFSET + (WINDOW_ADDRESS / MEMORY_PAGE_SIZE + uPage) * sizeof(uint), uValue);
}

void Intel::FlushTable(void)
{
	Write(GFX_FLSH_CNTL, 1);
	(void)Read(GFX_FLSH_CNTL);
}

static uint Entry(const void *pPage)
{
	const ui64 uPhysical = PointerToPhysical(pPage);
	return (uint)uPhysical | (uint)((uPhysical >> 32) & 0xFF) << 4 | PTE_FLAGS;
}

bool Intel::MapMemory(const void *pMemory, uint uBytes, uint *pAddress)
{
	const uint uPages = (uBytes + MEMORY_PAGE_SIZE - 1) / MEMORY_PAGE_SIZE;
	if(!uPages || uPages > WINDOW_PAGES || ((uintptr_t)pMemory & (MEMORY_PAGE_SIZE - 1)))
	{
		return false;
	}
	MutexGuard Guard(&gLock);
	uint uFree = 0;
	for(uint uPage = 0; uPage < WINDOW_PAGES; uPage++)
	{
		uFree = gUsed[uPage] ? 0 : uFree + 1;
		if(uFree < uPages)
		{
			continue;
		}
		const uint uFirst = uPage + 1 - uPages;
		for(uint uEntry = 0; uEntry < uPages; uEntry++)
		{
			gUsed[uFirst + uEntry] = 1;
			SetEntry(uFirst + uEntry, Entry((const byte *)pMemory + uEntry * MEMORY_PAGE_SIZE));
		}
		FlushTable();
		*pAddress = WINDOW_ADDRESS + uFirst * MEMORY_PAGE_SIZE;
		return true;
	}
	return false;
}

static void UnmapMemory(uint uAddress, uint uBytes)
{
	const uint uFirst = (uAddress - WINDOW_ADDRESS) / MEMORY_PAGE_SIZE;
	const uint uPages = (uBytes + MEMORY_PAGE_SIZE - 1) / MEMORY_PAGE_SIZE;
	if(uAddress < WINDOW_ADDRESS || uFirst + uPages > WINDOW_PAGES)
	{
		return;
	}
	MutexGuard Guard(&gLock);
	for(uint uEntry = 0; uEntry < uPages; uEntry++)
	{
		SetEntry(uFirst + uEntry, gNothing);
		gUsed[uFirst + uEntry] = 0;
	}
	FlushTable();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Gives one command to the engine, and waits until it is done. With gLock.
static bool Run(const uint *pCommand, uint uWords)
{
	if(gbDead)
	{
		return false;
	}
	//Before it, the engine forgets what it remembers of the table. After it, it writes the number.
	uint uBatch[4 + 8 + 4];
	uint uCount = 0;
	uBatch[uCount++] = MI_FLUSH_DW | MI_STORE | MI_INVALIDATE_TLB;
	uBatch[uCount++] = (WINDOW_ADDRESS + 2 * MEMORY_PAGE_SIZE + sizeof(ui64)) | MI_USE_GTT;
	uBatch[uCount++] = 0;
	uBatch[uCount++] = MI_NOOP;
	for(uint uWord = 0; uWord < uWords; uWord++)
	{
		uBatch[uCount++] = pCommand[uWord];
	}
	uBatch[uCount++] = MI_FLUSH_DW | MI_STORE;
	uBatch[uCount++] = (WINDOW_ADDRESS + 2 * MEMORY_PAGE_SIZE) | MI_USE_GTT;
	uBatch[uCount++] = ++guNumber;
	uBatch[uCount++] = MI_NOOP;

	//The ring is empty here. A batch does not go around its end.
	if(guTail + uCount * sizeof(uint) > RING_BYTES)
	{
		memset(gpRing + guTail / sizeof(uint), 0, RING_BYTES - guTail);
		guTail = 0;
	}
	memcpy(gpRing + guTail / sizeof(uint), uBatch, uCount * sizeof(uint));
	guTail = (guTail + uCount * sizeof(uint)) % RING_BYTES;
	__sync_synchronize();
	Write(BLT_TAIL, guTail);

	const uint uStart = GetTickCount();
	while(*gpDone != guNumber)
	{
		if(GetTickCount() - uStart > TIMEOUT_MS)
		{
			gbDead = true;
			Serial->Log("Intel graphics: the engine has stopped, head %08x, tail %08x", Read(BLT_HEAD), guTail);
			return false;
		}
		__asm__ __volatile__ ("pause");
	}
	return true;
}

static bool IsPicture(const GPUPICTURE *pPicture, uint uWidth, uint uHeight)
{
	return pPicture->uPitch && pPicture->uPitch <= GPU_MAX_PITCH && !(pPicture->uPitch & 3)
		&& pPicture->uLeft + uWidth <= GPU_MAX_COORDINATE && pPicture->uTop + uHeight <= GPU_MAX_COORDINATE;
}

static bool Fill(const GPUPICTURE *pTo, uint uWidth, uint uHeight, uint uColor)
{
	if(!IsPicture(pTo, uWidth, uHeight))
	{
		return false;
	}
	const uint uCommand[6] = { XY_COLOR_BLT, BLT_FILL | pTo->uPitch, pTo->uTop << 16 | pTo->uLeft,
		(pTo->uTop + uHeight) << 16 | (pTo->uLeft + uWidth), pTo->uAddress, uColor };
	MutexGuard Guard(&gLock);
	return Run(uCommand, 6);
}

bool Intel::Copy(const GPUPICTURE *pTo, const GPUPICTURE *pFrom, uint uWidth, uint uHeight)
{
	if(!IsPicture(pTo, uWidth, uHeight) || !IsPicture(pFrom, uWidth, uHeight))
	{
		return false;
	}
	const uint uCommand[8] = { XY_SRC_COPY_BLT, BLT_COPY | pTo->uPitch, pTo->uTop << 16 | pTo->uLeft,
		(pTo->uTop + uHeight) << 16 | (pTo->uLeft + uWidth), pTo->uAddress, pFrom->uTop << 16 | pFrom->uLeft, pFrom->uPitch, pFrom->uAddress };
	MutexGuard Guard(&gLock);
	return Run(uCommand, 8);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Gives the engine the ring. The firmware does not use it.
static bool StartRing(void)
{
	Write(BLT_MI_MODE, MASKED_ON(MI_MODE_STOP));
	if(!WaitFor(BLT_MI_MODE, MI_MODE_IDLE, MI_MODE_IDLE))
	{
		return false;
	}
	Write(BLT_CTL, 0);
	Write(BLT_HEAD, 0);
	Write(BLT_TAIL, 0);
	Write(BLT_HWS_PGA, WINDOW_ADDRESS + MEMORY_PAGE_SIZE);
	Write(BLT_START, WINDOW_ADDRESS);
	Write(BLT_HEAD, 0);
	Write(BLT_CTL, (RING_BYTES - MEMORY_PAGE_SIZE) | CTL_VALID);
	Write(BLT_MI_MODE, MASKED_OFF(MI_MODE_STOP));
	return Read(BLT_START) == WINDOW_ADDRESS && (Read(BLT_CTL) & CTL_VALID) && !(Read(BLT_HEAD) & HEAD_ADDRESS);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static const DRIVERNOTE gNote DRIVER_NOTE = { DRIVER_HEADER, "Intel graphics (Bay Trail)", DRIVERKIND_GRAPHICS, {
	{ DRIVERBUS_PCI, { 0x8086, 0x0F30 } },
	{ DRIVERBUS_PCI, { 0x8086, 0x0F31 } },
	{ DRIVERBUS_PCI, { 0x8086, 0x0F32 } },
	{ DRIVERBUS_PCI, { 0x8086, 0x0F33 } }
}};

bool StartDriver(DRIVERSTART *pStart)
{
	guRegisters = PCI::MemoryBase(pStart->pPci);
	if(!guRegisters)
	{
		return false;
	}
	PCI::Enable(pStart->pPci, PCI_COMMAND_MEMORY | PCI_COMMAND_BUSMASTER);
	const uint uFirstEntry = GTT_OFFSET + WINDOW_ADDRESS / MEMORY_PAGE_SIZE * sizeof(uint);
	if(!MapRegisters(BLT_HWS_PGA, 4) || !MapRegisters(BLT_TAIL, BLT_MI_MODE + 4 - BLT_TAIL) || !MapRegisters(GFX_FLSH_CNTL, 4) || !MapRegisters(FORCEWAKE, 8)
		|| !MapRegisters(uFirstEntry, WINDOW_PAGES * sizeof(uint)))
	{
		return false;
	}

	//It stays powered from here on.
	Write(FORCEWAKE, MASKED_ON(1));
	if(!WaitFor(FORCEWAKE_ACK, 1, 1))
	{
		Serial->Log("Intel graphics: the engines do not wake up");
		return false;
	}

	byte *pMemory = (byte *)malloc((OWN_PAGES + 1) * MEMORY_PAGE_SIZE);
	if(!pMemory)
	{
		return false;
	}
	byte *pPages = (byte *)(((uintptr_t)pMemory + MEMORY_PAGE_SIZE - 1) & ~(uintptr_t)(MEMORY_PAGE_SIZE - 1));
	memset(pPages, 0, OWN_PAGES * MEMORY_PAGE_SIZE);
	gpRing = (uint *)pPages;
	gpDone = (volatile uint *)(pPages + 2 * MEMORY_PAGE_SIZE);

	gNothing = Read(uFirstEntry);
	uint uAddress = 0;
	if(!MapMemory(pPages, OWN_PAGES * MEMORY_PAGE_SIZE, &uAddress) || !StartRing())
	{
		Serial->Log("Intel graphics: the copy engine does not start");
		return false;
	}

	pStart->pGraphics->sName = "Intel graphics (Bay Trail)";
	pStart->pGraphics->Map = MapMemory;
	pStart->pGraphics->Unmap = UnmapMemory;
	pStart->pGraphics->Fill = Fill;
	pStart->pGraphics->Copy = Copy;
	pStart->pGraphics->pDisplay = StartScreen(pStart->pPci);
	return true;
}
