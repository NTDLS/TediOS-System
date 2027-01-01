////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _ACPI_H_
#define _ACPI_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What the BIOS tells about the system in its ACPI tables, and the two things that the kernel uses of ACPI: turning the
        system off, and the power button.

    Most of ACPI needs an interpreter for the programs in those tables (AML). uACPI (Common/Uacpi) is that, and starts after
        the system has. Until then, and if it can not start, turning off uses one value of the tables that is easy to find,
        and the power button only works when it is a "fixed" one, a bit in a register.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Types.H"
#include "Startup.h"
#include "../../../Common/SysCall.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

namespace Acpi {
	void PressBrightness(bool bUp);						//A brightness key that does not come through ACPI. Also from interrupt handlers.
	bool Initialize(BootStatusMsg bootStatusMsg);			//Finds the tables. Before paging, which does not map them.
	const byte *FindTable(const char *sSignature); //Like "APIC". NULL if there is none. Only before paging.

	bool StartPowerButton(void);	//False if the system has none that we can use.
	bool PowerButtonPressed(void);	//Since the last time.

	//uACPI, the interpreter for the programs, see AcpiSystem.cpp and AcpiHost.cpp. It runs in threads, after the start.
	ui64 RsdpAddress(void);			//The physical address of the first table, 0 if there is none.
	bool StartSystem(void);			//Creates the thread that does it. After the scheduler and the file system.
	bool StartWorkThread(void);		//For the work that uACPI puts off.
	void WakeThread(void);			//Also from interrupts.
	bool GetPowerInfo(SYSPOWERINFO *pOut);	//Battery, lid and brightness. Before they are known, without any flag.
	void PowerOffByPrograms(void);	//Part of PowerOff(). Returns when that does not work.
	void RestartByPrograms(void);	//Part of Restart(), the same.

	void PowerOff(void);			//Only returns when it is not possible.
	void Restart(void);				//The same.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
