# ACPI

ACPI is how the firmware of a PC describes it: tables, and programs in them (AML). On a laptop, only those programs know the battery,
the mains adapter, the lid and the keys for the brightness, so TightOS runs them with [uACPI](https://github.com/uACPI/uACPI)
(`Source\Common\Uacpi`). What applications get out of it is [PowerStatus](../API/PowerStatus.md).

## The parts

| File in `Source\Kernel\Source` | What it does |
|---|---|
| `Core/Acpi` | Reads the tables before anything else, for the [other CPUs](Scheduler-Design.md), turning off and the power button. These need no programs |
| `Core/AcpiSystem.cpp` | The thread that starts uACPI after the system has started, and then takes its events |
| `Core/AcpiHost.cpp` | What uACPI asks of a kernel: memory, ports, PCI, locks, time, its interrupt and a thread for its work |
| `Core/Uacpi.h` | The headers of uACPI, for the C++ files of the kernel |
| `Core/EmbeddedController` | The chip of a laptop that the programs talk to, and that reports most events |
| `Core/Battery` | Batteries, mains adapter and lid |
| `Drivers/Backlight` | The brightness of the screen |

The thread waits 1.5 seconds, so that the start takes no longer. A battery is read again when the firmware says that it changed, and every
10 seconds.

## Macs

The programs of a Mac ask whether macOS runs them (`_OSI("Darwin")`). On a PC whose host bridge or bridge to the old devices is from Apple (`106B`), they are told
`Darwin` and no version of Windows, as Linux does.

## Controllers that are switched off

The programs that set up the devices can switch off controllers of the chipset: `\_SB._INI` of a MacBook Pro switches off four controllers of USB 1.1 (UHCI).
A controller that is switched off while it runs, or while its I/O ports answer, hangs the chipset: all CPUs stop a few seconds later. So the UHCI controllers
are stopped, with their I/O ports and access to the memory off, while the devices are started. Those that are still there go on afterwards (`USB::PauseUhci()`).

## Without it

Until uACPI is ready, and if it does not start, the system turns off with one value of the tables, and only a "fixed" power button works:
`Power` looks at that bit 5 times per second. With the other kind of button, ACPI stays off then, and the BIOS turns the system off at once.

A PC that does not get along with uACPI can run without it: create the file `System\NoAcpi.txt` on the disk that TightOS starts from. If it hangs before
that can be done, create the file from another PC.

## What happens

| Event | What TightOS does |
|---|---|
| Power button | Shuts down, like the Task menu |
| Lid shut | Turns the backlight off. Everything keeps running |
| Brightness keys | 10% up or down, not below 5%. On the keyboards of MacBooks, these are F1 and F2 without Fn, see [USB](USB.md#macbooks) |
| Turning off and restarting | Through the programs. The older ways are used when that does not work |

## Brightness

The register of the graphics is used for those that TightOS knows: **Intel Bay Trail** (`8086:0F31`), and
**Intel Sandy Bridge and Ivy Bridge** in laptops (`8086:0106`, `0116`, `0126`, `0156` and `0166`), like a MacBook Pro 13" of 2011. Others are set through the programs
(`_BCL`, `_BCM`), if they have them. Firmware that expects Windows 8 or newer often does nothing there.

## The log

All lines start with `ACPI:` or `Backlight:`, see [Looking into the system](Diagnostics.md). They say which tables were loaded, the embedded
controller with its ports, how many batteries there are, whether there is an adapter and a lid, how long the start took and how the
brightness is set. When a PC hangs, the last line of them tells where.

An event of the embedded controller that comes more than 1000 times in a second is turned off and logged, and the controller is then only
asked twice per second.

## What is missing

Sleep and hibernation, control of the fans and of the speed of the CPU, and the interrupts of PCI devices (`_PRT`).

## Tested

| PC | Result |
|---|---|
| Hyper-V, generation 1 | Starts, turns off |
| Hyper-V, generation 2 | Starts, shows its virtual battery, restarts and turns off |
