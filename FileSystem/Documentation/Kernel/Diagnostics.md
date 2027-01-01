# Diagnostics

What the kernel has to find out why something hangs or crashes, also without a serial port and without a second PC that displays the log. Applications use it with
[Diagnostics](../API/Diagnostics.md), and [`mcpserv`](../Guide/McpServ.md) gives it to a language model.

| File in `Source/Kernel/Source/Core` | What it does |
|---|---|
| `KernelLog` | The log in memory |
| `Diagnostics` | Crashes, call stacks, memory and hardware for a process |
| `BSOD` | The blue screen |
| `Watchdog` | Finds where the kernel hangs |

## The log

Everything that goes to COM1 is also in memory, the last 256 KB of it (`KERNELLOG_SIZE`). A PC without a serial port has a log this way too: `log` displays it.

**It is still there after a restart.** A PC usually keeps its memory when it restarts without being turned off, so the log is at the same place every time. At the start, the kernel
copies the one of the time before: `KERNELLOG_PREVIOUS`. A mark in it says whether it ended with an error of the kernel. Before a restart, the cache of the CPU is written to the memory.

After turning off, or on a PC whose BIOS clears the memory, there is no previous log.

## The blue screen

It displays the error, the registers, where the code was and up to 24 callers. The same is in the log. `Diagnostics::SetCrashRestart()` makes the system restart by itself some seconds later,
and that is off until an application sets it: `mcpserv` does. Then the previous log says what happened.

The addresses are numbers there, because the kernel does not have its own names. They are in `System\Kernel.sym`, which the build makes: the symbols and the line numbers of `KERNEL.BIN`.
`read_kernel_log` of `mcpserv` adds the names, and the lines with the [Debug build](../Guide/Building.md#release-and-debug). On the PC with the source:

```bat
x86_64-elf-addr2line -f -C -e FileSystem\System\Kernel.sym 0x10A2F0
```

## A hang

The watchdog finds where the kernel stops without a blue screen. Each CPU counts its timer interrupts, and a thread counts how often it runs. When a CPU
takes none for 5 seconds, or no thread has run for that long, the CPU that sees it asks the others with a non-maskable interrupt (NMI) where they are,
and writes that in white on red at the top of the screen, and in the log. Only the first hang is written.

With `KERNEL_HEARTBEAT` 1 in `Watchdog.h`, the top line of a UEFI screen displays the counts all the time: `CPU0` and so on are the timer interrupts of
each CPU, `T` the runs of the thread. They are drawn straight from the timer interrupt, so they also say something when nothing else does:

| On the screen | What it means |
|---|---|
| One CPU stands still, the others count | That CPU has its interrupts off, in a loop or waiting for a lock |
| `T` stands still, the CPUs count | Interrupts arrive, but no threads are run |
| Only `CPU0` stands still | Its timer chip interrupts no longer |
| All stand still, without a report | All CPUs stopped at once, or the firmware or the hardware did |

The report shows for each CPU whether it is idle or in a process, how many KLOCKs it holds, and the addresses where it is and was called from, which
`addr2line` turns into names, see [below](#the-blue-screen). It needs the screen of UEFI. With a text mode of a BIOS it is only in the log.

## Crashes of processes

`CrashProcess()` keeps the last 16 (`MAX_CRASHES`): the path, the reason, the registers and the callers, each with its library. They stay when the process is gone, until the system restarts.

## Call stacks

`Diagnostics::Trace()` follows `rbp` from the place where the thread is: first in the kernel, and then in the process, from where it entered the kernel. Everything of TightOS is compiled with
`rbp` as the frame pointer. In code from others that is not, some callers can be missing.

A thread is not stopped for it. One that runs on another CPU at that moment can only be asked where it is in the process, or not at all.

## Memory and hardware

A process can read and write the memory of every other one and of the kernel, and the registers of devices. There is no check who asks: TightOS protects processes from the mistakes of others, and
not from somebody who wants to look. Memory that does not exist is not an error. An MSR that the CPU does not have raises an exception in the kernel, which `HandleFault()` turns into `false`.

This is a good way to start a [driver](Drivers.md): look for the device, read its registers and try what it does, before there is any code for it.
