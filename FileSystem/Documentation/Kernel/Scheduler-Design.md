# Scheduler

How TightOS runs threads at the same time, on every CPU, without using a CPU to wait. The code is in `Core/Scheduler.cpp`, `Core/Loader.cpp` and
`Core/Smp.cpp` of the kernel.

## The rules

- **Nothing polls to wait for another thread.** Whatever waits sleeps until something happens.
- **All CPUs are used**, by processes and by the kernel. Each part of the kernel has a lock of its own.
- **Kernel code is never interrupted by another thread.** On its CPU, only an interrupt handler can come in between.

There are no priorities and no real-time guarantees, and no memory is swapped to disk.

## Threads

A `THREAD` is something that runs. Each has its own kernel stack, for its system calls and interrupts.

| Thread | What it does |
|---|---|
| Boot | The code that started the kernel. It starts the shell |
| Idle, one for each CPU | Halts the CPU when nothing can run |
| Process, Thread | The threads of processes, at least one for each process |
| Reaper, two of them | Free the started processes that have exited |
| Consoles | Switches between consoles, and does Ctrl+C |
| Desktops | Reads keys and the mouse while a desktop is in front |
| Log | Sends the log to the serial port |
| DiskCache | Writes what waits in the [cache](DiskCache.md) |
| Network, one for each lane | The [network](Networking.md#lanes) |
| Wi-Fi, Sound, USB, USB poll | Wireless, [sound](../API/Sound.md) and [USB](USB.md) |
| VMBus, SCSI, Video | The devices of [Hyper-V](HyperV.md) |
| ACPI, ACPI work, Power | [ACPI](ACPI.md) and the power button |
| Text screen | Draws text on a screen that has no text mode |

A thread is only there when its device or service is.

| State | Value | Meaning |
|---|---|---|
| `THREAD_READY` | 1 | It can run, and waits for a CPU |
| `THREAD_RUNNING` | 2 | It runs |
| `THREAD_BLOCKED` | 3 | It waits for something |
| `THREAD_DEAD` | 4 | It has ended, and has to be freed |

`STACK_GUARD` is a value at the bottom of every kernel stack. The scheduler checks that it is still there before a switch, to catch a stack that was too small.

## Processes

A `PROCESS` describes a process: its address space, its threads and everything it has open. There is no limit but memory. Process 0 is the kernel.

- `SYS_PROCESS_RUN` makes a child process and waits for it. The child shares the console of its parent, and the parent frees it.
- `SYS_PROCESS_START` gives the process a console of its own, and returns. A reaper frees both when it has ended.
- A process starts with a copy of the variables of the process that started it, in the same directory, and on the same desktop.
- Files, ports, connections and forms belong to the process, and are closed when it exits.

**How one ends.** When `ApplicationMain()` returns, a thread exits or crashes, or the process is killed, the first reason is kept. To end the whole process,
it is marked, and so are the processes that it runs, and their waits are interrupted. Each thread ends on its way back to the process, never in the middle
of a system call, so that locks and buffers of the kernel stay whole. The last one wakes whoever waits for the process. This also works for a process that
never makes a system call.

**Address spaces.** Every process has its own page tables, and the kernel part is the same in all of them. Each process has its application at
0x8000000000 and its heap at 0x8080000000, and the [libraries](Libraries.md) are shared. A switch only loads the address space when it is another one.

## Waiting

A `WAITQUEUE` is the one way to wait:

```cpp
uint uSeen = Queue.uGeneration;
while(!Condition())
{
	if(Scheduler::Wait(&Queue, uSeen, uTimeout, true) != WAKE_EVENT)
	{
		break;
	}
	uSeen = Queue.uGeneration;
}
```

The queue counts its wakes. Reading the count before the condition makes `Wait()` return at once when a wake came in between, so none is ever
missed. The last parameter says whether Ctrl+C and the end of the process stop the wait.

| Result | Value | Meaning |
|---|---|---|
| `WAKE_EVENT` | 1 | The queue was woken. Look at the condition again |
| `WAKE_TIMEOUT` | 2 | The time is up |
| `WAKE_KILLED` | 3 | Ctrl+C, or the process is exiting |

Interrupt handlers call `WakeAll()`, and never wait. `WakeAddress()` is for `SYS_THREAD_WAITON`: processes share a queue there, and it only wakes the
threads of one process that wait for one address. `Sleep()` waits without using the CPU. `Delay()` is the loop for drivers that need a few microseconds.

## Switching

`SwitchTo()` in `Core/Start.asm` saves the registers on the kernel stack of one thread and takes them from another. Threads only switch:

- when one waits,
- on the way back to a process, after a system call or an interrupt, and
- when a kernel thread with a lot to do lets the others run (`Scheduler::GiveWay()`).

A process that does not wait gets `TIME_SLICE` (10 ms) while others are ready. The timer marks that, and the switch happens when its interrupt returns
to the process.

**The FPU** belongs to the thread. Its registers and those of SSE are saved when a thread that used them is switched out (`fxsave64`), and only loaded
again at its next instruction that uses them, which causes a trap (`HandleFpuTrap()`). A thread that never uses them costs nothing.

**The base of FS** also belongs to the thread, for [its variables](../API/Threads.md#variables-of-a-thread), and is loaded at a switch.

## Time

The timer interrupts every millisecond. `GetTickCount()` and `GetMicroseconds()` come from the time stamp counter of the CPU, so that time is right also
when interrupts are lost, as in a virtual machine that halts. Counting interrupts is only for a CPU without that counter.

A virtual machine says how fast the counter is: Hyper-V in a register, VirtualBox, KVM and VMware with `cpuid`. Otherwise it comes from the loader for
UEFI, or `Timer_Install()` measures it with the timer chip, 12 times for 4 ms, and takes the measurements that agree.

How long a thread ran is counted in microseconds, because a thread often runs for less than a millisecond at a time.

**Waits end on time** because the timer of the local APIC of the first CPU is an alarm. It is set for the next thread whose time is up
(`Smp::SetAlarm()`), so that the thread wakes in the right millisecond and an idle system gets no extra interrupts. Without an APIC, the timer chip ends
the waits.

## Several CPUs

The ACPI tables list the CPUs. The first one starts each other one with an INIT and two STARTUP messages. Each gets an idle thread, its own TSS and the
timer of its local APIC, every 5 ms (`TIMER_PERIOD`).

- **Two queues** hold the threads that are ready. The process queue is for every CPU. The kernel queue is for threads that are pinned to the first CPU
  (`PinToFirstCpu()`), which BIOS calls need.
- **One spin lock** covers both queues, the wait queues, the mutexes and the states of the threads.
- A woken thread goes to the front of its queue. A CPU without work halts, and is woken with `APIC_WAKE_VECTOR`. When no CPU is idle, the CPU that woke the
  thread switches at its next safe point.
- A process that used up its time makes way for the next thread, on any CPU.
- When pages are taken from a process, the other CPUs are told to forget them (`Smp::FlushOthers()`) before the memory is used again.
- The blue screen stops all other CPUs with `APIC_STOP_VECTOR`.

Without ACPI tables the APIC is not used. With one CPU, only its alarm is.

Which CPU gets the interrupts of the devices, and what stays on the first CPU, is in [Kernel on every CPU](Multi-CPU-Kernel-Design.md#interrupts).

## Locks

Code that may wait while it uses something takes a `MUTEX`, with `Scheduler::Lock()` or `MutexGuard`. A few instructions, and data that an interrupt
handler uses, take a `KLOCK`. A system call takes the locks of what it uses. [Kernel on every CPU](Multi-CPU-Kernel-Design.md#locks) has all of them and
their order.

## Threads of processes

A process makes threads with `SYS_THREAD_CREATE`, on a stack that it provides. They share its address space.

`Mutex` and `Event` are in the memory of the process, and change with atomic instructions. Only a thread that has to wait calls the kernel:
`SYS_THREAD_WAITON` sleeps if a value is still the one that the process saw, and `SYS_THREAD_WAKE` wakes those that wait for that address. In other
systems this is called a futex. A lock that nobody waits for makes no system call.

## Consoles

Every process has a console: a text screen, a flag for Ctrl+C, and a process that gets the keys. The one in front is on the screen. `Drivers/Consoles.h`
has the details.

- Reading keys or the mouse waits until the console is in front. Writing text does not.
- A process in graphics mode keeps its picture. Its drawing waits while it is in the background.
- Alt+F1 goes to the console of the first shell, `SYS_PROCESS_SHOW` to any other.
- A started process that has exited keeps its console only while that is in front, or while its host displays it.

## Looking at it

Scroll Lock writes the CPUs with their interrupts, the locks and all threads to the [log](../Guide/Running.md#the-log): the process, the state, the
system call, and what each waits for. `ps` displays the processes, and [Task Manager](../Guide/Applications.md#taskman) how busy each CPU is.
