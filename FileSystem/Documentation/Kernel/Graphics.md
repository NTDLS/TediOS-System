# The graphics processor

A driver of the kind `DRIVERKIND_GRAPHICS` works on pictures in memory with the processor of the graphics card. It is not the [display driver](Display.md),
which says what the screen shows, but a graphics driver can bring one of its own that uses it. What applications draw, they draw with the CPU.

| Driver | For | Tested with |
|---|---|---|
| `IntelGraphics` | The graphics of Intel's "Bay Trail" chips (`8086:0F30` to `8086:0F33`), in Atom, Celeron and Pentium of 2013 and 2014 | A PC with `8086:0F31` |

Hyper-V and VirtualBox have no such processor, so it can only be tried on a PC.

## The check at the start

After the driver has started, the kernel fills a rectangle and one in it, copies a part to another picture, and compares every pixel with what it expects.
Only when all are right, `Gpu::Device()` gives the driver to the kernel. The log says which:

```
[Kernel] Graphics: Intel graphics (Bay Trail), its fills and copies are right.
```

## For the kernel

`Drivers/Gpu.h`. Pictures have 32 bits per pixel. The graphics processor has addresses of its own: memory is mapped there first, and what fills and
copies takes those addresses.

| Function | What it does |
|---|---|
| `bool Gpu::Initialize(BootStatusMsg bootStatusMsg)` | Starts the driver, if there is one, and checks it. `false` if there is one that does not draw right |
| `const GPUDEVICE *Gpu::Device(void)` | The driver. `NULL` without one that works |

| Member of `GPUDEVICE` | What it does |
|---|---|
| `const char *sName` | For people, and the log |
| `bool (*Map)(const void *pMemory, uint uBytes, uint *pAddress)` | Makes memory of the kernel, which starts at a page, visible to the graphics processor. `false` if there is no room |
| `void (*Unmap)(uint uAddress, uint uBytes)` | Takes it away again |
| `bool (*Fill)(const GPUPICTURE *pTo, uint uWidth, uint uHeight, uint uColor)` | Fills a rectangle with a color |
| `bool (*Copy)(const GPUPICTURE *pTo, const GPUPICTURE *pFrom, uint uWidth, uint uHeight)` | Copies a rectangle. The two must not overlap |
| `const DISPLAYDEVICE *pDisplay` | A [display driver](Display.md) that uses it, `NULL` without one. It is registered after the check |

`Fill` and `Copy` return when it is done, and `false` if it was not. They must not be called in an interrupt.

| Member of `GPUPICTURE` | What it is |
|---|---|
| `uint uAddress` | Of the picture, from `Map` |
| `uint uPitch` | Bytes from one line to the next, a multiple of 4, up to `GPU_MAX_PITCH` (32764) |
| `uint uLeft`, `uint uTop` | Where the rectangle starts. With the width or height, up to `GPU_MAX_COORDINATE` (32767) |

## IntelGraphics

Bay Trail is what Intel calls "Gen7". The driver uses its copy engine, the blitter.

- **Memory.** The graphics processor finds memory through a table with an entry for each page. The firmware has set up the start of it for the screen,
  which stays as it is. The driver takes a window of 64 MB from 128 MB on. The entries say that the caches of the CPU are looked at, so nothing has to
  be written back before or after.
- **Commands.** They go into a ring of one page. Each batch ends with a command that writes a number, and the driver waits for that number, at most
  200 milliseconds. After that, the engine is given nothing more, and the log says where it stopped.
- **Power.** The part of the chip with the engines is kept powered from the start on.

The registers and their names are those of the driver `i915` of Linux.

### The screen

The driver also takes over the screen of the firmware, so that a change never shows up halfway down it ("tearing"), and with a pointer that the hardware
draws. The sizes are those of the [firmware driver](Display.md).

- TightOS draws into ordinary memory, and says what has changed. A thread copies that with the blitter into a picture that is not on the screen, and
  shows that one from the next frame on. There are two such pictures, which take turns.
- The pointer is a picture of its own that the screen lays over them. Moving it is a few writes to registers, also while something is drawn.
- The two pictures and the pointer are in the memory that the firmware has set aside for the graphics, at 16, 32 and 48 MB of it. It needs 50 MB.
- The text mode and the blue screen are on the screen of the firmware, which the driver leaves as it is. Alt+F1 and the end of the desktop go back to it.
- If the engine stops, the CPU copies into the screen of the firmware instead.

It only takes over a screen that is on the first pipe, as a laptop's own is, with UEFI. Otherwise the firmware driver stays, and the log says why.

### Not there yet

The 3D engine, interrupts, more than one command on the way, a second screen, and setting another size of the screen.
