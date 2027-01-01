# Kernel on every CPU

The kernel runs on all CPUs at the same time: system calls, interrupt handlers and its own threads. This page describes how it keeps its data right
while they do. The [scheduler](Scheduler-Design.md) says how threads are spread over the CPUs.

## Locks

Two kinds of lock are in `Core/Locks.h`:

- A **MUTEX**, with `Scheduler::Lock()` or `MutexGuard`, is for code that may wait while it uses something. The thread that has it can take it again.
- A **KLOCK** is for a few instructions, and for data that an interrupt handler uses. It turns interrupts off, and CPUs get it in the order that they
  asked. A thread can not wait while it has one. An interrupt handler and the code that it shares data with both take it.

A system call takes the locks of what it uses, so two processes only wait for each other when they use the same thing.

**A `MUTEX` tries for a moment before it stops the thread:** for up to 50 microseconds while the owner runs on another CPU, which takes less time than
waking a CPU that halts. A free mutex goes to whoever asks first, and `Unlock()` wakes one thread at a time. A thread is handed the mutex next when it has
waited for 2 ms, or when it was woken and lost to an owner that sleeps. A thread that is terminated gives its mutexes back (`Scheduler::AbandonAll()`).

### The order of the locks

Locks are taken in one order, outer first, so that two threads can not wait for each other forever. A thread that has one can only take those below it.
`Core/Locks.h` has the list, and new locks go in it:

1. The mutexes: `gDescribeLock`, `gNetQuestionLock`, `gAdaptersLock`, `gSaveLock`, `gStorageLock`, `gWifiLock`, the locks of the USB disks,
   `gDrivesLock`, that of a SCSI controller, `gNetworkLock`, `NETLANE::Lock`, `gDeviceLock`, `gDisplayLock`, `TextConsole::Lock`, `gPipesLock`,
   `gClipboardLock`, `gSoundLock`, `PROCESS::Lock`.
2. The big kernel lock.
3. The KLOCKs, in the order of their ranks (`LOCK_RANK_*`).
4. Innermost, the lock of the serial ports and that of the scheduler, so that a thread can be woken while any lock is held.

The kernel stops with a message when a KLOCK is taken out of order, taken twice or waited for too long, or when the big kernel lock is taken with a KLOCK
held. It does not check the order of mutexes.

### What each part has

| Part | Locks |
|---|---|
| Scheduler | One spin lock, `gSchedulerLock`, for the queues of ready threads, all wait queues, the states of the threads, the alarm and the mutexes. The thread that stops takes it, and the one that runs next gives it back |
| Memory | `gMemoryLock` around the attributes of the pages. Memory is cleared and copied outside of it |
| Processes | `gProcessLock` for the list of processes, their threads, how they end and who waits for them. `PROCESS::Lock` for the page tables, variables and directory of one |
| Pipes | `gPipesLock`. Code that has it does not kill a process |
| Files and disks | `gStorageLock`, one for all of it. The system calls from `SYS_ATA_GETCHANNELCOUNT` to `SYS_DIR_READ` have it |
| Network | `gNetworkLock` for what is not TCP. TCP has a [lane for each CPU](Networking.md#lanes), each with a lock of its own |
| Screen | `gDisplayLock` for the screen, the table of consoles, desktops and forms. `TextConsole::Lock` for the text of one console, so that an application that prints does not wait for one that draws |
| Input and events | `gInputLock` for what the keyboard and the mouse interrupts share with threads, `gEventLock` for the queues of form events |
| Serial log | A spin lock around the buffer and the ports, inside of all others, so any code can write to the log |

Rules that come with them:

- **Ping, DNS and DHCP** take `gNetQuestionLock` first. The other way around, a call that waits for its answer and one that waits for its turn would block
  each other.
- **After a wait, check everything again.** Another thread of the process can have closed the connection or freed the buffer meanwhile.
- **Several lanes at once** are only locked by `Network::LockAll()`, in their order.
- **A process that ends is freed once.** `Unlink()` takes it out of the list, and only the thread that did that frees it.
- **Page tables** are only changed with `PROCESS::Lock`. System calls read them without it to check pointers, see `Core/Paging.cpp` for why that works.
- **Memory can go away during a system call**, when another thread of the process frees it after it was checked. The page fault then ends the process, not
  the system. With a KLOCK held or in an interrupt handler, it is still the blue screen.
- **Ctrl+C is not done in the keyboard interrupt.** It wakes the thread "Consoles", which interrupts the process that has the keys and those that run it.
- **The blue screen takes no locks** (`Locks_Panic()`): the CPUs that it stopped can have some.

Scroll Lock writes the statistics of the locks to the log, and which system calls waited longest for theirs.

### The big kernel lock

`Bkl` is a recursive lock that only a few parts use: starting the kernel, BIOS calls, the clock chip, `Smp::FlushOthers()`, the threads that do not give
it back, and interrupt handlers that did not say that they work without it (`IRQ_Install_Handler()`, `IRQ_AllocateVector()`). No system call has it for
all of its work.

A thread that waits or is switched gives it back, and takes it again when it runs. A CPU that waits for it lets interrupts in between the tries, since the
CPU that has it can be waiting for an answer to an interrupt.

## Interrupts

Each CPU takes the interrupts of devices. The vectors from `0x30` on are those of the ISA and PCI devices (`IRQ_IOAPIC_VECTOR` + IRQ), and
`IRQ_AllocateVector()` gives out those from `0x40` to a device that sends its interrupts itself. A vector has one handler, for all CPUs.

- `IoApic::Route()` moves an IRQ from the 8259 PIC to the I/O APIC after the CPUs have started. The PIC keeps it masked. If the timer does not arrive that
  way, the PIC takes it back. Without an I/O APIC, all interrupts come from the PIC, to the first CPU.
- `IoApic::Spread()` gives each IRQ a CPU, one after the other, starting with the second: the PCI devices like the network card first, then the IDE
  channels, then the rest. An IRQ that is routed later gets the next one. The timer stays on the first CPU.
- The interrupt of a PCI device can arrive at another input of the I/O APIC than its IRQ. `IoApic::FindInput()` finds it.
- `IoApic::SetTarget()` moves an interrupt with one write, and the input is not masked for it: an edge triggered interrupt would be lost. One that is on
  its way still arrives on the old CPU, so for a moment a handler can run on two. Handlers must allow that.
- Never mask the input of a level triggered interrupt in its handler: Hyper-V does not see the end of the interrupt then. The device is told to be silent.

`cpuinfo` displays which CPU gets which interrupt.

## What stays on the first CPU

`Scheduler::PinToFirstCpu()` keeps a thread on the first CPU until `UnpinFromFirstCpu()`.

| What | Why |
|---|---|
| BIOS calls | Real mode only works there, with the memory setup and the vectors of the BIOS |
| Registers that belong to one CPU, like those of the VMBus | Another CPU has others |
| The timer interrupt and the alarm | One CPU keeps the time |

During a BIOS call the ISA interrupts all go to the first CPU (`IoApic::HoldDevices()`), where they wait: the BIOS uses the same disks and keyboard, and a
handler on another CPU would take its answers.

## Testing

- [`procstress`](../Guide/Running.md#applications-that-test-tightos) starts, kills and crashes processes from many threads at once, with pipes, consoles, Ctrl+C
  and forms, and checks that no process and no memory is left. Run it with `iostress`, `sqlstress` and `netstress` at the same time.
- `cpuinfo /shuffle 60` moves all interrupts again and again.
- Test with one CPU and with several.

## Limits

The calls for files take turns, also for different disks: `gStorageLock` is held while a disk works.
