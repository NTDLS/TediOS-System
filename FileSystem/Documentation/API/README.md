# API reference

What an application can ask of TightOS, with or without forms. One header has all of it, and [Forms.h](../Forms/README.md) includes it:

```cpp
#include "Common/Application/API.h"
```

Every application gets this library. Nothing has to be named in its [project](../Guide/Building.md#the-project-of-an-application).

| Page | What is in it |
|---|---|
| [Console](Console.md) | `Console`, `printf()`: text on the screen, `Pager` |
| [Keyboard](Keyboard.md) | `Keyboard`, all `KEY_*`, Ctrl+C |
| [Clipboard](Clipboard.md) | `Clipboard`: copy and paste, text and files |
| [Remote screen](RemoteScreen.md) | `RemoteScreen`: the screen, the keys and the mouse for somebody at another system |
| [Sound](Sound.md) | `SoundStream`, `Sound`: playing samples, the volume, and hearing what is played |
| [Mouse](Mouse.md) | `Mouse`, `WaitForInput()` |
| [Files](Files.md) | `File`, `FileSystem`, names with `*`, `TextInput` |
| [Trash Bin](Trash.md) | `TrashBin`: deleted files that can be restored. A library of its own, `Trash` in the [project](../Guide/Building.md#the-project-of-an-application) |
| [Disks](Disks.md) | `ATADisks`, formatting |
| [A disk of your own](DriveServer.md) | `DriveServer`: an application that provides a disk for all others |
| [Applications](Applications.md) | Arguments, starting applications, `PipedProcess`, `ProcessInput`, variables, paths, `Instance` |
| [Threads](Threads.md) | `CreateThread()`, `Mutex`, `MutexGuard`, `Event`, atomic functions |
| [Channels and shared memory](Channels.md) | `Channel`, `SharedMemory`: messages and memory between processes |
| [Memory](Memory.md) | `Memory`: reserves addresses and commits pages, for allocators and compilers |
| [Settings](Settings.md) | `AppSettings`: settings and best times on the disk |
| [Preferences](Preferences.md) | `Preferences`: what all applications share, like the theme and how the time is displayed |
| [Theme](Theme.md) | The colors that all applications share |
| [Memory and system](System.md) | `malloc()`, `new`, `Exit()`, `ShutDown()`, `Reboot()` |
| [Time](Time.md) | The clock, `Sleep()` |
| [PowerStatus](PowerStatus.md) | `PowerStatus`: the battery, the lid and the brightness of a laptop |
| [Network](Network.md) | `Network`, `TcpConnection`, `TcpListener`, `UdpSocket` |
| [Serial ports](SerialPort.md) | `SerialPort` |
| [Graphics](Graphics.md) | `Graphics`: the whole screen |
| [Desktop and forms](Desktop.md) | `Desktop`, `FormSurface`, `HostedConsole` |
| [Text and numbers](Text.md) | What a standard library would have |
| [Debugging](Debugging.md) | `ProcessDebugger`: stops another process, and looks at its memory and registers |
| [Looking into the system](Diagnostics.md) | `Diagnostics`: the log of the kernel, crashes, all threads, memory and hardware |
| [System calls](SystemCalls.md) | The contract with the kernel, with every structure |

## How it is made

- **What an application has one of is a namespace**, like `Console`, `Keyboard`, `FileSystem` and `Network`: `Console::Clear()`.
- **What it opens is a class**, like `File` and `TcpConnection`. The object closes it when it is destroyed, and the kernel closes
  everything when the process exits. These objects can not be copied, and can not be global, see
  [Programming](../Guide/Programming.md#no-global-objects).
- **Functions for the application itself** have no namespace: `Sleep()`, `GetArguments()`, `StartApplication()`.

## In an application with forms

Files, applications, threads, time and the network work the same. These do not, because the forms do it:

| Do not use | Use |
|---|---|
| `Keyboard::GetKey()`, `Mouse`, `WaitForInput()` | Events of controls |
| `Graphics` | [Painter](../Forms/Painter.md) |
| `Console` | Controls. `printf()` still writes to the log |
| `Desktop`, `FormSurface` | [Form](../Forms/Form.md) |
| A long `Sleep()` or timeout in a handler | A [Timer](../Controls/Timer.md), or a thread |
