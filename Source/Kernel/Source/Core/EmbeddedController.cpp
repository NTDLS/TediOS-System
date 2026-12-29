////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _EMBEDDEDCONTROLLER_CPP_
#define _EMBEDDEDCONTROLLER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The embedded controller, see EmbeddedController.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Uacpi.h"

#include "../../../Common/STDLib.H"
#include "../../../Common/sprintf.H"

#include "Acpi.h"
#include "EmbeddedController.h"
#include "Ports.h"
#include "Scheduler.h"

#include "../Drivers/SerialPort.h"
#include "../Drivers/Timer.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define EC_OUTPUT_FULL		0x01u	//Bits of the status: there is a byte to read.
#define EC_INPUT_FULL		0x02u	//It did not take the last one yet.
#define EC_QUERY_WAITING	0x20u	//It has a query for us.

#define EC_READ				0x80u	//Commands.
#define EC_WRITE			0x81u
#define EC_QUERY			0x84u

#define EC_TIME				100		//Milliseconds that it gets for each step.
#define EC_MAX_QUERIES		32		//In a row, in case it never stops.
#define EC_LOCK_TIME		500		//Milliseconds for the global lock.
#define EC_STORM			1000	//More events than this in a second can not be real.

static uacpi_namespace_node *gNode;
static ushort gData, gCommand;		//Ports.
static uint gGpe;
static bool gShared;				//The firmware talks to it too (_GLK): the global lock is needed.
static volatile uint gEvents;		//Since gEventsSince.
static uint gEventsSince;
static volatile bool gStorm;		//Too many of them: the GPE stays off, and it is only asked now and then.
static MUTEX gLock;					//Only one thread talks to it at a time.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Until the bits of the status are uWanted. False if the controller does not get there in time.
static bool WaitFor(uint uBits, uint uWanted)
{
	const uint uStart = GetTickCount();
	while((inportb(gCommand) & uBits) != uWanted)
	{
		if(GetTickCount() - uStart > EC_TIME)
		{
			return false;
		}
		__asm__ __volatile__ ("pause" : : : "memory");
	}
	return true;
}

static bool Send(ushort uPort, uint uValue)
{
	if(!WaitFor(EC_INPUT_FULL, 0))
	{
		return false;
	}
	outportb(uPort, (byte)uValue);
	return true;
}

static bool Receive(byte *pOut)
{
	if(!WaitFor(EC_OUTPUT_FULL, EC_OUTPUT_FULL))
	{
		return false;
	}
	*pOut = inportb(gData);
	return true;
}

//For as long as it exists, only we talk to the controller: other threads, and the firmware where that is needed.
class EcGuard {
public:
	EcGuard(void) : Guard(&gLock), uSequence(0)
	{
		this->bGlobal = gShared && uacpi_acquire_global_lock(EC_LOCK_TIME, &this->uSequence) == UACPI_STATUS_OK;
	}
	~EcGuard(void)
	{
		if(this->bGlobal)
		{
			(void)uacpi_release_global_lock(this->uSequence);
		}
	}

private:
	MutexGuard Guard;
	uacpi_u32 uSequence;
	bool bGlobal;
};

static bool ReadRegister(byte uRegister, byte *pOut)
{
	return Send(gCommand, EC_READ) && Send(gData, uRegister) && Receive(pOut);
}

static bool WriteRegister(byte uRegister, byte uValue)
{
	return Send(gCommand, EC_WRITE) && Send(gData, uRegister) && Send(gData, uValue) && WaitFor(EC_INPUT_FULL, 0);
}

//What the programs of ACPI read and write of the controller.
static uacpi_status Region(uacpi_region_op Operation, uacpi_handle pData)
{
	if(Operation == UACPI_REGION_OP_ATTACH || Operation == UACPI_REGION_OP_DETACH)
	{
		return UACPI_STATUS_OK;
	}
	if(Operation != UACPI_REGION_OP_READ && Operation != UACPI_REGION_OP_WRITE)
	{
		return UACPI_STATUS_UNIMPLEMENTED;
	}
	uacpi_region_rw_data *pAccess = (uacpi_region_rw_data *)pData;
	EcGuard Guard;
	uacpi_u64 uValue = (Operation == UACPI_REGION_OP_READ) ? 0 : pAccess->value;
	for(uint uByte = 0; uByte < pAccess->byte_width; uByte++)
	{
		const byte uRegister = (byte)(pAccess->address + uByte);
		byte uRead = 0;
		if(Operation == UACPI_REGION_OP_READ ? !ReadRegister(uRegister, &uRead) : !WriteRegister(uRegister, (byte)(uValue >> (uByte * 8))))
		{
			Serial->Log("ACPI: the embedded controller does not answer");
			return UACPI_STATUS_HARDWARE_TIMEOUT;
		}
		if(Operation == UACPI_REGION_OP_READ)
		{
			uValue |= (uacpi_u64)uRead << (uByte * 8);
		}
	}
	if(Operation == UACPI_REGION_OP_READ)
	{
		pAccess->value = uValue;
	}
	return UACPI_STATUS_OK;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Ec_Ports {
	uint uCount;
	ushort uPorts[2];
} ECPORTS;

//The first port of its resources is for the data, the second for commands.
static uacpi_iteration_decision TakePort(void *pArgument, uacpi_resource *pResource)
{
	ECPORTS *pPorts = (ECPORTS *)pArgument;
	if(pPorts->uCount < 2 && pResource->type == UACPI_RESOURCE_TYPE_IO)
	{
		pPorts->uPorts[pPorts->uCount++] = pResource->io.minimum;
	}
	else if(pPorts->uCount < 2 && pResource->type == UACPI_RESOURCE_TYPE_FIXED_IO)
	{
		pPorts->uPorts[pPorts->uCount++] = pResource->fixed_io.address;
	}
	return UACPI_ITERATION_DECISION_CONTINUE;
}

static uacpi_iteration_decision TakeController(void *pArgument, uacpi_namespace_node *pNode, uacpi_u32 uDepth)
{
	(void)pArgument;
	(void)uDepth;
	ECPORTS Ports;
	Ports.uCount = 0;
	uacpi_u64 uGpe = 0;
	(void)uacpi_for_each_device_resource(pNode, "_CRS", TakePort, &Ports);
	//_GPE can also be a package that names a block of GPEs, which only very special systems have.
	if(Ports.uCount < 2 || uacpi_eval_simple_integer(pNode, "_GPE", &uGpe) != UACPI_STATUS_OK)
	{
		return UACPI_ITERATION_DECISION_CONTINUE;
	}
	gNode = pNode;
	gData = Ports.uPorts[0];
	gCommand = Ports.uPorts[1];
	gGpe = (uint)uGpe;
	uacpi_u64 uGlobal = 0;
	gShared = uacpi_eval_simple_integer(pNode, "_GLK", &uGlobal) == UACPI_STATUS_OK && uGlobal != 0;
	return UACPI_ITERATION_DECISION_BREAK;
}

void EmbeddedController::Setup(void)
{
	(void)uacpi_find_devices("PNP0C09", TakeController, NULL);
	if(!gNode)
	{
		return;
	}
	const uacpi_status Status = uacpi_install_address_space_handler(gNode, UACPI_ADDRESS_SPACE_EMBEDDED_CONTROLLER, Region, NULL);
	if(Status != UACPI_STATUS_OK)
	{
		Serial->Log("ACPI: the embedded controller can not be used: %s", uacpi_status_to_string(Status));
		gNode = NULL;
		return;
	}
	Serial->Log("ACPI: embedded controller at ports 0x%X and 0x%X, GPE 0x%X", gData, gCommand, gGpe);
}

//In the interrupt: only wakes the ACPI thread, which turns the GPE on again.
static uacpi_interrupt_ret Event(uacpi_handle pContext, uacpi_namespace_node *pDevice, uacpi_u16 uIndex)
{
	(void)pContext;
	(void)pDevice;
	(void)uIndex;
	if(GetTickCount() - gEventsSince >= 1000)
	{
		gEventsSince = GetTickCount();
		gEvents = 0;
	}
	gStorm = gStorm || ++gEvents > EC_STORM; //A handled GPE stays off until uacpi_finish_handling_gpe().
	Acpi::WakeThread();
	return UACPI_INTERRUPT_HANDLED;
}

void EmbeddedController::Start(void)
{
	if(!gNode)
	{
		return;
	}
	if(uacpi_install_gpe_handler(NULL, (uacpi_u16)gGpe, UACPI_GPE_TRIGGERING_EDGE, Event, NULL) != UACPI_STATUS_OK
		|| uacpi_enable_gpe(NULL, (uacpi_u16)gGpe) != UACPI_STATUS_OK)
	{
		Serial->Log("ACPI: no events of the embedded controller, it is only asked now and then");
	}
}

void EmbeddedController::HandleQueries(void)
{
	for(uint uQuery = 0; gNode && uQuery < EC_MAX_QUERIES; uQuery++)
	{
		byte uNumber = 0;
		{
			EcGuard Guard;
			if(!(inportb(gCommand) & EC_QUERY_WAITING) || !Send(gCommand, EC_QUERY) || !Receive(&uNumber))
			{
				break;
			}
		}
		if(uNumber)
		{
			char sProgram[8];
			snprintf(sProgram, sizeof(sProgram), "_Q%02X", uNumber);
			(void)uacpi_execute_simple(gNode, sProgram); //Not every number has one.
		}
	}
	static bool bLogged;
	if(gStorm && !bLogged)
	{
		bLogged = true;
		Serial->Log("ACPI: GPE 0x%X comes too often, it stays off", gGpe);
	}
	if(gNode && !gStorm)
	{
		(void)uacpi_finish_handling_gpe(NULL, (uacpi_u16)gGpe);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
