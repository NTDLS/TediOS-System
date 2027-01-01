# Installing

[Build](Building.md) it first, with `BuildImages.bat` of `TightOS-Build`, where all batch files of this page are: that makes `Images\TightOS.iso`, the boot CD, and `Images\TightOS.img`, for a USB stick.

| You want to | Do this |
|---|---|
| Try it | `BuildAndRunHyperV.bat` or `BuildAndRunVirtualBox.bat`, see [Running](Running.md#hyper-v) |
| Start a PC from a USB stick | [Write the image to the stick](#a-real-pc-from-usb) |
| Put it on a hard disk | [Format the disk and run `install`](#on-a-hard-disk) |

## In a virtual machine

`BuildAndRunHyperV.bat` makes the machine and starts it from the CD. It has an empty hard disk.

From the CD, TightOS starts with the desktop. The CD is `D:`: leave the disc in the drive while you use it. [Install it on the hard disk](#on-a-hard-disk), and start the
machine from that disk: `Emulators\HyperV\Run.bat --from-disk`. It then starts with the desktop. In VirtualBox this is the same, with `BuildAndRunVirtualBox.bat` and `Emulators\VirtualBox\Run.bat`.

The USB image is a complete disk. Any virtual machine with an IDE disk can start from it, without a CD and without installing:
`C:` is then the image, and TightOS starts with the desktop.

## A real PC from USB

Write `Images\TightOS.img` to a USB stick with a tool like [Rufus](https://rufus.ie/). **This erases the stick.** The ISO file only works
for CDs and virtual machines. The stick has the file system of TightOS, like a hard disk after `install`, so Windows can not read it. The
image is 512 MB, much of it for [GCC](../Libraries/GCC.md) and [clangd](../Libraries/Clangd.md): set `USB_SIZE` (in MB) before `Images\Build.bat` for a larger one.

The PC needs:

- A BIOS or UEFI, with or without "Legacy" or "CSM" mode. Secure Boot must be turned off.
- A keyboard and a mouse, on USB or PS/2.
- For files, a disk. TightOS has drivers for NVMe disks, SATA disks (in AHCI or IDE mode), IDE disks, and USB disks and sticks. Other disks that the BIOS knows, like
  a SATA disk in RAID mode, are used through the BIOS. That is slower, and `diskman` can not format them yet. When the PC starts with UEFI, there is no BIOS
  for that.
- The disk controller must not be in RAID mode, which some PCs call "RST" or "VMD". TightOS does not find the disks then, also not NVMe disks. Many setup screens can
  change it to "AHCI". A Windows that is installed on the PC may not start anymore after that.
- A serial port, only to send it applications from another system that way. A USB serial adapter works on the other side.

From the stick, TightOS runs like from a hard disk: the stick has the next free letter, `C:` if there is no formatted hard disk.

Starting from USB was tested with the emulated USB sticks of Bochs (USB 1.1 and 2.0) and in Hyper-V on its IDE disk, not yet on a real
PC.

**`diskman` can erase the disks of the PC.** Only use a PC without important data, or disconnect its disks first.

### The network of a real PC

TightOS has drivers for [a few cards](../Kernel/Networking.md#cards), and most of them have not been tested on real ones yet. With a cable to the router, or after connecting to a [Wi-Fi network](Network.md#wi-fi), look at these in turn:

1. The start screen displays the card with its MAC address, or `no driver works with the card` with its numbers.
2. `ipconfig` displays the address from DHCP. `ipconfig /renew` asks again.
3. `ping` with the address of the gateway.
4. `cpuinfo` displays which CPU gets the interrupt of the card.
5. `start webserv`, and open `http://` with the address of TightOS in a browser on another PC.
6. `log network`, `log usb` and `log wi-fi` display what the drivers have found, for an adapter on USB.

## On a hard disk

TightOS starts from the CD or the USB stick like from a hard disk: with the desktop, and nothing on the PC is changed. The installer starts when you ask
for it. `Installing TightOS.md` on the desktop says the same as this.

1. Open the Task menu, type `install`, and press Enter. In the shell, type `install`.
2. Choose *Install TightOS on a hard disk*, then the disk, and then *Install* on *Erase the disk?*. **This erases the disk.** *Cancel* is selected there, so
   Enter alone does not install: the installer says that nothing was changed, and goes back to its first screen. The disk that the installer itself runs
   from is not offered.
3. The disk is formatted and TightOS copied to it, with a progress bar.
4. Choose *Restart* to start from the hard disk: take out the CD, or unplug the USB stick first, the installer tells you when. *Exit* goes on with this session.

To replace the TightOS on a disk, start from the CD and run `install`. With the installed one running, and the CD in the drive, `D:\Apps\Install` does the
same if both are made for the same version of the kernel. It can also install on the disk that TightOS runs from: choose *Restart* at the end then, because
the running applications have lost their files.

Without the screen, `install E:` copies TightOS to a disk that is formatted already (`format`, or `diskman`), like to update it.

`install E:` copies from the CD in `D:`, or otherwise from another disk that has TightOS, like the USB stick that it started from:

| What | To | When it is there already |
|---|---|---|
| `System` and `Documentation` | The same directories | Replaced. Files that do not come with TightOS stay |
| The applications: each `.bxe` in `Apps` and `Services` | The same directories | Replaced |
| `Startup.yaml`, `Associations.yaml`, `Network.yaml`, `Wifi.yaml` and `Preferences.yaml` | `\System` | Kept: they are yours |
| All else in `Apps` and `Services`, like settings and the shortcuts of Desktop, and all other directories and files of the disk | The same places | Each file that is there is kept: they are yours |
| The kernel | `\KERNEL.BIN` | Replaced |
| The boot loaders, for a BIOS and for UEFI | The space that the disk reserves for them | Replaced. After the files, so the disk only starts TightOS when everything is there |

So a directory that you add to `FileSystem` of the source is installed too. Only `boot` is not copied: the boot loaders in it go to their own space.

Run `install E:` again after rebuilding, to update the disk. Formatting the disk removes the boot loader.

A disk that was formatted before TightOS could start with UEFI has no space for that boot loader. `install E:` says so on a PC with UEFI: format it again.

With TightOS on another disk than `C:`, add its directories to the `PATH`: `path E:\Apps;E:\Services;%PATH%`.

The shell runs `System\Startup.yaml` of the disk that TightOS started from, so the CD and the USB stick use their own.

## Drive letters

| Letter | What it is |
|---|---|
| `C:` | The first formatted hard disk or USB stick. The others get the letters after `D:` |
| `D:` | The CD drive, if there is one. It can only be read, and the disc can be replaced at any time |
| `X:` | A disk in memory that can only be read, with what the boot loader has loaded: the shell. Only there when TightOS can not read the disk or CD that it started from, see [Boot](../Kernel/Boot.md#when-there-is-an-x) |

IDE disks come first, then SATA disks in AHCI mode, then NVMe disks, then USB disks, then the disks that are used through the BIOS. A USB disk that is plugged in later gets the next free
letter. It is gone when the disk is unplugged.

Applications are in the directory `Apps` of each disk, and those that run in the background in `Services`. The `PATH` has `Apps` and `Services` of the disk that TightOS started from, `C:`, `D:` and `X:`, so those start by their
name. The others have forms, and a directory of their own: they start from the Task menu, or by their name in *Run...*. Started from the CD, TightOS uses the applications and libraries of the CD, also when TightOS is installed on `C:`.

## After installing

| File | What you can change |
|---|---|
| `C:\System\Startup.yaml` | [What runs at the start](Shell.md#startupyaml), also with the application [Startup](Applications.md#startup). Disable *Desktop* there to get the shell. |
| `C:\System\Associations.yaml` | [Which application opens which file](../Libraries/Associations.md) |
| `C:\System\Preferences.yaml` | [What all applications share](../API/Preferences.md), like how the date and time are displayed, the time zone and the mouse |
| `C:\System\Network.yaml` | [The address of the system](Network.md), the gateway and the DNS servers |
| `C:\Apps\Browser` | [The browser](Browser.md): settings, bookmarks, history and downloads |
| `C:\Services\Scheduler.bxe.*` | [The scheduler](Applications.md#scheduler): the tasks and the log |
| `C:\Services\WebServ` | [The web server](Applications.md#webserv): its settings, the site and the log |
| `C:\Services\SshServ.bxe.*` | [The SSH server](Applications.md#sshserv): its settings, password, keys and log |
| `C:\Apps\Ssh.bxe.*` | [`ssh` and `scp`](Applications.md#ssh): your key and those of the servers |
| `C:\Services\RdpServ.bxe.*` | [The Remote Desktop server](Applications.md#rdpserv): its settings, password, certificate and log |
| `C:\Services\McpServ.bxe.yaml` | [The server for a language model](McpServ.md#the-settings): its settings |
| `C:\Apps\GuestBook.bxe.Messages.txt` | [The guest book](Applications.md#webserv) of the web server: its messages |
| `C:\Apps\NTPTime.bxe.yaml` | The time server of [`ntptime`](Applications.md) |
| `C:\Apps\Explore` | [The icons of the desktop, its menu and its color](Desktop.md) |

`System` has what all applications share, and what belongs to one application is [next to it](../API/Settings.md#where-the-files-are).
