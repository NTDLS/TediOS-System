////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _ACPISYSTEM_CPP_
#define _ACPISYSTEM_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The thread that starts uACPI after the system has started, so that the start takes no longer, and then takes its events:
        the power button, the embedded controller, the battery, the lid and the brightness keys. See Acpi.h.

    With the file System\NoAcpi.txt none of this happens, for a PC that does not get along with it.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Uacpi.h"

#include "../../../Common/STDLib.H"

#include "Acpi.h"
#include "Battery.h"
#include "EmbeddedController.h"
#include "Power.h"
#include "Scheduler.h"

#include "../Desktop/Desktops.h"
#include "../Drivers/Backlight.h"
#include "../Drivers/PCI.h"
#include "../Drivers/SerialPort.h"
#include "../Drivers/Timer.H"
#include "../FileSystems/FileManager.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ACPI_STACK_SIZE		32768
#define OFF_FILE			"System\\NoAcpi.txt"
#define START_DELAY			1500	//Milliseconds: the start of the system comes first.
#define LOOK_TIME			500		//Between two looks at the controller, in case an event got lost.
#define REFRESH_TIME		10000	//Of the battery, without a notification.

#define APPLE_VENDOR		0x106B	//Of PCI.
#define PCI_SUBSYSTEM		0x2C	//The maker of the PC in the lower half.

#define NOTIFY_STATUS		0x80	//A battery, the adapter or the lid changed. For a power button: pressed.
#define NOTIFY_INFORMATION	0x81
#define NOTIFY_BRIGHTER		0x86
#define NOTIFY_DIMMER		0x87

static WAITQUEUE gQueue;
static volatile bool gRefresh;
static volatile uint gBrighter;		//Presses that were not done yet.
static volatile uint gDimmer;
static volatile bool gRunning;		//uACPI is up.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Tells the applications with forms when anything of Acpi::GetPowerInfo() is not what it was.
static void TellChanges(void)
{
	static SYSPOWERINFO Told;
	SYSPOWERINFO Now;
	(void)Acpi::GetPowerInfo(&Now);
	if(Now.uFlags != Told.uFlags || Now.uPercent != Told.uPercent || Now.uMinutes != Told.uMinutes || Now.uBrightness != Told.uBrightness)
	{
		Told = Now;
		Desktops::PowerChanged();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Acpi::WakeThread(void)
{
	Scheduler::WakeAll(&gQueue);
}

//In the thread for the work of uACPI: only notes it.
static uacpi_status Notify(uacpi_handle pContext, uacpi_namespace_node *pNode, uacpi_u64 uValue)
{
	(void)pContext;
	static const char *const PowerButton[] = { "PNP0C0C", NULL };
	if(uValue == NOTIFY_BRIGHTER)
	{
		(void)AtomicAdd(&gBrighter, 1);
	}
	else if(uValue == NOTIFY_DIMMER)
	{
		(void)AtomicAdd(&gDimmer, 1);
	}
	else if(uValue == NOTIFY_STATUS && uacpi_device_matches_pnp_id(pNode, PowerButton))
	{
		Serial->Log("The power button was pressed");
		Power::ShutDown(false);
	}
	else if(uValue == NOTIFY_STATUS || uValue == NOTIFY_INFORMATION)
	{
		gRefresh = true;
	}
	Acpi::WakeThread();
	return UACPI_STATUS_OK;
}

//In the interrupt.
static uacpi_interrupt_ret PowerButtonPressed(uacpi_handle pContext)
{
	(void)pContext;
	Power::ShutDown(false);
	return UACPI_INTERRUPT_HANDLED;
}

static bool Check(const char *sStep, uacpi_status Status)
{
	if(Status != UACPI_STATUS_OK)
	{
		Serial->Log("ACPI: %s failed: %s", sStep, uacpi_status_to_string(Status));
	}
	return Status == UACPI_STATUS_OK;
}

//A Mac has its maker in the host bridge or the bridge to the old devices.
static bool IsApple(void)
{
	PCIDEVICE Device;
	memset(&Device, 0, sizeof(Device));
	if((PCI::Read(&Device, PCI_SUBSYSTEM) & 0xFFFF) == APPLE_VENDOR)
	{
		return true;
	}
	Device.uDevice = 0x1F;
	return (PCI::Read(&Device, PCI_SUBSYSTEM) & 0xFFFF) == APPLE_VENDOR;
}

//The programs of a Mac ask whether macOS runs them, and can do other things for anything else. So they are told Darwin, and no Windows,
//	as Linux does.
static void TellInterfaces(void)
{
	if(!IsApple())
	{
		return;
	}
	(void)Check("turning off Windows", uacpi_bulk_configure_interfaces(UACPI_INTERFACE_ACTION_DISABLE, UACPI_INTERFACE_KIND_VENDOR));
	(void)Check("telling Darwin", uacpi_install_interface("Darwin", UACPI_INTERFACE_KIND_VENDOR));
	Serial->Log("ACPI: a Mac, its programs are told Darwin");
}

//The main set up program of the firmware, \_SB._INI, hangs a MacBook Pro a few seconds after it ran: all CPUs stop. Without it, the Mac
//	runs, and so it is taken out before the devices are started. What in it does that is not known.
static void RemoveSetup(void)
{
	uacpi_namespace_node *pMethod = NULL;
	if(!IsApple() || uacpi_namespace_node_find(uacpi_namespace_get_predefined(UACPI_PREDEFINED_NAMESPACE_SB), "_INI", &pMethod) != UACPI_STATUS_OK
		|| !Check("locking the names", uacpi_namespace_write_lock()))
	{
		return;
	}
	(void)Check("removing \\_SB._INI", uacpi_namespace_node_uninstall(pMethod));
	(void)uacpi_namespace_write_unlock();
	Serial->Log("ACPI: a Mac, \\_SB._INI is not run");
}

//Loads the programs of the tables and takes over the events.
static bool Start(void)
{
	if(!Acpi::RsdpAddress() || !Acpi::StartWorkThread() || !Check("starting", uacpi_initialize(0)))
	{
		return false;
	}
	TellInterfaces(); //Before any program runs.
	if(!Check("loading the programs", uacpi_namespace_load()))
	{
		return false;
	}
	RemoveSetup();
	EmbeddedController::Setup();
	if(!Check("starting the devices", uacpi_namespace_initialize()))
	{
		return false;
	}
	(void)Check("notifications", uacpi_install_notify_handler(uacpi_namespace_root(), Notify, NULL));
	//The bit can be set from the press that turned the system on.
	(void)uacpi_clear_fixed_event(UACPI_FIXED_EVENT_POWER_BUTTON);
	const uacpi_status Button = uacpi_install_fixed_event_handler(UACPI_FIXED_EVENT_POWER_BUTTON, PowerButtonPressed, NULL);
	Serial->Log("ACPI: %s power button", (Button == UACPI_STATUS_OK) ? "a fixed" : "no fixed");
	EmbeddedController::Start();
	(void)Check("events", uacpi_finalize_gpe_initialization());
	Battery::Setup();
	return true;
}

static void AcpiThread(void *pArgument)
{
	(void)pArgument;
	(void)Scheduler::Sleep(START_DELAY, false);

	SYSFILEINFO Info;
	bool bOff;
	{
		MutexGuard Guard(&gStorageLock);
		bOff = Files->GetFileInfo(OFF_FILE, &Info);
	}
	if(bOff)
	{
		Serial->Log("ACPI: turned off by " OFF_FILE);
	}
	else{
		const uint uStarted = GetTickCount();
		gRunning = Start();
		Serial->Log("ACPI: %s after %u ms", gRunning ? "ready" : "not used", GetTickCount() - uStarted);
	}
	Backlight::Setup();

	uint uRefreshed = GetTickCount();
	bool bLidClosed = false;
	uint uSeen = gQueue.uGeneration;
	for(;;)
	{
		(void)Scheduler::Wait(&gQueue, uSeen, LOOK_TIME, false);
		uSeen = gQueue.uGeneration;
		if(!gRunning)
		{
			TellChanges(); //The brightness, which also works without uACPI.
			continue;
		}
		EmbeddedController::HandleQueries();
		for(uint uPresses = AtomicExchange(&gBrighter, 0); uPresses > 0; uPresses--)
		{
			Backlight::Step(true);
		}
		for(uint uPresses = AtomicExchange(&gDimmer, 0); uPresses > 0; uPresses--)
		{
			Backlight::Step(false);
		}
		if(gRefresh || GetTickCount() - uRefreshed >= REFRESH_TIME)
		{
			gRefresh = false;
			uRefreshed = GetTickCount();
			Battery::Refresh();
			if(Battery::LidClosed() != bLidClosed)
			{
				bLidClosed = Battery::LidClosed();
				Serial->Log("ACPI: the lid is %s", bLidClosed ? "shut" : "open");
				Backlight::Blank(bLidClosed);
			}
		}
		TellChanges();
	}
}

bool Acpi::StartSystem(void)
{
	return Scheduler::CreateThread("ACPI", AcpiThread, NULL, ACPI_STACK_SIZE) != NULL;
}

bool Acpi::GetPowerInfo(SYSPOWERINFO *pOut)
{
	Battery::Get(pOut);
	if(Backlight::Get(&pOut->uBrightness))
	{
		pOut->uFlags |= POWER_BRIGHTNESS;
	}
	return true;
}

//The reset register of the tables, which can be more than a port. Only returns when that does not work.
void Acpi::RestartByPrograms(void)
{
	if(gRunning && Check("restarting", uacpi_reboot()))
	{
		Delay(100);
	}
}

//The state S5 of ACPI, through its programs. Only returns when that does not work.
void Acpi::PowerOffByPrograms(void)
{
	if(!gRunning || !Check("preparing to turn off", uacpi_prepare_for_sleep_state(UACPI_SLEEP_STATE_S5)))
	{
		return;
	}
	const uint uFlags = Irq_Save();
	(void)uacpi_enter_sleep_state(UACPI_SLEEP_STATE_S5);
	Delay(1000);
	Irq_Restore(uFlags);
	Serial->Log("ACPI: still on after turning off through its programs");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
