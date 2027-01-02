# Display drivers

The display driver finds the sizes that the screen can have, and sets one. It does not draw: a screen is a range of memory with the color of each pixel,
into which `GraphicsScreen` copies the pictures of applications and draws the pointer, and `TextScreen` draws the text.

| Driver | Where | When |
|---|---|---|
| Firmware | `Drivers/FirmwareDisplay.cpp` | Until another one is registered. With a BIOS the VESA modes, with UEFI the size that it has set, and smaller ones as a part of it |
| Hyper-V | `HyperV/SyntheticVideo.cpp` | A generation 2 machine: any size up to what Hyper-V allows, see [Hyper-V](HyperV.md#the-size-of-the-screen) |

Both are in the kernel. There is one driver at a time, and one screen.

## Writing one

A driver fills a `DISPLAYDEVICE` (`Drivers/Display.h`), and calls `Display::Register()` with it. The structure must stay where it is.

| Member | What it does |
|---|---|
| `const char *sName` | For people, and the log |
| `void (*ListModes)(DISPLAYMODES *pList)` | Adds each size with `Display::AddMode()` |
| `bool (*MakeMode)(uint uWidth, uint uHeight, const VIDEOMODE *pColors, VIDEOMODE *pOut)` | A mode for a size that is not in the list, like the one of a Remote Desktop client. Can be `NULL` |
| `byte *(*SetMode)(const VIDEOMODE *pMode)` | Sets it, and returns the memory at `uMemoryAddress`. `NULL` if that was not possible: `SetTextMode()` follows |
| `void (*SetTextMode)(void)` | Back to the screen that the system has started with. Can be `NULL` |
| `void (*Changed)(uint uX, uint uY, uint uWidth, uint uHeight)` | Something was drawn there. Only for a screen that does not display its memory by itself, otherwise `NULL` |
| `void (*ShowAll)(void)` | The whole screen, at once and without threads: before the system halts. `NULL` like `Changed` |

All of them are called with `gDisplayLock`, except `Changed` and `ShowAll`. `Changed` can be called with `gInputLock`, so it must not wait.

In a `VIDEOMODE`, `uMemoryAddress` is the physical address of the first pixel, `uBytesPerLine` the distance from one line to the next, and `uLeft` and
`uTop` where that pixel is on the screen, which is not 0 for a mode that is a part of a larger screen. With `bSetSize` the driver changes the size of
the screen for the mode.

## Not there yet

- A driver can not be a file in `System\Drivers` yet, like those for [network cards and sound](Drivers.md).
- `TextScreen` draws into the screen of UEFI. A driver that moves the screen to other memory has to tell it.
- More than one screen, waiting for the monitor (vsync), a pointer that the hardware draws, and the brightness.
