# Time

`API/Time.h`.

```cpp
#include "Common/Application/API.h"
#include "Common/sprintf.H"

extern "C" int ApplicationMain(void)
{
	const uint uStart = GetTickCount();
	do {
		SystemTime Now;
		GetTime(&Now);
		printf("\r%02d:%02d:%02d", Now.Hour, Now.Minute, Now.Second);
	} while(Sleep(1000));							//False after Ctrl+C.
	printf("\nThat was %u seconds.", (GetTickCount() - uStart) / 1000);
	return 0;
}
```

| Function | What it does |
|---|---|
| `void GetTime(SystemTime *pOut)` | A `SystemTime`: `Hour` (0 to 23), `Minute`, `Second` |
| `void GetDate(SystemDate *pOut)` | A `SystemDate`: `Year`, `Month` (1 to 12), `Date` (1 to 31), `Day` (0 is Sunday) |
| `void GetUtcTime(SYSFILETIME *pOut)` | Now, in UTC like the times of files. [Preferences](Preferences.md) converts to and from the clock of the user |
| `uint GetTickCount()` | Milliseconds since the PC started. Starts again at 0 after 49 days: only use the difference of two |
| `ui64 GetTickCount64()` | The same, without starting again at 0 |
| `bool Sleep(uint uMilliseconds)` | Waits without using the CPU. `false` if Ctrl+C ended it early |
| `void PrintTime()`<br>`void PrintDate()` | Prints them, like the shell does. They are as the user wants to see them, see [Preferences](Preferences.md) |
| `int DayNumber(int iYear, int iMonth, int iDay)` | The days since 1970-01-01, for the days between two dates |
| `void DateOfDay(uint uDays, SystemDate *pOut)` | The other way, with the day of the week |

`GetTime()` and `GetDate()` give the clock of the PC, which is local time. The times of files are in UTC. It can not be set. They, and the times that files get, are at most a quarter of a second behind that clock: reading it is slow, so the kernel keeps a reading that long. How far it is from UTC is in the [Preferences](Preferences.md). `WAIT_FOREVER` is for timeouts, not for `Sleep()`.

In an application with forms, a [Timer](../Controls/Timer.md) does something every so often.
