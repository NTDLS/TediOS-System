# PowerStatus

`API/PowerStatus.h`. The battery, the mains adapter and the lid of a laptop, and the brightness of its screen. The system learns them a
moment after it has started, see [ACPI](../Kernel/ACPI.md). A form is told of each change with [`OnPowerChanged()`](../Forms/Form.md).

```cpp
#include "Common/Application/API.h"
#include "Common/STDLib.H"

extern "C" int ApplicationMain(void)
{
	SYSPOWERINFO Info;
	if(PowerStatus::GetInfo(&Info) && (Info.uFlags & POWER_BATTERY))
	{
		printf("Battery: %u%%\n", Info.uPercent);
	}
	return 0;
}
```

## Functions

| Function | What it does |
|---|---|
| `bool GetInfo(SYSPOWERINFO *pOut)` | Fills `pOut` |
| `bool SetBrightness(uint uPercent)` | Sets the brightness, between `POWER_DIMMEST` (5) and 100. False if it can not be set |

## SYSPOWERINFO

In `Common/SysCall.H`.

| Member | What it is |
|---|---|
| `unsigned int uFlags` | The `POWER_*` flags below |
| `unsigned int uPercent` | How full the batteries are, together |
| `unsigned int uMinutes` | Until empty, or until full while charging. 0 if it is not known |
| `unsigned int uBrightness` | 5 to 100, with `POWER_BRIGHTNESS` |

| Flag | Meaning |
|---|---|
| `POWER_BATTERY` | There is a battery |
| `POWER_MAINS` | It runs on mains power |
| `POWER_CHARGING` | A battery is being charged |
| `POWER_LID` | There is a lid |
| `POWER_LID_CLOSED` | It is shut |
| `POWER_BRIGHTNESS` | The brightness can be set |
