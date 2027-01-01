# Source map

This is the directory `TightOS-System`. `TightOS-Compilers`, `TightOS-Clangd`, `TightOS-VisualDev` and `TightOS-Games` are [next to it](Building.md#the-repositories), with a `FileSystem` and a `Source` like it.

```
Build.bat, BuildTools.bat, ...   See Building
Emulators                        The settings and logs of Bochs and Hyper-V
FileSystem                       What is on the disks of TightOS
    Documentation                This
Images                           The boot loaders, and the CD and USB images
Obj                              Compiled objects, can be deleted
Source
    Kernel                       The operating system itself
    Drivers                      What the kernel loads for devices
    Apps                         A directory for each application, and Apps.vdsln with all of them
        Shell                    The command line
        ...
    TestApps                     The same for applications that test TightOS
        DataTest
        ...
    Common                       What applications share
        Application              The library for applications: the start, and API
        Forms                    Forms and controls
        ...
Tools                            The tools for Windows
```

## Source\Kernel\Source

| Directory | What is in it |
|---|---|
| `Core` | The processor, memory, applications, threads, system calls, the start |
| `Drivers` | Those that are always needed: the screen, keyboard, mouse, timer, serial ports, disks |
| `FileSystems` | The [Simple File System](../Kernel/SFS-Format.md), the one of CDs, open files, and `Drives`: the [disks that a process provides](../API/DriveServer.md) |
| `HyperV` | The disks, keyboard, mouse, heartbeat and shutdown of [Hyper-V](../Kernel/HyperV.md) |
| `Network` | TCP/IP, and what the driver of a network card has to have |
| `USB` | [USB](../Kernel/USB.md): controllers, hubs, keyboards, mice and disks |
| `Desktop` | Desktops: the forms of several applications on one screen. `RemoteScreen`: the screen for `rdpserv` |
| `Sound` | `Mixer`: adds up what the applications play. `SoundCard`: brings it to the sound card |

See [Kernel](../Kernel/README.md).

## Source\Drivers

A directory for each [driver](../Kernel/Drivers.md) that the kernel loads from `System\Drivers`, for network cards, sound cards and VirtualBox. `Common` has what several of them use.

## Source\Apps

[Applications](Applications.md) describes each of them. Like all applications, the shell runs in user mode.

## Source\TestApps

Applications that only test TightOS, like `datatest`, `formtest` and `iostress`. They are built like the others, and are in the same directories on the disk.

## Source\Common

`TIGHTOS.BXL`, the [library](../Kernel/Libraries.md) of every application, and most of it is also compiled into the kernel:

| File | What is in it | Page |
|---|---|---|
| `Elf.h` | The files of applications and libraries | [Libraries](../Kernel/Libraries.md) |
| `SysCall.H` | The contract between the kernel and the applications: every system call, structure and constant | [System calls](../API/SystemCalls.md) |
| `SFSFormat.H` | What is on a disk, for the kernel, `scandisk` and `defrag` | [Simple File System](../Kernel/SFS-Format.md) |
| `STDLib`, `String`, `sprintf`, `float`, `Math`, `VAList.H`, `Types.h` | What a standard library would have | [Text and numbers](../API/Text.md) |
| `setjmp`, `memcpy.S`, `memset.S`, `memmove.S` | Parts in assembly | |
| `Crc32` | CRC-32 | [Hashes](../Libraries/Hashes.md) |
| `Base64` | Bytes as text | [Base64](../Libraries/Crypto.md#base64) |
| `HttpText` | Reads the headers and addresses of HTTP | [Http](../Libraries/Http.md#httptext) |
| `OS.h` | `OS_NAME` and `OS_VERSION` | |
| `Toolchain.bat`, `BuildApplication.bat` | For the build | [Building](Building.md) |

Libraries, which an application names in its [project](Building.md#the-project-of-an-application). Each is a file in `System\Libraries`, like `FORMS.BXL`:

| Directory | What is in it | Page |
|---|---|---|
| `Application` | `Start.asm`, `Note.cpp` and `link.ld` of every application, and `API`, which is in `TIGHTOS.BXL`. Always there, not named | [API](../API/README.md) |
| `Forms` | Forms and controls | [Forms](../Forms/README.md) |
| `Imaging` | PNG, JPEG and BMP pictures, icons | [Imaging](../Libraries/Imaging.md) |
| `Sound` | WAV files | [Sound](../Libraries/Sound.md) |
| `ImageWriter` | Saving pictures | [Imaging](../Libraries/Imaging.md#saving) |
| `Text` | JSON, YAML and XML. `JsonWriter` makes JSON | [Text](../Libraries/Text.md) |
| `DiskTools` | `DiskChecker` finds and repairs problems on a disk. `BlockMap` reads the map of a disk in pieces. `PhysicalDisks` lists the hard disks and formats or wipes one, with the check that TightOS does not erase the disk it runs from. `Installer` copies TightOS to a formatted disk and marks it as installed | [Checking a disk](../Kernel/SFS-Format.md#checking-a-disk) |
| `TextUI` | `TextScreen`, the base of full screen applications in text mode: buttons, boxes and a progress bar, like the tools of MS-DOS | [scandisk](Applications.md#scandisk), [defrag](Applications.md#defrag) |
| `Zip`, `Zlib` | Zip files. [zlib](https://zlib.net/) is from others, unchanged | [Zip](../Libraries/Zip.md) |
| `SQLite` | Databases. `Original` is [SQLite](https://sqlite.org) from others, unchanged, `SQLite.c` has the settings and `SQLiteFiles.cpp` the files of TightOS | [SQLite](../Libraries/SQLite.md) |
| `Trash` | The Trash Bin. `FileTools` has what the user sees of it | [Trash Bin](../API/Trash.md) |
| `CRuntime` | The C functions and headers that `.c` files from others need | [CRuntime](../Libraries/CRuntime.md) |
| `Newlib` | The whole C library, for applications from others. `Original` is newlib, the rest connects it with TightOS | [Newlib](../Libraries/Newlib.md) |
| `Scintilla` | The editor for source code, from others, and its control | [ScintillaEditor](../Controls/ScintillaEditor.md) |
| `LibStdCxx` | The C++ library, from others | [GCC](../Libraries/GCC.md) |
| `Packets` | Messages over TCP | [Packets](../Libraries/Packets.md) |
| `SHA1` | SHA1 hashes | [Hashes](../Libraries/Hashes.md) |
| `TweetNaCl` | Keys, signatures and passwords. [TweetNaCl](https://tweetnacl.cr.yp.to/) is from others, unchanged | [Crypto](../Libraries/Crypto.md) |
| `Tls` | Encrypted connections, with OpenSSL | [TLS](../Libraries/Tls.md) |
| `OpenSSL` | TLS and cryptography, from others | [TLS](../Libraries/Tls.md#openssl) |
| `Brotli`, `Nghttp2`, `Psl` | Brotli compression, HTTP/2 and the list of public domain endings, from others | [Newlib](../Libraries/Newlib.md) |
| `Curl` | libcurl, and what `curl` consists of, from others | [curl](Applications.md#curl) |
| `FreeType`, `HarfBuzz`, `Png`, `Jpeg`, `Webp` | Fonts, text shaping and pictures, from others | [Graphics](../Libraries/Graphics.md) |
| `Http` | A client and a server for HTTP, for `browser`, `git`, `fetch` and `webserv` | [Http](../Libraries/Http.md) |
| `Crypto` | SHA-256 and ChaCha20, also in the kernel | [Crypto](../Libraries/Crypto.md) |
| `Ssh` | SSH and SFTP, for `ssh`, `scp` and `sshserv` | [SSH](../Libraries/Ssh.md) |
| `ServiceLog` | The log of an application in the background | [ServiceLog](../Libraries/README.md#the-log-of-a-service) |
| `ServiceLogin` | The password that the clients of a server need | [ServiceLogin](../Libraries/README.md#the-password-of-a-service) |
| `Associations` | Which application opens a file | [Associations](../Libraries/Associations.md) |
| `FileTools` | The menu for files, shortcuts, the properties of a disk, for Explore and Desktop | [FileTools](../Libraries/FileTools.md) |
| `FormFiles` | Reads `.form` files and `Resources.yaml`, and makes C++ from them, for `ApplicationBuilder` and Visual Dev | [FormFiles](../Libraries/FormFiles.md) |
| `BuildTools` | Runs compilers, for `ApplicationBuilder`, `ImageBuilder` and Visual Dev | [BuildTools](../Libraries/BuildTools.md) |
| `Debugger` | Debugs by the source, for Visual Dev and `mcpserv` | [Debugger](../Libraries/Debugger.md) |
| `StartupFile` | What runs when TightOS starts | [StartupFile](../Libraries/StartupFile.md) |
| `UI` | The whole screen, without forms | [UI](../Libraries/UI.md) |
| `TccRuntime` | `TCCRUNTIME.BXL`: what code of `tcc` calls. In TightOS, so that such applications run without the compilers | [TinyCC](../Libraries/TinyCC.md) |
| `SDK` | Not a library: what goes in `\Apps\VisualDev\Development` of TightOS, for applications that are made there | [The SDK](SDK.md) |

Those of the other repositories, in their `Source\Common`:

| Directory | What is in it | Page |
|---|---|---|
| `TightOS-Compilers`: `Binutils` | What the GNU assembler and linker share. `Original` is from others | [Binutils](../Libraries/Binutils.md) |
| `TightOS-Compilers`: `Gcc`, `Gmp` | The compiler, and what it calculates with. `Original` is from others, `Generated` was made by GCC. Not files of their own in TightOS | [GCC](../Libraries/GCC.md) |
| `TightOS-Clangd`: `Llvm` | What `clangd` consists of. `Original` is from others, `Generated` was made by LLVM. Only built with `Source\Apps\Clangd` there | [clangd](../Libraries/Clangd.md) |
| `TightOS-Games`: `Game` | What games need | [Game](../Libraries/Game.md) |
| `TightOS-Games`: `Game3D` | 3D objects | [Game3D](../Libraries/Game3D.md) |
| `TightOS-Games`: `Cards` | Card games for one player | [Cards](../Libraries/Cards.md) |

Each library is compiled in a directory of its own, so the names of its files never get in the way of those of an application.

## Tools

| Directory | What it is |
|---|---|
| `WindowsApi` | The functions of TightOS that `ApplicationBuilder` and `ImageBuilder` use, for Windows. The two themselves are in `Source\Apps` |
| `RunHyperV` | Starts TightOS in Hyper-V |
| `RunVirtualBox` | Starts TightOS in VirtualBox |
| `SendFile` | Sends a file over a serial port |
| `FileTransfer` | The client of `fileserv`: `App` with forms, `Cli` for the command line (`tft`), `Protocol` for both |
| `Bin` | All of them, built |
