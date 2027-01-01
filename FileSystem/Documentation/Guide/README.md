# TightOS developer guide

TightOS is an operating system for the PC, written in C++ and assembly. It needs a 64-bit processor: the kernel and the applications are 64-bit. It has its own boot loader, kernel and file system, runs
applications in user mode on every CPU, and has TCP/IP and a desktop with forms. It started as a way to reverse SHA1 hashes on bare metal,
without the overhead of an operating system. Pre-emptive scheduling turned out to be better than expected.

This guide is for writing applications for it, and for changing it.

## Where to start

| You want to | Read |
|---|---|
| Write an application with forms | [Building](Building.md), [Running](Running.md), [Your first app](FirstApp.md), then [Forms](../Forms/README.md) and [Controls](../Controls/README.md) |
| Write an application in TightOS itself | [Visual Dev](VisualDev.md), and [the SDK](SDK.md) for the command line |
| Write an application for the command line | [Building](Building.md), [Running](Running.md), [Your first app](FirstApp.md#an-application-for-the-command-line), then the [API](../API/README.md) |
| Put TightOS on a PC | [Installing](Installing.md) |
| Change the kernel | [Building](Building.md), then [Kernel](../Kernel/README.md) |

Everything about the kernel can be skipped when writing an application.

## Contents

### Guide

| Page | What is in it |
|---|---|
| [Building](Building.md) | The tools, the batch files, the directory `FileSystem` |
| [Installing](Installing.md) | Virtual machines, a USB stick, a hard disk, the drive letters |
| [Running and debugging](Running.md) | Emulators, the log, crashes, putting a new application in a running TightOS |
| [Your first app](FirstApp.md) | Step by step: an application with a form, and one for the command line |
| [The SDK](SDK.md) | Applications made in TightOS, in `C:\Apps\VisualDev\Development` |
| [McpServ](McpServ.md) | A language model debugs TightOS and develops for it, over the network |
| [McpTips](McpTips.md) | What a language model should know before it starts, like how to make a test machine with the server on |
| [Visual Dev](VisualDev.md) | Writes, builds and runs them, with projects and the keys of Visual C++ 6.0 |
| [Forms](Forms.md) | A form as a file, from which Visual Dev makes the code |
| [Resources](Resources.md) | Pictures, strings and other files in the application itself, and its icon |
| [Programming for TightOS](Programming.md) | What every application has to know: the compiler, memory, limits, paths |
| [Code style](CodeStyle.md) | Names, files and comments |
| [The shell](Shell.md) | All commands, variables, `Startup.yaml` |
| [Batch files](BatchFiles.md) | `.bat` files: `if`, `for`, `call`, and what is different from Windows |
| [Setting up the network](Network.md) | A fixed address, the gateway and the DNS servers |
| [Desktop](Desktop.md) | The desktop, its shortcuts, its menu and the preferences |
| [Themes](Themes.md) | The colors of all forms: light, dark, or your own |
| [Items in the context menus](ContextMenus.md) | How an application adds items to the menus for files |
| [Setups](../Libraries/Setup.md) | How an application is packaged, installed and removed |
| [Applications](Applications.md) | Every application that comes with TightOS, and what its source displays |
| [Source map](SourceMap.md) | What is in each directory |

### [Forms](../Forms/README.md)

| Page | What is in it |
|---|---|
| [Application](../Forms/Application.md) | Running the application, long work |
| [Form](../Forms/Form.md) | Its frame, size, state and events |
| [Events](../Forms/Events.md) | `Component` and `EventHandler` |
| [Layout](../Forms/Layout.md) | Positions and anchors |
| [Dialogs](../Forms/Dialogs.md) | `MessageBox`, `InputBox`, the file dialogs, and your own |
| [Painter](../Forms/Painter.md) | Drawing, icons, and all colors |
| [Custom controls](../Forms/CustomControls.md) | A control of your own |
| [FormDescription](../Forms/FormDescription.md) | A form as text |
| [Drag and drop](../Forms/DragAndDrop.md) | Inside a form, and files to other applications |
| [How it works](../Forms/Design.md) | The design, down to the kernel |

### [Controls](../Controls/README.md)

[Control](../Controls/Control.md), [Button](../Controls/Button.md), [CheckBox](../Controls/CheckBox.md),
[ColorPicker](../Controls/ColorPicker.md), [ComboBox](../Controls/ComboBox.md), [ConsoleView](../Controls/ConsoleView.md), [DataGrid](../Controls/DataGrid.md),
[ImageBox](../Controls/ImageBox.md), [Label](../Controls/Label.md), [LineChart](../Controls/LineChart.md), [ListBox](../Controls/ListBox.md), [ListView](../Controls/ListView.md), [Menus](../Controls/Menu.md), [Panel](../Controls/Panel.md), [PathBar](../Controls/PathBar.md),
[Picture](../Controls/Picture.md), [ProgressBar](../Controls/ProgressBar.md), [RadioButton](../Controls/RadioButton.md), [ScintillaEditor](../Controls/ScintillaEditor.md), [ScrollBar](../Controls/ScrollBar.md),
[SelectionBox](../Controls/SelectionBox.md),
[Slider](../Controls/Slider.md), [Splitter](../Controls/Splitter.md), [StatusBar](../Controls/StatusBar.md), [TabStrip](../Controls/TabStrip.md), [TextBox](../Controls/TextBox.md), [TextEditor](../Controls/TextEditor.md),
[Timer](../Controls/Timer.md), [ToolBar](../Controls/ToolBar.md), [TreeList](../Controls/TreeList.md), [TreeView](../Controls/TreeView.md)

### [API reference](../API/README.md)

| Page | What is in it |
|---|---|
| [Console](../API/Console.md) | Text on the screen, `printf()` |
| [Keyboard](../API/Keyboard.md), [Mouse](../API/Mouse.md) | Input without forms |
| [Files](../API/Files.md), [Disks](../API/Disks.md) | `File`, `FileSystem`, the physical disks |
| [Applications](../API/Applications.md) | Arguments, starting other applications, variables, paths |
| [Threads](../API/Threads.md) | Threads, `Mutex`, `Event`, atomic functions |
| [Settings](../API/Settings.md), [Preferences](../API/Preferences.md) | What one application keeps, and what all applications share |
| [Theme](../API/Theme.md) | The colors that all applications share |
| [Clipboard](../API/Clipboard.md) | Copying and pasting text, files and pictures |
| [Memory and system](../API/System.md) | The heap, `Exit()`, the memory of the PC |
| [Sound](../API/Sound.md) | Playing samples, and the volume |
| [Time](../API/Time.md) | The clock and waiting |
| [Network](../API/Network.md) | TCP, UDP, names, ping |
| [Trash Bin](../API/Trash.md) | Deleted files that can be restored |
| [Serial ports](../API/SerialPort.md) | COM1 and COM2 |
| [Graphics](../API/Graphics.md) | The whole screen, without forms |
| [Desktop and forms](../API/Desktop.md) | What the Forms library is built on |
| [Remote screen](../API/RemoteScreen.md) | The picture, the keys and the mouse for a server like `rdpserv` |
| [Drive server](../API/DriveServer.md) | A drive letter that an application answers for |
| [Debugging](../API/Debugging.md) | Stopping another process and looking into it |
| [Looking into the system](../API/Diagnostics.md) | The log of the kernel, crashes, threads, memory and hardware |
| [Text and numbers](../API/Text.md) | Strings, formatting, math |
| [System calls](../API/SystemCalls.md) | All of them, with their structures |

### [Libraries](../Libraries/README.md)

| Page | What is in it |
|---|---|
| [Imaging](../Libraries/Imaging.md) | PNG, JPEG and BMP pictures, icons, saving |
| [Fonts](../Libraries/Fonts.md) | TrueType fonts |
| [Sound](../Libraries/Sound.md) | WAV files, and sounds for games |
| [Text](../Libraries/Text.md) | JSON, YAML and XML |
| [Zip](../Libraries/Zip.md) | Zip files |
| [SQLite](../Libraries/SQLite.md) | Databases in a file, with SQL |
| [Game](../Libraries/Game.md) | What games need: frames, held keys, sprites, several CPUs |
| [Cards](../Libraries/Cards.md) | Card games for one player |
| [Game3D](../Libraries/Game3D.md) | 3D objects |
| [Packets](../Libraries/Packets.md) | Messages over TCP |
| [Associations](../Libraries/Associations.md) | Which application opens a file, "Open with" |
| [FileTools](../Libraries/FileTools.md) | The menu for files, shortcuts, the properties of a disk |
| [StartupFile](../Libraries/StartupFile.md) | What runs when TightOS starts |
| [DiskTools](../Libraries/DiskTools.md) | Checking, repairing and formatting disks, installing TightOS |
| [FormFiles](../Libraries/FormFiles.md) | Forms and resources as files, and the C++ that is made from them |
| [BuildTools](../Libraries/BuildTools.md) | Runs compilers, and knows what has changed |
| [Debugger](../Libraries/Debugger.md) | Debugs by the source |
| [UI](../Libraries/UI.md) | Drawing the whole screen yourself |
| [TextUI](../Libraries/TextUI.md) | Full screen applications in text mode |
| [SHA1 and CRC-32](../Libraries/Hashes.md) | Hashes |
| [Crypto](../Libraries/Crypto.md) | Keys, signatures and encryption |
| [Ssh](../Libraries/Ssh.md) | Commands and files on another system |
| [Tls](../Libraries/Tls.md) | Encrypted connections, like for HTTPS |
| [Http](../Libraries/Http.md) | Asks web servers for something, and is one |
| [Web](../Libraries/Web.md) | Applications that make a page of the web server |
| [CRuntime](../Libraries/CRuntime.md), [Newlib](../Libraries/Newlib.md) | The C library, for code from others |

### [Kernel](../Kernel/README.md)

| Page | What is in it |
|---|---|
| [Overview](../Kernel/README.md) | The parts, the start, memory |
| [Changing the kernel](../Kernel/Extending.md) | A new system call, driver or command |
| [Boot](../Kernel/Boot.md) | The boot loader and the images |
| [Scheduler](../Kernel/Scheduler-Design.md) | Processes, threads and CPUs |
| [Simple File System](../Kernel/SFS-Format.md) | The format of the disks |
| [Diagnostics](../Kernel/Diagnostics.md) | The log, the blue screen, crashes |
| [Networking](../Kernel/Networking.md) | The drivers and TCP/IP |

### [Protocols](../Protocols/FileServ-Protocol.md)

| Page | What is in it |
|---|---|
| [FileServ protocol](../Protocols/FileServ-Protocol.md) | Files over the network: `fileserv`, `tft` and FileTransfer. For `scp` and `sftp`, see [`sshserv`](Applications.md#sshserv) and [`scp`](Applications.md#scp) |
| [Serial file transfer](../Protocols/Serial-Transfer.md) | `comrecv` and `SendFile` |

## License

MIT, see the file `LICENSE`. Code from others has its own license, in its directory. That of [`as`, `ld`, `ar`, `strip`, `objcopy`](../Libraries/Binutils.md) and [GCC](../Libraries/GCC.md) is GPL 3, that of
[`tcc`](../Libraries/TinyCC.md) is LGPL 2.1, that of [`nasm`](../Libraries/Nasm.md) is BSD,
and that of [`clangd`](../Libraries/Clangd.md) is Apache 2.0.
