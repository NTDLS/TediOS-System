////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _ACPIHOST_CPP_
#define _ACPIHOST_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What uACPI needs from a system: memory, ports, PCI registers, time, locks, the interrupt of ACPI and a thread for the work
        that it puts off. The functions are described in "uacpi/kernel_api.h".
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Uacpi.h"

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"

#include "Acpi.h"
#include "IRQ.H"
#include "MemoryManager.h"
#include "Paging.H"
#include "Ports.h"
#include "Scheduler.h"

#include "../Drivers/PCI.h"
#include "../Drivers/SerialPort.h"
#include "../Drivers/Timer.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define WORK_STACK_SIZE		32768

typedef struct _tag_Acpi_Semaphore {
	SPINLOCK Lock;
	volatile uint uUnits;
	WAITQUEUE Queue;
} ACPISEMAPHORE;

typedef struct _tag_Acpi_Work {
	uacpi_work_handler Handler;
	uacpi_handle pContext;
	struct _tag_Acpi_Work *pNext;
} ACPIWORK;

static MUTEX gMapLock;

static SPINLOCK gWorkLock;
static ACPIWORK *gFirstWork;
static ACPIWORK *gLastWork;
static volatile bool gWorking;			//The thread is in a handler.
static WAITQUEUE gWorkQueue;
static WAITQUEUE gIdleQueue;			//Woken when there is no more work.

static uacpi_interrupt_handler gHandler;	//Of the interrupt of ACPI, there is only one.
static uacpi_handle gHandlerContext;
static uint gIrq;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//uACPI's C files call it, the one of the kernel is another function (STDLib.H).
extern "C" int memcmp(const void *pFirst, const void *pSecond, size_t uBytes)
{
	const byte *pA = (const byte *)pFirst, *pB = (const byte *)pSecond;
	for(size_t uByte = 0; uByte < uBytes; uByte++)
	{
		if(pA[uByte] != pB[uByte])
		{
			return pA[uByte] - pB[uByte];
		}
	}
	return 0;
}

uacpi_status uacpi_kernel_get_rsdp(uacpi_phys_addr *pOut)
{
	*pOut = Acpi::RsdpAddress();
	return *pOut ? UACPI_STATUS_OK : UACPI_STATUS_NOT_FOUND;
}

//Memory is at its own address already. The rest, like the registers of a device, gets mapped, page by page, and stays.
void *uacpi_kernel_map(uacpi_phys_addr uAddress, uacpi_size uBytes)
{
	const uintptr_t uFirst = uAddress & ~(uintptr_t)(MEMORY_PAGE_SIZE - 1);
	if(!uFirst || !uBytes || uAddress + uBytes < uAddress)
	{
		return UACPI_MAP_FAILED;
	}
	MutexGuard Guard(&gMapLock);
	for(uintptr_t uPage = uFirst; uPage < uAddress + uBytes; uPage += MEMORY_PAGE_SIZE)
	{
		if(!Mem->IsMemory(uPage) && !Paging_MapRegisters(uPage))
		{
			return UACPI_MAP_FAILED;
		}
	}
	return Mem->IsMemory(uFirst) ? PhysicalToPointer(uAddress) : RegistersToPointer(uAddress);
}

void uacpi_kernel_unmap(void *pAddress, uacpi_size uBytes)
{
	(void)pAddress;
	(void)uBytes;
}

void *uacpi_kernel_alloc(uacpi_size uBytes)
{
	return Mem->Alloc(uBytes);
}

void uacpi_kernel_free(void *pMemory)
{
	if(pMemory)
	{
		Mem->Free(pMemory);
	}
}

void uacpi_kernel_log(uacpi_log_level uLevel, const uacpi_char *sText)
{
	(void)uLevel;
	uint uLength = strlen(sText);
	while(uLength && (sText[uLength - 1] == '\n' || sText[uLength - 1] == '\r'))
	{
		uLength--;
	}
	Serial->Log("ACPI: %.*s", (int)uLength, sText);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//PCI. A handle is a PCIDEVICE with only the address.

uacpi_status uacpi_kernel_pci_device_open(uacpi_pci_address Address, uacpi_handle *pOut)
{
	if(Address.segment)
	{
		return UACPI_STATUS_NOT_FOUND; //Configuration mechanism 1 only has the first segment.
	}
	PCIDEVICE *pDevice = (PCIDEVICE *)Mem->Alloc(sizeof(PCIDEVICE));
	if(!pDevice)
	{
		return UACPI_STATUS_OUT_OF_MEMORY;
	}
	memset(pDevice, 0, sizeof(PCIDEVICE));
	pDevice->uBus = Address.bus;
	pDevice->uDevice = Address.device;
	pDevice->uFunction = Address.function;
	*pOut = pDevice;
	return UACPI_STATUS_OK;
}

void uacpi_kernel_pci_device_close(uacpi_handle pDevice)
{
	Mem->Free(pDevice);
}

//The configuration space that we can reach has 256 bytes, the rest reads as if nothing is there.
static uint ReadPci(uacpi_handle pDevice, uacpi_size uOffset)
{
	return (uOffset < 256) ? PCI::Read((const PCIDEVICE *)pDevice, (byte)(uOffset & ~3u)) >> ((uOffset & 3) * 8) : 0xFFFFFFFFu;
}

static uacpi_status WritePci(uacpi_handle pDevice, uacpi_size uOffset, uint uValue, uint uBytes)
{
	if(uOffset < 256)
	{
		PCI::WritePart((const PCIDEVICE *)pDevice, (byte)uOffset, uValue, uBytes);
	}
	return UACPI_STATUS_OK;
}

uacpi_status uacpi_kernel_pci_read8(uacpi_handle pDevice, uacpi_size uOffset, uacpi_u8 *pOut)
{
	*pOut = (uacpi_u8)ReadPci(pDevice, uOffset);
	return UACPI_STATUS_OK;
}

uacpi_status uacpi_kernel_pci_read16(uacpi_handle pDevice, uacpi_size uOffset, uacpi_u16 *pOut)
{
	*pOut = (uacpi_u16)ReadPci(pDevice, uOffset);
	return UACPI_STATUS_OK;
}

uacpi_status uacpi_kernel_pci_read32(uacpi_handle pDevice, uacpi_size uOffset, uacpi_u32 *pOut)
{
	*pOut = ReadPci(pDevice, uOffset);
	return UACPI_STATUS_OK;
}

uacpi_status uacpi_kernel_pci_write8(uacpi_handle pDevice, uacpi_size uOffset, uacpi_u8 uValue)
{
	return WritePci(pDevice, uOffset, uValue, 1);
}

uacpi_status uacpi_kernel_pci_write16(uacpi_handle pDevice, uacpi_size uOffset, uacpi_u16 uValue)
{
	return WritePci(pDevice, uOffset, uValue, 2);
}

uacpi_status uacpi_kernel_pci_write32(uacpi_handle pDevice, uacpi_size uOffset, uacpi_u32 uValue)
{
	return WritePci(pDevice, uOffset, uValue, 4);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Ports. A handle is the first port of the range.

uacpi_status uacpi_kernel_io_map(uacpi_io_addr uBase, uacpi_size uBytes, uacpi_handle *pOut)
{
	if(uBase + uBytes > 0x10000)
	{
		return UACPI_STATUS_INVALID_ARGUMENT;
	}
	*pOut = (uacpi_handle)(uintptr_t)uBase;
	return UACPI_STATUS_OK;
}

void uacpi_kernel_io_unmap(uacpi_handle pHandle)
{
	(void)pHandle;
}

//The port of a handle from uacpi_kernel_io_map().
static ushort PortOf(uacpi_handle pHandle, uacpi_size uOffset)
{
	return (ushort)((uintptr_t)pHandle + uOffset);
}

uacpi_status uacpi_kernel_io_read8(uacpi_handle pHandle, uacpi_size uOffset, uacpi_u8 *pOut)
{
	*pOut = inportb(PortOf(pHandle, uOffset));
	return UACPI_STATUS_OK;
}

uacpi_status uacpi_kernel_io_read16(uacpi_handle pHandle, uacpi_size uOffset, uacpi_u16 *pOut)
{
	*pOut = inportw(PortOf(pHandle, uOffset));
	return UACPI_STATUS_OK;
}

uacpi_status uacpi_kernel_io_read32(uacpi_handle pHandle, uacpi_size uOffset, uacpi_u32 *pOut)
{
	*pOut = inportl(PortOf(pHandle, uOffset));
	return UACPI_STATUS_OK;
}

uacpi_status uacpi_kernel_io_write8(uacpi_handle pHandle, uacpi_size uOffset, uacpi_u8 uValue)
{
	outportb(PortOf(pHandle, uOffset), uValue);
	return UACPI_STATUS_OK;
}

uacpi_status uacpi_kernel_io_write16(uacpi_handle pHandle, uacpi_size uOffset, uacpi_u16 uValue)
{
	outportw(PortOf(pHandle, uOffset), uValue);
	return UACPI_STATUS_OK;
}

uacpi_status uacpi_kernel_io_write32(uacpi_handle pHandle, uacpi_size uOffset, uacpi_u32 uValue)
{
	outportl(PortOf(pHandle, uOffset), uValue);
	return UACPI_STATUS_OK;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Time.

uacpi_u64 uacpi_kernel_get_nanoseconds_since_boot(void)
{
	return GetMicroseconds() * 1000;
}

void uacpi_kernel_stall(uacpi_u8 uMicroseconds)
{
	const ui64 uStart = GetMicroseconds();
	while(GetMicroseconds() - uStart <= uMicroseconds)
	{
		__asm__ __volatile__ ("pause" : : : "memory");
	}
}

void uacpi_kernel_sleep(uacpi_u64 uMilliseconds)
{
	(void)Scheduler::Sleep((uint)uMilliseconds, false);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Locks.

uacpi_handle uacpi_kernel_create_semaphore(uacpi_u32 uUnits)
{
	ACPISEMAPHORE *pSemaphore = (ACPISEMAPHORE *)Mem->Alloc(sizeof(ACPISEMAPHORE));
	if(pSemaphore)
	{
		memset(pSemaphore, 0, sizeof(ACPISEMAPHORE));
		pSemaphore->uUnits = uUnits;
	}
	return pSemaphore;
}

void uacpi_kernel_free_semaphore(uacpi_handle pHandle)
{
	Mem->Free(pHandle);
}

uacpi_status uacpi_kernel_wait_for_semaphore(uacpi_handle pHandle, uacpi_u16 uTimeout)
{
	ACPISEMAPHORE *pSemaphore = (ACPISEMAPHORE *)pHandle;
	const uint uStart = GetTickCount();
	for(;;)
	{
		const uint uSeen = pSemaphore->Queue.uGeneration;
		const uint uFlags = Irq_Save();
		Spin_Acquire(&pSemaphore->Lock);
		const bool bTaken = pSemaphore->uUnits > 0;
		if(bTaken)
		{
			pSemaphore->uUnits--;
		}
		Spin_Release(&pSemaphore->Lock);
		Irq_Restore(uFlags);
		if(bTaken)
		{
			return UACPI_STATUS_OK;
		}

		const uint uPassed = GetTickCount() - uStart;
		if(uTimeout != 0xFFFF && uPassed >= uTimeout)
		{
			return UACPI_STATUS_TIMEOUT;
		}
		(void)Scheduler::Wait(&pSemaphore->Queue, uSeen, (uTimeout == 0xFFFF) ? WAIT_FOREVER : uTimeout - uPassed, false);
	}
}

void uacpi_kernel_signal_semaphore(uacpi_handle pHandle)
{
	ACPISEMAPHORE *pSemaphore = (ACPISEMAPHORE *)pHandle;
	const uint uFlags = Irq_Save();
	Spin_Acquire(&pSemaphore->Lock);
	pSemaphore->uUnits++;
	Spin_Release(&pSemaphore->Lock);
	Irq_Restore(uFlags);
	Scheduler::WakeAll(&pSemaphore->Queue);
}

uacpi_handle uacpi_kernel_create_spinlock(void)
{
	SPINLOCK *pLock = (SPINLOCK *)Mem->Alloc(sizeof(SPINLOCK));
	if(pLock)
	{
		pLock->uLocked = 0;
	}
	return pLock;
}

void uacpi_kernel_free_spinlock(uacpi_handle pLock)
{
	Mem->Free(pLock);
}

uacpi_cpu_flags uacpi_kernel_lock_spinlock(uacpi_handle pLock)
{
	const uint uFlags = Irq_Save();
	Spin_Acquire((SPINLOCK *)pLock);
	return uFlags;
}

void uacpi_kernel_unlock_spinlock(uacpi_handle pLock, uacpi_cpu_flags uFlags)
{
	Spin_Release((SPINLOCK *)pLock);
	Irq_Restore((uint)uFlags);
}

uacpi_thread_id uacpi_kernel_get_thread_id(void)
{
	return (uacpi_thread_id)Scheduler::Current();
}

uacpi_interrupt_state uacpi_kernel_disable_interrupts(void)
{
	return Irq_Save();
}

void uacpi_kernel_restore_interrupts(uacpi_interrupt_state uState)
{
	Irq_Restore((uint)uState);
}

uacpi_status uacpi_kernel_handle_firmware_request(uacpi_firmware_request *pRequest)
{
	Serial->Log("ACPI: the firmware asks for %s", (pRequest->type == UACPI_FIRMWARE_REQUEST_TYPE_FATAL) ? "a stop" : "a debugger");
	return UACPI_STATUS_OK;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The interrupt. It is level triggered and can be shared, like that of a PCI device.

static bool AcpiInterrupt(void)
{
	return gHandler && gHandler(gHandlerContext) == UACPI_INTERRUPT_HANDLED;
}

uacpi_status uacpi_kernel_install_interrupt_handler(uacpi_u32 uIrq, uacpi_interrupt_handler Handler, uacpi_handle pContext, uacpi_handle *pOut)
{
	if(gHandler)
	{
		return UACPI_STATUS_ALREADY_EXISTS;
	}
	gHandlerContext = pContext;
	gHandler = Handler;
	gIrq = uIrq;
	if(!IRQ_InstallPci(NULL, (int)uIrq, "ACPI", AcpiInterrupt))
	{
		gHandler = NULL;
		Serial->Log("ACPI: IRQ %u is taken", uIrq);
		return UACPI_STATUS_INTERNAL_ERROR;
	}
	*pOut = (uacpi_handle)(uintptr_t)uIrq;
	return UACPI_STATUS_OK;
}

uacpi_status uacpi_kernel_uninstall_interrupt_handler(uacpi_interrupt_handler Handler, uacpi_handle pIrqHandle)
{
	(void)Handler;
	(void)pIrqHandle;
	gHandler = NULL; //The line stays ours, and nothing is done for it.
	return UACPI_STATUS_OK;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The work that uACPI puts off, one thread does it. On the first CPU: some firmware only expects its programs there.

static void WorkThread(void *pArgument)
{
	(void)pArgument;
	Scheduler::PinToFirstCpu();
	for(;;)
	{
		const uint uSeen = gWorkQueue.uGeneration;
		const uint uFlags = Irq_Save();
		Spin_Acquire(&gWorkLock);
		ACPIWORK *pWork = gFirstWork;
		//The item can be scheduled again or freed by its handler, so everything is taken out of it first.
		uacpi_work_handler Handler = NULL;
		uacpi_handle pContext = NULL;
		if(pWork)
		{
			gFirstWork = pWork->pNext;
			gLastWork = gFirstWork ? gLastWork : NULL;
			Handler = pWork->Handler;
			pContext = pWork->pContext;
			gWorking = true;
		}
		Spin_Release(&gWorkLock);
		Irq_Restore(uFlags);

		if(Handler)
		{
			Handler(pContext);
			gWorking = false;
			if(!gFirstWork)
			{
				Scheduler::WakeAll(&gIdleQueue);
			}
		}
		else{
			(void)Scheduler::Wait(&gWorkQueue, uSeen, WAIT_FOREVER, false);
		}
	}
}

bool Acpi::StartWorkThread(void)
{
	return Scheduler::CreateThread("ACPI work", WorkThread, NULL, WORK_STACK_SIZE) != NULL;
}

uacpi_handle uacpi_kernel_create_work_item(void)
{
	return Mem->Alloc(sizeof(ACPIWORK));
}

void uacpi_kernel_free_work_item(uacpi_handle pWork)
{
	Mem->Free(pWork);
}

void uacpi_kernel_schedule_work(uacpi_work_type uType, uacpi_handle pItem, uacpi_work_handler Handler, uacpi_handle pContext)
{
	(void)uType;
	ACPIWORK *pWork = (ACPIWORK *)pItem;
	pWork->Handler = Handler;
	pWork->pContext = pContext;
	pWork->pNext = NULL;
	const uint uFlags = Irq_Save();
	Spin_Acquire(&gWorkLock);
	if(gLastWork)
	{
		gLastWork->pNext = pWork;
	}
	else{
		gFirstWork = pWork;
	}
	gLastWork = pWork;
	Spin_Release(&gWorkLock);
	Irq_Restore(uFlags);
	Scheduler::WakeAll(&gWorkQueue);
}

uacpi_status uacpi_kernel_wait_for_work_completion(void)
{
	if(gHandler)
	{
		IRQ_WaitForHandler((int)gIrq);
	}
	for(;;)
	{
		const uint uSeen = gIdleQueue.uGeneration;
		if(!gFirstWork && !gWorking)
		{
			return UACPI_STATUS_OK;
		}
		(void)Scheduler::Wait(&gIdleQueue, uSeen, 10, false);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
