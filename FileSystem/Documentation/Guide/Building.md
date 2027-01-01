# Building

TightOS is built on Windows 11, with native Windows tools, or [in TightOS](#in-tightos) itself. The same batch files do both.

## What you need

**The compilers and the assembler** belong in `C:\tOSBuildTools`, where the build looks for them, so nothing has to be set. Extract each
zip file to a directory with its own name:

| Directory in `C:\tOSBuildTools` | What it is | Override the place with |
|---|---|---|
| `x86_64-elf-tools-windows` | GCC 15.2 for `x86_64-elf` and its linker, from [i686-elf-tools](https://github.com/lordmilko/i686-elf-tools/releases): `x86_64-elf-tools-windows.zip`, 938 MB | `GCC_HOME` |
| `nasm-3.02-win64\nasm-3.02` | The assembler, [NASM 3.02](https://nasm.us) for win64 | `NASM_EXE`, the path of `nasm.exe` |
| `mingw-w64` | GCC 15.2 for Windows itself, which compiles the two [tools that build TightOS](#the-tools), from [WinLibs](https://github.com/brechtsanders/winlibs_mingw/releases): `winlibs-x86_64-posix-seh-gcc-15.2.0-mingw-w64ucrt-14.0.0-r7.zip`, 255 MB. The directory `mingw64` of the zip file is this one, so there is a `mingw-w64\bin\g++.exe` | `MINGW_HOME` |

**For WebKit** in `TightOS-Browser`, three more tools are kept there too. They only make source files from other files on Windows, a build of TightOS
does not need them:

| Directory in `C:\tOSBuildTools` | What it is |
|---|---|
| `cmake-4.5.2-windows-x86_64` | [CMake 4.5.2](https://github.com/Kitware/CMake/releases/tag/v4.5.2): `cmake-4.5.2-windows-x86_64.zip`, 57 MB |
| `rubyinstaller-3.4.13-1-x64` | [Ruby 3.4.13](https://github.com/oneclick/rubyinstaller2/releases/tag/RubyInstaller-3.4.13-1): `rubyinstaller-3.4.13-1-x64.7z`, 16 MB |
| `gperf-3.3` | [gperf 3.3](https://ftp.gnu.org/gnu/gperf/), which has no build for Windows: compiled from `gperf-3.3.tar.gz` with the GCC in `mingw-w64` |

`GCC_HOME`, `NASM_EXE` and `MINGW_HOME` are environment variables of Windows. Set them when the tools are somewhere else. The kernel and
the applications are 64-bit.

### On another computer

Everything that building needs is in the repositories or in `C:\tOSBuildTools`.

1. Copy `C:\tOSBuildTools`, to the same place. To compile, `x86_64-elf-tools-windows`, `nasm-3.02-win64` and `mingw-w64` are enough, and `Downloads`
   is only for [updating a library](#updating-a-library).
2. Put all the `TightOS-` repositories side by side in one directory, with a path of less than 100 characters, as some files are deep.
3. Build as usual. The first time, WebKit takes hours.

What happens on the way, and needs nothing from you:

- The builder lets `cc1.exe` and `cc1plus.exe` use 4 GB of memory instead of 2, which the largest files of WebKit need: it changes one bit in those
  two files the first time, also in a newly downloaded compiler. Without that, the build ends with `cc1plus.exe: out of memory`.

Outside the two places, a computer needs Windows, Git to get the repositories, and the .NET 10 SDK for the tools around the build (below).

### Updating a library

The build compiles sources that are in the repositories, with what the library's own scripts made. Only another version of a library needs more
tools, all in `C:\tOSBuildTools` too: `python311` (with mako, PyYAML and packaging), `msys64` (MSYS2, with bison, flex, make and Perl), CMake, Ruby,
gperf and Ninja (in `mingw-w64`). The `README.txt` of each library says how, and for WebKit `Config\regenerate.bat` does all of it.

**The [.NET 10 SDK](https://dotnet.microsoft.com/download/dotnet/10.0)** is only for the tools around it, like those that start a
virtual machine or copy files to it. Building TightOS does not need it. It needs `dotnet` in the `PATH`.

**To run it**, one of these:

- Hyper-V, in "Turn Windows features on or off".
- [Bochs 3.1](https://bochs.sourceforge.io/), in `C:\Program Files\Bochs-3.1`.

## The repositories

TightOS is in directories next to each other, and each can be built without the others, except that all of them need `TightOS-System`, and
`TightOS-Build` for the tools:

| Directory | What is in it |
|---|---|
| `TightOS-System` | The kernel, the drivers, the libraries with the C and C++ runtime, the desktop, the shell, the everyday applications and the tests |
| `TightOS-Build` | The batch files that make images, setups and virtual machines, the boot loaders in `Images`, the [tools for Windows](#the-tools) in `Tools`, and `Emulators` |
| `TightOS-Compilers` | [GCC](../Libraries/GCC.md), [binutils](../Libraries/Binutils.md), [NASM](../Libraries/Nasm.md) and [TinyCC](../Libraries/TinyCC.md) |
| `TightOS-Clangd` | [clangd](../Libraries/Clangd.md), with the parts of LLVM that it is made of |
| `TightOS-VisualDev` | [Visual Dev](VisualDev.md) and its project builder |
| `TightOS-Browser` | [The web browser](Browser.md) |
| `TightOS-7Zip` | [7-Zip](Applications.md#7-zip) |
| `TightOS-SQLStudio` | [SQL Studio](Applications.md#sql-studio) |
| `TightOS-Games` | The games, `demo3d` and `modelview`, with the libraries [Game](../Libraries/Game.md), [Game3D](../Libraries/Game3D.md) and [Cards](../Libraries/Cards.md) |

Get all of them into one directory:

```bat
git clone https://github.com/NTDLS/TightOS-System.git
git clone https://github.com/NTDLS/TightOS-Build.git
git clone https://github.com/NTDLS/TightOS-Compilers.git
git clone https://github.com/NTDLS/TightOS-Clangd.git
git clone https://github.com/NTDLS/TightOS-VisualDev.git
git clone https://github.com/NTDLS/TightOS-Browser.git
git clone https://github.com/NTDLS/TightOS-Games.git
git clone https://github.com/NTDLS/TightOS-7Zip.git
git clone https://github.com/NTDLS/TightOS-SQLStudio.git
```

Paths on these pages are those in `TightOS-System`, when they do not say another one. `Images`, `Tools`, `Emulators` and the batch files that make
images and setups or start a virtual machine are in `TightOS-Build`. How the others find it is in
[Applications in another directory](#applications-in-another-directory).

## Build everything

In `TightOS-Build`:

```bat
BuildEverything.bat
```

That builds the images and then the [setups](#setups-of-other-repositories) of the other repositories, which takes far longer the first time. For the images alone:

```bat
BuildImages.bat
```

That compiles the kernel and every application of `TightOS-System` and of the repositories next to it that have no directory `Setup`, and makes the images with all of them.
`Build.bat` in `TightOS-System` only compiles its kernel and applications. What is built, and the images:

| File | What it is |
|---|---|
| `FileSystem\KERNEL.BIN` | The kernel |
| `FileSystem\Apps\<Name>\<Name>.bxe` | Each application with forms |
| `FileSystem\Apps\*.bxe` | All others |
| `FileSystem\Services` | [Services](Programming.md#where-files-go): `<Name>.bxe`, or `<Name>\<Name>.bxe` |
| `FileSystem\boot\diskboot.bin`, `efiboot.bin` | The [boot loaders](../Kernel/Boot.md) for hard disks, for `install`: with a BIOS, and with UEFI |
| `Images\TightOS.iso` | The boot CD |
| `Images\TightOS.img` | The image for a USB stick, also a hard disk for a virtual machine |

It compiles several files at the same time, each shared file only once, and only what has changed since the last build, also when that
is a header. With `clean`, everything is compiled again. A `Build.bat` of a repository builds only that one, with the libraries, and does not make
images.

[clangd](../Libraries/Clangd.md) is not built with the rest, because it is larger than all of it. `Source\Apps\Clangd\Build.bat` in `TightOS-Clangd` builds it. If it is there and a library
has changed so that it could not start anymore, it is built again after the rest.

The first time, it also builds the [tools](#the-tools) that do all this.

## Release and Debug

```bat
BuildEverything.bat
BuildEverything.bat debug
```

Without `debug`, it is the *Release* build: the one to use, to install and to measure. `debug` is the one to look for errors in, with the lines and variables of everything:

| | Release | Debug |
|---|---|---|
| The code | Optimized with `-O2` | Not optimized, so every step of the debugger is the next line, and every variable has its value |
| Information for the debugger | None. Functions and call stacks still have names | Everywhere: [Visual Dev](VisualDev.md#debugging) steps from an application into `Forms` or another library, and [call stacks](McpServ.md) have lines, those of the kernel too |
| What is built | `FileSystem` of each repository | `Obj\Debug\FileSystem` of each repository |
| The images | `Images\TightOS.iso`, `Images\TightOS.img` | `Images\Debug\TightOS.iso`, `Images\Debug\TightOS.img` |

Both are kept next to each other, with objects of their own, so changing between them compiles nothing again. All batch files that build or start TightOS take `debug`, like
`BuildAndRunHyperV.bat debug`, `Source\Apps\Notepad\Build.bat debug` and `Source\Kernel\Build.bat debug`.

An application or a library of one build also runs on the disk of the other: copy only `FORMS.BXL` of *Debug* to a system of *Release*, for example, to step into `Forms` there.

Some things are the same in both, and optimized: the libraries that are linked into applications, like `libstdc++` and those of GCC and LLVM, the compilers themselves, and the
files with `#pragma GCC optimize`, which draw, encrypt or calculate hashes. The images of *Debug* have what only *Release* makes, like clangd.

## The batch files

| File | What it does |
|---|---|
| `Build.bat [debug] [clean]`, in `TightOS-System` | Builds the kernel and the applications of `TightOS-System`. No images |
| `BuildImages.bat [debug] [clean]` | Builds `TightOS-System` and all repositories next to it, except those with [a setup](#setups-of-other-repositories), and makes the images |
| `BuildEverything.bat [debug] [clean]` | `BuildImages.bat`, and then the [setups](#setups-of-other-repositories). With `debug`, only the images |
| `BuildSetups.bat [clean]` | Builds `TightOS-System` and every repository with a [setup](#setups-of-other-repositories), and makes the setups |
| `ImageEverything.bat [debug]` | Makes the images with all of them from what is built already, and compiles nothing: build what you changed first. After changing what a shared library offers, use `BuildImages.bat`, so that no application is left with the old one |
| `BuildTools.bat [builders]` | Builds the [tools for Windows](#the-tools) into `Tools\Bin`. With `builders`, only `ApplicationBuilder`, `ImageBuilder` and `package`. The others only do this when a tool is missing: run it again after changing one, or one of the libraries `BuildTools`, `CodeTools`, `FormFiles` and `Text`, or for `package` `Setup` and `Zip` |
| `BuildProject.bat <file> [options]` | Builds a [project or a solution](#the-project-of-an-application), in the configuration that you want, like `vdbuild` in TightOS |
| `BuildAndRunHyperV.bat [debug]` | Builds the images and starts them in Hyper-V |
| `BuildAndChangeHyperVCD.bat [debug]` | Builds the images and puts the new CD in the running Hyper-V machine |
| `BuildAndRunVirtualBox.bat [debug]` | Builds the images and starts them in VirtualBox |
| `BuildAndRunBOCHS.bat [debug]` | Builds the images and starts them in Bochs |
| `SendFile.bat <file> [port]` | Sends a file to TightOS over a serial port |
| `Source\Apps\<Name>\Build.bat`<br>`Source\TestApps\<Name>\Build.bat` | Builds only that application, or what `BuildProject.bat` could with the same options. Not the images |
| `Source\Kernel\Build.bat [debug]` | Builds only the kernel and its drivers. Not the images |
| `Images\Build.bat [debug]` | Makes only the images, from the directory `FileSystem`. Also with [other repositories](#images-with-several-repositories) |
| `Emulators\HyperV\Run.bat [--debug]` | Starts Hyper-V without building |
| `Emulators\VirtualBox\Run.bat [--debug]` | Starts VirtualBox without building |

## The directory FileSystem

`FileSystem` is the disk of TightOS: both images get everything in it, at the same place. A file that you put there is on the disks after
the next build.

| In `FileSystem` | On TightOS | What it is |
|---|---|---|
| `KERNEL.BIN` | `\KERNEL.BIN` | The kernel. Built, not in git |
| `Apps` | `\Apps` | The applications, built, and in git what they start with, like the [shortcuts of Desktop](Desktop.md): see [Where files go](Programming.md#where-files-go). `Build.bat` deletes applications that have no source any more |
| `Services` | `\Services` | The same for what runs in the background, like `sshserv` |
| `System\Libraries` | `\System\Libraries` | The [libraries](../Kernel/Libraries.md) that applications share. Built, not in git |
| `boot` | `\boot` | The boot loaders for hard disks. Built, not in git |
| `System\Kernel.sym` | `\System\Kernel.sym` | The [names and lines](../Kernel/Diagnostics.md#the-blue-screen) of the kernel, for finding errors. Built together with it, not in git |
| `System\Drivers` | `\System\Drivers` | The [drivers](../Kernel/Drivers.md) that the kernel loads. Built together with it, not in git |
| `System\Icons` | `\System\Icons` | [A package of icons](../Libraries/Imaging.md#the-icon-package) to choose from, and those of files |
| `System\Themes` | `\System\Themes` | [The themes](Themes.md): the colors of all forms |
| `System\Fonts` | `\System\Fonts` | [Fonts](../Libraries/Fonts.md) |
| `System\Associations.yaml` | `\System\Associations.yaml` | [Which application opens which file](../Libraries/Associations.md) |
| `System\Preferences.yaml` | `\System\Preferences.yaml` | [The settings that all applications share](../API/Preferences.md) |
| `System\Network.yaml` | `\System\Network.yaml` | [Where the system gets its address](Network.md) |
| `System\TrustedRoots.pem` | `\System\TrustedRoots.pem` | [Who may sign certificates](../Libraries/Tls.md#the-trusted-roots) |
| `System\Startup.yaml` | `\System\Startup.yaml` | [What runs at the start](Shell.md#startupyaml) |

Names are letters, digits, `_`, `-`, `+` and dots, up to 219 characters.

## The project of an application

Each application has a project file of [Visual Dev](VisualDev.md#the-project-file), like `Source\Apps\Notepad\Notepad.vdproj`. It says which libraries it uses, how it is
compiled and where it goes. The build on Windows, `Build.bat` in TightOS, Visual Dev and [`vdbuild`](VisualDev.md#vdbuild) all read it:

```json
{
  "name": "Notepad",
  "system": true,
  "compiler": {
    "standard": "gnu++98",
    "warnings": false
  },
  "linker": {
    "libraries": ["Forms", "Imaging", "Fonts"]
  },
  "configurations": [
    {
      "name": "Debug",
      "output": "../../../Obj/Debug/FileSystem/Apps/Notepad/Notepad.bxe",
      "optimize": "none",
      "debug": true
    },
    {
      "name": "Release",
      "output": "../../../FileSystem/Apps/Notepad/Notepad.bxe",
      "optimize": "speed",
      "debug": false
    }
  ]
}
```

| Name | Meaning |
|---|---|
| `name` | The name of the application. The file and the directory have it too, with the same capitals |
| `system` | Always `true` for what is built like TightOS: with the headers, the options and the libraries of its source, and with `ApplicationMain()`. A project without it uses the [SDK](SDK.md), and is built in TightOS |
| `libraries` | The libraries that it uses: directories of `Source\Common` |
| `optimize` | `speed` is `-O2`, and `none` is best for the debugger. Libraries follow the [build](#release-and-debug), not the project |
| `output` | *Release* is what goes on the disk: `FileSystem\Apps\Notepad\Notepad.bxe`, or `FileSystem\Apps\Notepad.bxe` for an application without forms. *Debug* goes to the same place in `Obj\Debug\FileSystem`. To move an application, change both: the build stops when they are not the same place |

There is no list of source files. All that are in its directory are compiled, except what [`ignore` and `exclude`](VisualDev.md#the-project-file) say.

`Build.bat` next to it only passes the project on:

```bat
@ECHO OFF
CALL "%~dp0..\..\Common\BuildApplication.bat" "%~dp0Notepad.vdproj" %*
```

The applications are in solutions, which Visual Dev opens and `BuildProject.bat` builds:

| Solution | What is in it |
|---|---|
| `Source\Apps\Apps.vdsln` | The applications of `TightOS-System` |
| `Source\TestApps\TestApps.vdsln` | Those that test TightOS |
| `Source\Apps\Games.vdsln` in `TightOS-Games` | The games |
| `Source\Apps\VisualDev\VisualDev.vdsln` in `TightOS-VisualDev` | Visual Dev and `vdbuild` |

```bat
BuildProject.bat Source\Apps\Apps.vdsln
BuildProject.bat Source\Apps\Notepad\Notepad.vdproj debug /define TEST=1
```

| Option | What it does |
|---|---|
| `debug` | The [Debug build](#release-and-debug) of the projects and all libraries. Without it, *Release* |
| `/configuration <name>` | The same with *Debug*, or another configuration of the project |
| `/rebuild` | Compiles everything of these projects again |
| `/optimize <none, speed or size>` | Instead of what the project says. The next build without it compiles everything again |
| `/debug on` | With information for the debugger |
| `/define <NAME[=value]>` | More than one is possible |
| `/option <option>` | For the compiler, like `-Wextra`. More than one is possible |

The full build finds the applications by their `Build.bat`. A new application also has to be in the solution to be displayed in Visual Dev.

In TightOS, Visual Dev and `vdbuild` link with the libraries that TightOS runs with, and only compile the application. For the libraries they make only the source of their forms and resources, which their headers
include. `Build.bat` compiles the libraries too, so use that one after a change in `Source\Common`.

Applications from others with an [`Application.txt`](../Libraries/README.md#sources-in-several-directories), like those of `TightOS-Compilers`, have no project. Their `Build.bat` has the directory, the
name and the libraries: `BuildApplication.bat "%~dp0" Ar Binutils Newlib`.

| To use | Add | Page |
|---|---|---|
| Forms and controls | `Forms Imaging` | [Forms](../Forms/README.md) |
| Other fonts | `Forms Imaging Fonts` | [Fonts](../Libraries/Fonts.md) |
| Reading pictures, without forms | `Imaging` | [Imaging](../Libraries/Imaging.md) |
| Saving pictures | `Imaging ImageWriter Zip Zlib` | [Imaging](../Libraries/Imaging.md#saving) |
| WAV files | `Sound` | [Sound](../Libraries/Sound.md) |
| JSON, YAML, XML | `Text` | [Text](../Libraries/Text.md) |
| Zip files | `Zip Zlib` | [Zip](../Libraries/Zip.md) |
| Databases | `SQLite` | [SQLite](../Libraries/SQLite.md) |
| The Trash Bin | `Trash` | [Trash Bin](../API/Trash.md) |
| Encrypted connections, HTTPS | `Tls` | [TLS](../Libraries/Tls.md) |
| Games | `Forms Imaging Game` | [Game](../Libraries/Game.md) |
| 3D objects | `Forms Imaging Game Game3D` | [Game3D](../Libraries/Game3D.md) |
| Card games | `Forms Imaging Game Cards` | [Cards](../Libraries/Cards.md) |
| Messages over TCP | `Packets SHA1` | [Packets](../Libraries/Packets.md) |
| SHA1 | `SHA1` | [Hashes](../Libraries/Hashes.md) |
| Cryptography | `TweetNaCl Crypto` | [Crypto](../Libraries/Crypto.md) |
| Commands and files on another system | `Ssh Text TweetNaCl Crypto` | [SSH](../Libraries/Ssh.md) |
| "Open with" | `Forms Imaging Text Associations` | [Associations](../Libraries/Associations.md) |
| The menu for files, shortcuts | `Forms Imaging Text Associations FileTools` | [FileTools](../Libraries/FileTools.md) |
| What runs at the start | `Text StartupFile` | [StartupFile](../Libraries/StartupFile.md) |
| The whole screen, without forms | `UI` | [UI](../Libraries/UI.md) |

Every application uses `TIGHTOS.BXL`, which is `Source\Common` itself with `Source\Common\Application\API`, without naming it.

The application only has its own code. The libraries are [shared](../Kernel/Libraries.md): each is a file in `FileSystem\System\Libraries`, like
`FORMS.BXL`, that the kernel loads once for all processes.

The shell does not wait for an application that uses `Forms` when it is on the desktop.

## Forms, pictures and icons

A directory `Source` of an application, and that of a library, can also have these. The build makes C++ from them first, like [Visual Dev](VisualDev.md) does for its projects:

| File | What the build makes |
|---|---|
| `Resources.yaml` | `Resources.h` and `Resources.cpp`, with the pictures, strings and other files that are [compiled into the application](Resources.md), and its icon |
| `MainForm.form` | `MainFormDesign.h` and `MainFormDesign.cpp`, with the class from which [`MainForm`](Forms.md) inherits |
| `Icons\*.png` | Nothing: these are the icons that the two others name. Each application has its own copies, so a build never looks in `System\Icons` |

What is made is not in git, and is only written when it changes. A mistake in one of the files is an error of the build, with its line. In the sources of TightOS the
headers are included as `"Common/Forms/Forms.h"`, which is the only difference from a project of Visual Dev.

[FormFiles](../Libraries/FormFiles.md) makes the C++, for `ApplicationBuilder`, Visual Dev and `vdbuild`. After a change of it, run `BuildTools.bat builders`: the build on Windows uses it too.

## Applications in another directory

An application does not have to be in the directory of TightOS. It can be in any other one, for example in a git repository of its own, as long as that has the
same directories:

| In the other directory | What it is |
|---|---|
| `Source\Apps\<Name>` | The applications, each with a [project](#the-project-of-an-application) and a `Build.bat` that are no different. `Source\TestApps\<Name>` works too |
| `Source\Common\<Name>` | Libraries of its own, if there are any. The applications name them like the others. The name must be a new one |
| `Source\Common\BuildApplication.bat` | Passes everything on to TightOS, see below |
| `Build.bat` | Builds all of it, like the one of `TightOS-Games`. `BuildImages.bat` includes the directories that have it, and a name that starts with `TightOS-`, but [not those with a `Setup`](#setups-of-other-repositories) |
| `FileSystem` | Its part of the disk, see below |

```bat
@ECHO OFF
REM Passes an application on to TightOS, which builds it. TightOS is where TIGHTOS_SYSTEM says, or else in the directory TightOS-System next to this one.
SETLOCAL
IF NOT DEFINED TIGHTOS_SYSTEM SET TIGHTOS_SYSTEM=%~dp0..\..\..\TightOS-System
IF NOT EXIST "%TIGHTOS_SYSTEM%\Source\Common\BuildApplication.bat" (
	ECHO TightOS is not in %TIGHTOS_SYSTEM%. Set TIGHTOS_SYSTEM to its directory.
	EXIT /B 1
)
CALL "%TIGHTOS_SYSTEM%\Source\Common\BuildApplication.bat" %*
```

`"Common/Forms/Forms.h"` is found in its own `Source` first, and then in that of TightOS. A header in its `Source\Common` can use one of TightOS as if they were next to
each other, with `"../Forms/Forms.h"`.

What is built goes to the `FileSystem` of the other directory, and nothing changes in that of TightOS. It is made if it is not there, and it is
[like that of TightOS](#the-directory-filesystem), but only with its own part. For a game:

| In its `FileSystem` | What it is |
|---|---|
| `Apps\Chess\Chess.bxe` | The application. Built |
| `System\Libraries\CARDS.BXL` | A library of its own. Built |
| `Apps\ModelView\Duck.obj` | What an application starts with, and the user can change. Pictures and sounds are [in the application](Resources.md) instead |
| `Apps\Explore\TaskMenu\Games\Chess.lnk` | Its shortcut in the menu |

The same goes for what `copy` in a `Library.txt` or `Application.txt` copies. The objects are in `Obj` of TightOS.

**The SDK is not in `FileSystem`.** What goes to a directory `Development`, by a `copy`, `archive` or `output` line, is written to `Development` next to
`FileSystem`: the headers, what is linked into applications, and the compilers. No image has it. The setup of Visual Dev installs it in
`\Apps\VisualDev\Development`.

### Images with several repositories

`Images\Build.bat` combines the `FileSystem` of TightOS with those of the directories that it gets:

```bat
Images\Build.bat ..\MyRepository ..\AnotherOne
```

Directories that are in several of them become one, like `Apps`. A file can only be in one of them: the build fails and says which two there are. It also fails when an
application of any of them has not been built. Without directories, the images have TightOS alone. `BuildImages.bat` names all repositories next to it that have no directory `Setup`.

With `debug` as the first word, a file in `Obj\Debug\FileSystem` of a repository takes the place of the same one in its `FileSystem`.

## Setups of other repositories

A repository with a directory `Setup` is not part of TightOS as it is installed. `BuildImages.bat` and `ImageEverything.bat` leave it out, and its own
`Build.bat` makes a [setup](../Libraries/Setup.md) of it. Nothing else lists these repositories: a new one only needs the directory.

```bat
BuildSetups.bat
```

A setup takes files of TightOS, like the SDK and `SetupStub`, so TightOS is built first. `BuildSetups.bat` does that, and then each `Build.bat`. `BuildEverything.bat` makes the images too.

| In `Setup` | What it is |
|---|---|
| `{Name}.setup` | A [setup script](../Libraries/Setup.md#the-script). After a Release build it is compiled to `Setup\Output\{Name}-Setup.bxe` |
| `Needs.txt` | What the build does too, one on each line, from the directory with the repositories: another repository, or the `Build.bat` of an application that no general build has |

Without a `.setup` file the repository is only left out: another one packages it, like `TightOS-Compilers` and `TightOS-Clangd` with Visual Dev.

| Repository | Its `Build.bat` makes |
|---|---|
| `TightOS-VisualDev` | `VisualDev-Setup.bxe`: Visual Dev, the compilers, clangd and [the SDK](SDK.md). It needs `TightOS-Compilers`, `TightOS-Games` and `TightOS-Clangd` |
| `TightOS-Browser` | `Browser-Setup.bxe`: the [web browser](Browser.md) |
| `TightOS-Games` | `Games-Setup.bxe`: the [games](Applications.md#games), `modelview` and their libraries |
| `TightOS-7Zip` | `7Zip-Setup.bxe`: [7-Zip](Applications.md#7-zip) |
| `TightOS-SQLStudio` | `SQLStudio-Setup.bxe`: [SQL Studio](Applications.md#sql-studio) |

Copy the setup to TightOS, for example with `tft`, and run it.

**Libraries of an installable application** go next to it in the setup, not to `System\Libraries`, like `BINUTILS.BXL` of the compilers: the kernel looks for
a library next to the application, and then in `System\Libraries` of the directories above it. A library that other applications need when they run, like
`TCCRUNTIME.BXL` for what `tcc` made, belongs in TightOS-System.

## How it works

`BuildApplication.bat` gives the application to `Tools\Bin\ApplicationBuilder.exe`. In a full build, each `Build.bat` only adds its application to a list
(the file in `BUILD_LIST`), and they are built together.

The objects are in the directory `Obj`, and those of [Debug](#release-and-debug) in `Obj\Debug`. Both can always be deleted. Next to each object is a list of the headers it was made from and the
command that made it. It is compiled again when one of them has changed, or when a new header takes the place of one because its directory is searched earlier.

Every directory of `Source\Common` with sources is a library, also in [another directory](#applications-in-another-directory), and the build always makes all of them, except those that are
[on demand](../Libraries/README.md#sources-in-several-directories). Which library uses which comes from what
their objects need and have, so they are linked in the right order. Two libraries that use each other are an error.

A *Release* build also compares what applications are built against, in each library of TightOS, with its record in `Source\Abi`, see
[Compatibility](../Kernel/Compatibility.md#the-check-of-the-build).

Applications and libraries are linked with `Source\Common\Application\link.ld`. The linker writes the finished ELF file, `.bxe` or `.BXL`: see
[Libraries](../Kernel/Libraries.md) for what is in it. An application starts with the code in `Source\Common\Application\Start.asm`, which calls
`ApplicationMain()`.

The compiler settings are in `Source\Common\Toolchain.bat`:

| Setting | Meaning |
|---|---|
| `-std=gnu++98` | C++98, with the extensions of GCC |
| `-ffreestanding -nostdlib -fno-builtin` | No standard library. [What there is instead](../API/Text.md) |
| `-fno-rtti -fno-exceptions` | No `dynamic_cast`, `typeid`, `try` or `throw` |
| `RELEASE_FLAGS` | For the kernel, the drivers and the libraries in *Release*. `-O2`, without what is not safe in a kernel: `-fno-strict-aliasing`, `-fwrapv` and `-fno-delete-null-pointer-checks`. `-fno-omit-frame-pointer` is for call stacks, which go from one function to the next with that register. Applications have it too, and are optimized as [their projects](#the-project-of-an-application) say |
| `DEBUG_FLAGS` | The same for *Debug*: `-O0 -g` |
| `-finline` | Only for files with `#pragma GCC optimize` in *Debug*: without it, they still call every small function |
| `C_FLAGS` | For `.c` files, which are only from others: zlib, SQLite, OpenSSL, newlib, binutils, TinyCC and GCC. They find the headers of [CRuntime](../Libraries/CRuntime.md), or those of [Newlib](../Libraries/Newlib.md) if they use that |
| `KERNEL_C_FLAGS` | For the `.c` files of the kernel, which are those of uACPI |
| `-m64`, `LDFLAGS`, `NASMFLAGS` | 64-bit code, for the kernel and the applications |
| `LIBRARY_FLAGS` | Only for applications and libraries. `-fpie`: code that works at every address, because the kernel decides where a library goes. `-fno-plt -mno-direct-extern-access`: what is in a library is found through a [table](../Kernel/Libraries.md). `-fno-asynchronous-unwind-tables`: only code that uses exceptions has tables for them |
| `KERNEL_CFLAGS` | What the kernel has on top of that. `-mno-red-zone` because interrupts use the same stack, and `-mgeneral-regs-only` because the FPU and SSE registers belong to the applications |

The kernel has its own objects of `Source\Common`, in `Obj\KernelCommon`. `KERNEL` is defined in them: `float` and `double` do not work there.

`Toolchain.bat` is one of the files that make everything compile again when it changes.

## The tools

These two build TightOS. They are applications of TightOS, in `Source\Apps`, and `BuildTools.bat` makes them for Windows from the same source:

| Tool | What it does |
|---|---|
| `ApplicationBuilder <directory> <list> [--all] [--clean] [--debug]` | Compiles and links the applications in the list, which has their projects and solutions, and all libraries. The kernel is in the list too, and brings its [drivers](../Kernel/Drivers.md#the-build) |
| `ImageBuilder cd <iso> <directory>...` | Makes the CD |
| `ImageBuilder usb <img> <MB> <directory>...` | Makes the USB image, with the [Simple File System](../Kernel/SFS-Format.md). With `--over <directory>...` at the end, as for the CD, files of these take the place of the same ones |
| `ImageBuilder efi <file> <loader>` | Makes the partition for UEFI, `efiboot.bin` |
| `ImageBuilder bochs <img> <cylinders> <heads> <sectors>` | Makes an empty disk for Bochs |

`Tools\WindowsApi` has the functions of the [API](../API/README.md) that they use, for Windows: `Api.cpp` has those functions, and `Host.cpp` what they need of Windows. If one of the tools uses another
function of the API, the linker says that it is missing, and it belongs there too.

`package` is made the same way, from the application and the parts of the libraries `Setup`, `Zip`, `Zlib` and `Text` that compiling needs, with
`Package.cpp` of `Tools\WindowsApi` for what only it needs. TightOS is not built with it: it [makes setups](../Libraries/Setup.md).

The others are only for Windows, in C#, in `Tools\TOSTools.slnx`:

| Tool | What it does |
|---|---|
| `RunHyperV <directory> [options]` | Starts the virtual machine, see [Running](Running.md#hyper-v) |
| `RunVirtualBox <directory> [options]` | The same in VirtualBox, see [Running](Running.md#virtualbox) |
| `SendFile <file> [port]` | Sends a file over a serial port |
| `tft [options] <command>` | Files over the network, from the command line |
| `FileTransfer` | The same, with forms |

## In TightOS

TightOS builds itself: the kernel, all applications and libraries, the boot loaders, both images and the setups. The shell runs the same
[batch files](BatchFiles.md). `applicationbuilder`, `imagebuilder` and `package` come with TightOS. The compilers `gcc`, `ld` and `nasm` come with
`VisualDev-Setup.bxe`, see [setups](#setups-of-other-repositories): install it first.

1. [Install](Installing.md#on-a-hard-disk) TightOS on a hard disk with 2.5 GB or more. The USB image has no room for the source.
2. Get the source of all repositories, next to each other, with [`git clone`](Applications.md#git), or with [`tft`](Applications.md#the-network) from the PC.
3. Build it:

```bat
cd \TightOS\TightOS-Build
BuildEverything.bat
```

`BuildEverything.bat` builds TightOS and makes the images, and then the setups, with clangd and the Browser: those take far longer. `BuildImages.bat` stops before them.
When the memory is not enough for the files that are compiled at once, those files are compiled one at a time at the end.

With 22 CPUs and 24 GB, the compilers and clangd of the VisualDev setup took about 70 minutes, and the build used up to 20 GB of memory.
The sources of all repositories and everything built from them took about 5 GB of disk space.

`Source\Apps\<Name>\Build.bat` builds one application here too. The results are in the `FileSystem` of the source, not on the disk that TightOS runs from.
To use an application, copy it to its directory in `\Apps`. After a new Major version of TightOS, [install](Installing.md) from the new image instead.

| Measured in a virtual machine with 12 CPUs and 8 GB | Time |
|---|---|
| Everything, for the first time | 8 minutes. Most of it is GCC |
| Everything again, when nothing has changed: it links all files each time | 30 s |
| The shell with the libraries, from a source without GCC, binutils and the C++ library | 65 s |
| The shell again | 1.6 s |
| The kernel | 2.4 s |

One process compiles on each CPU, and the largest files of GCC need several hundred MB each: with less memory, use fewer CPUs.

The files are the same as those of the PC, byte for byte, with these exceptions:

| File | Difference |
|---|---|
| `NEWLIB.BXL`, `CLibTest.bxe` | The compiler in TightOS knows that all functions of C99 are there. It uses an instruction for `lrintl()` and `llrintl()`, and calculates `cargl()` of a constant itself. The results are the same |
| `Clangd.bxe`, `Cc1.bxe`, `Cc1plus.bxe`, `NEWLIB.BXL`, `SCINTILLA.BXL` | In 8 of 6,000 files, the compiler has chosen other instructions for the same thing. That of the PC is a 32-bit application, and as a 64-bit one it makes the same as TightOS |
| These, `CLibTest.bxe`, `ThreadTest.bxe`, `Gcc.bxe` and `G++.bxe` | They have no debug information of `libgcc.a`, because the one in `\Apps\VisualDev\Development\Libraries` has none |

`ApplicationBuilder` and `ImageBuilder` are [the same](#the-tools) on both. `Tools`, `BuildTools.bat` and the batch files that start an emulator are only for Windows.

## Settings

| Variable | Used by | Meaning |
|---|---|---|
| `GCC_HOME` | `Toolchain.bat` | Where the compiler is |
| `NASM_EXE` | `Toolchain.bat` | The assembler |
| `MINGW_HOME` | `Toolchain.bat` | Where the compiler for Windows is, for `BuildTools.bat` |
| `TIGHTOS_SYSTEM` | `TightOS-Build` and the other repositories | Where TightOS is, when it is not the directory `TightOS-System` next to them |
| `TIGHTOS_BUILD` | `TightOS-System` | Where the tools are made, when it is not the directory `TightOS-Build` next to it |
| `USB_SIZE` | `Images\Build.bat` | The size of the USB image in MB, 512 if not set, and at least 640 for *Debug* |
| `BUILD_LIST` | `Build.bat` | Only for itself. Do not set it |

## When it fails

| What you see | What it means |
|---|---|
| The compiler or `nasm.exe` is not found | Compare the directories with [the table above](#what-you-need), or set `GCC_HOME` and `NASM_EXE` |
| `mingw-w64 is missing` | The same, or set `MINGW_HOME` |
| `The .NET 10 SDK is missing` | Install it, and open a new command prompt |
| `*** BUILD FAILED *** Close the tool first if it is running` | FileTransfer, or another tool, is open |
| `<Name> has not been built yet` | The name of the `.vdproj` file is not that of the application, or the `output` of its *Release* is not in `FileSystem\Apps` or `FileSystem\Services` |
| `Warning: the CD does not have this file` | Its name has a space or another character that is not a letter, a digit, `_`, `-`, `+` or a dot. The CD is made without it, or without the whole directory. The USB image has it |
| `The image can only have one ...` | Two [repositories](#images-with-several-repositories) have the same file in `FileSystem` |
| `The name is not valid on the USB stick` | A name in `FileSystem` has characters that are not ASCII. Spaces are fine, up to 95 characters |
| `This change to <Name> breaks applications that are already built`, `<Name> has something new` | A library of TightOS changed, and `Version.h` does not say so: see [Compatibility](../Kernel/Compatibility.md#the-check-of-the-build) |
| `Two files make the same object` | Two sources in one directory only differ in their extension |
| `undefined reference to ...` for something of a library | It is not in the `libraries` of the [project](#the-project-of-an-application) |
| The image can not be written | Bochs keeps the CD image open: close it |
