# Networking

TCP/IP is in `Source/Kernel/Source/Network`. What processes use is in [Network](../API/Network.md).

| File | What it does |
|---|---|
| `Network.cpp` | Ethernet, ARP, IPv4, ping, DHCP and DNS, and the network thread |
| `TCP.cpp` | TCP |
| `UDP.cpp` | UDP for processes |
| `NetDevice.h` | What a driver has to have |
| `NetStack.h` | What these files share |
| `Wifi.cpp` | [Wi-Fi](#wi-fi): the thread of the adapter, and the system calls |
| `SavedNetworks.cpp` | `System\Wifi.yaml` |
| `Source/Common/Wifi` | The connection to an access point, and its encryption |

## Cards

Each driver is a [file](Drivers.md) in `System\Drivers`, with its source in a directory of `Source\Drivers`. The kernel only loads the one for the card that the PC has. With several cards, the first that works is used.
An [adapter on USB](#adapters-on-usb) can take its place.

| Driver | Card | Where |
|---|---|---|
| `HyperVNetwork` | None, a device of the [VMBus](HyperV.md#the-network-adapter) | The network adapter of Hyper-V |
| `Tulip` | DEC 21140 | The legacy network adapter of Hyper-V |
| `NE2000` | NE2000, ISA or PCI (Realtek 8029) | Bochs, PCs of the 1990s |
| `E1000` | Intel PRO/1000 for PCI: 82540, 82541, 82543, 82545, 82547 | VirtualBox, Bochs, other virtual machines, PCs from about 2001 to 2006 |
| `I217` | Intel I217, I218 and I219, 1 Gbit/s, all versions up to the Core Ultra | Part of Intel's chipsets since 2013, in many office PCs and notebooks |
| `I225` | Intel I225 and I226, 2.5 Gbit/s, also the I220 and I221 | On mainboards since about 2020 |
| `RTL8111` | Realtek 8111 and 8168, 1 Gbit/s, also the 8411 | On the mainboards of many PCs since about 2006 |
| `RTL8125` | Realtek 8125, 2.5 Gbit/s, also the 8125K, the 9151A and the Killer E3000 | On the mainboards of many PCs since about 2019 |
| `RTL8139` | Realtek RTL8139, 100 Mbit/s | PCs from about 1998 to 2008 |
| `BCM57765` | Broadcom BCM57765, 1 Gbit/s, on PCI Express | MacBook Pros of 2011 and 2012 |
| `AX88179` | ASIX AX88179 and AX88178A, 1 Gbit/s, on USB | Adapters from ASIX, Belkin, D-Link, Lenovo, Samsung, Sitecom and others. Not the AX88179A, which the log displays as release 2.00 |
| `RTL8821AU` | Realtek RTL8811AU and RTL8821AU, [Wi-Fi](#the-realtek-rtl8811au) with 2.4 and 5 GHz, on USB | Adapters from Realtek, Buffalo, D-Link, Edimax, Elecom, Netgear, TP-Link and others |
| `AR9485` | Atheros AR9485, [Wi-Fi](#the-atheros-ar9485) with 2.4 GHz, on PCI Express | Inside of many laptops from about 2011 to 2015 |
| `BCM4331` | Broadcom BCM4331, [Wi-Fi](#the-broadcom-bcm4331) with 2.4 GHz, on PCI Express. Needs a program that is not part of TightOS | MacBooks of 2011 and 2012 |

Some newer PCs have a Realtek 8126 (5 Gbit/s) or an Intel I210 or I211, and there is no driver for those yet, nor for most of the Wi-Fi cards that are built into laptops. The start screen and the log then display which card it
is, like `Network: no driver works with the card 8086:1533.`

| Driver | Tested with |
|---|---|
| `HyperVNetwork`, `Tulip` | Hyper-V |
| `E1000` | VirtualBox, with several CPUs and many connections at once. Bochs |
| `NE2000` | Bochs: DHCP, ping, and connections in both directions with every byte checked |
| `RTL8139` | Only a model of the card on Windows: 880,000 received frames, with damaged ones between them |
| `BCM57765` | The card in a MacBook Pro of 2011, without a cable: frames of every size sent back by the card itself and by its PHY, with every byte checked. Never on a network |
| `I217` | Only a model of the card on Windows, for each of its 63 device numbers, with and without a management engine, asleep or awake: 6 million received and 8 million sent frames, with damaged frames, full rings, unplugged cables and a card that stops |
| `I225` | Only a model of the card on Windows, for each of its 14 device numbers: 1.8 million received and 2.5 million sent frames, with the same trouble |
| `RTL8111` | Only a model of the card on Windows, for each of its 17 versions: 5 million received and 8 million sent frames, with damaged frames, full rings and errors of the bus |
| `RTL8125` | Only a model of the card on Windows, for each of its 8 versions, cold and warm: 2.4 million received and 4 million sent frames, with the same trouble. Its settings are compared with the source of Linux |
| `AX88179` | A real adapter in a laptop with an EHCI controller, with 1 Gbit/s, for some minutes. Also unplugged and plugged in again twice while the `RTL8821AU` was connected: the address changed each time, and nothing crashed. More changes with a model, see [below](#adapters-on-usb) |
| `RTL8821AU` | A real adapter in the same laptop, with 5 GHz and WPA2, for some minutes. The rest with a model of the chip with 6 access points, in VirtualBox: see [below](#how-wi-fi-was-tested) |
| `AR9485` | The card in the same laptop, with WPA2: four times 8 MB in each direction with every byte checked, at 830 to 1150 KB/s, searches during 1100 requests, and a new connection four times. Only for minutes, not for hours |
| `BCM4331` | The card in a MacBook Pro of 2011, with WPA2: six times 4 MB in each direction with every byte checked, at 340 to 430 KB/s. Only for minutes, not for hours |

The two adapters on USB, the `AR9485`, the `BCM4331` and the `BCM57765` are the only ones that have run on real hardware yet. The tests before December 2026 are from when the drivers were a part of the kernel. [A real PC](../Guide/Installing.md#the-network-of-a-real-pc) says what to look at.

[Changing the kernel](Extending.md#a-new-network-card) says how to
add a card.

For the [network icon](../Guide/Desktop.md#network) of the taskbar, a driver says how fast the link is and if there is a cable: with `ReadLink()` of `NETDEVICE`, or by setting its `uSpeed` and `bNoLink`.

## Adapters on USB

An adapter can be plugged in and out at any time, so there can be several devices. One of them is the network, in this order:

1. An adapter with a cable. Somebody has plugged it in to use it.
2. An adapter for Wi-Fi with a connection.
3. The card for a cable that was there when TightOS started. Its driver does not say whether it has a cable.
4. An adapter without a cable or a connection.

`ChooseDevice()` in `Network.cpp` looks at that whenever an adapter comes, goes, or gets or loses its cable. The new device gets the address of `System\Network.yaml`, or asks DHCP. Connections stay if it gets the same
address, otherwise they time out. The log says what happens:

```
[Kernel] Network: ASIX AX88179 (USB), MAC 00:50:b6:12:34:56
[Kernel] Network: ASIX AX88179 (USB) is connected with 1000 MBit/s.
[Kernel] Network: ASIX AX88179 (USB) is used now.
```

`UseDevice()` waits until nobody uses the device before it anymore: it takes `NETLANE::DeviceLock` of all lanes, which each network thread has while it works, and then all locks of the network. After
`Network::RemoveAdapter()`, the driver can give everything back.

This was tested in VirtualBox with a driver that only pretends to be an adapter, and gets and loses its cable all the time: 100 changes in 2 minutes, with 3 connections at once over the card during about half of them, and also without a card.

## The ASIX AX88179

There is no public manual for this chip. What its registers do is from the driver `axge` of FreeBSD.

- The chip collects received frames for a moment, and sends up to 24 KB of them in one transfer. The driver has 4 buffers for that, and the next transfer starts in the interrupt of the last one.
- Each frame that is sent is a transfer of its own, and a pipe has only one at a time. That limits the speed of sending.
- `Work()` asks the PHY every second whether there is a cable. The interrupt pipe of the chip is not used.
- After a transfer that failed, the pipe is reset, and the log says so.
- There can only be one of these adapters at a time.

## Wi-Fi

An access point is the cable of an adapter for Wi-Fi: `Network::SetLink()` says whether there is one, and the network stack knows nothing else. Three parts work together:

| Part | What it does |
|---|---|
| The driver | Sends and receives frames of 802.11, changes the channel, and tells the chip about the access point |
| `Common/Wifi`, `WifiStation` | Looks for networks, joins one, agrees on the keys (WPA2), encrypts, and makes Ethernet frames of those of 802.11 and back. It knows nothing of the kernel, so it can be tested without it |
| `Network/Wifi.cpp` | Has the thread that calls both, the rings of frames for the network stack, the saved networks and the system calls |

`Wifi::Add()` takes a `WIFIDEVICE` from the driver:

| Member | What it has to do |
|---|---|
| `pNetwork` | The `NETDEVICE`, with its name and address |
| `pContext` | For the functions |
| `pChannels`, `uChannels` | The channels that it can use |
| `Ht` | What it can of 802.11n, a `WIFIHT`: `uStreams` (0 if nothing), `bShortGi` and `uAmpdu`, which is how large the groups of frames are that it can receive |
| `Start()`, `Stop()` | Makes the chip ready, also after it broke. It can take seconds |
| `Work(uNow)` | Gives the received frames to `Wifi::Input()`. Returns in how many milliseconds it wants to be called again, or `WIFI_ADAPTER_BROKEN`: then it is stopped and started, 5 times at most, until somebody wants a search |
| `HasRoom()` | For one more frame that is sent |
| `SetChannel()`, `SetLink()`, `Send()` | See `WIFIRADIO` in `WifiStation.h` |

A card on PCI starts with the PC: `Network::Initialize()` calls `DriverLoader::StartWifi()` after it has looked for a card with a cable. An adapter on USB can come later. There can be 4 at once, and the one that came last is
used. When that is unplugged, it is the one before it again, which joins the saved network by itself.

Only the thread calls these, so they can wait. `Wifi::Wake()` wakes it, also from an interrupt. When the adapter is unplugged, `Wifi::Remove()` ends the thread, and removes the adapter from the network.

- The frames are those of 802.11a and 802.11g, and of 802.11n on channels of 20 MHz if the driver says in `Ht` that the chip can. Only [the Atheros](#the-atheros-ar9485) does so far.
- With 802.11n, the access point sends groups of frames (A-MPDU), and repeats those that did not arrive. `WifiStation` puts them in order again, see `WifiFast.cpp`. It can do
  that for 2 kinds of traffic, with 32 frames on the way in each, and waits 100 ms for a missing one. This system sends one frame after the other.
- A rate is in units of 500 kBit/s, or with `WIFI_RATE_MCS` a number of 802.11n. `SetLink()` says with `uStreams` whether the connection uses 802.11n.
- 802.11ac, and channels of 40 MHz and more, are not there yet.
- The encryption is done by the processor, not by the chip.
- On the channels of 5 GHz where radars have priority, and on 12 and 13, it only listens until it has heard an access point.
- When an access point is not heard for some seconds, or ends the connection, the network is searched again. A wrong password is not tried forever: the state is `WIFI_FAILED` then.
- The log has each step, but never the password or a key. `log wi-fi` displays them:

```
[Kernel] Wi-Fi: Joining "Home" at 02:11:22:33:24:01, channel 36, signal -55 dBm.
[Kernel] Wi-Fi: Authenticated.
[Kernel] Wi-Fi: Associated, number 5.
[Kernel] Wi-Fi: Keys: message 1 of 4 was received.
[Kernel] Wi-Fi: Keys: the one for the group is number 1.
[Kernel] Wi-Fi: Keys: message 3 of 4 was received, and the last one was sent.
[Kernel] Wi-Fi: Connected with 54 MBit/s.
```

## The Realtek RTL8811AU

There is no public manual for this chip either. What its registers do is from the driver `rtwn` of FreeBSD. `Chip.cpp` has the registers, `Tables.cpp` their first values, and `RTL8821AU.cpp` the pipes of USB.

- The chip has a processor of its own, and needs a program for it: `System\Drivers\RTL8821AU.fw`, which is from Realtek. `RTL8821AU.license.txt` has its licence. Without the file, the adapter does not work.
- It has up to 4 pipes for sending. Frames that keep the connection go to the first, and data to the third, or to the second if there are only two.
- It puts several received frames into one transfer. When the buffer is full, a frame goes on in the next one.
- The end of a frame that is sent is a packet that is not full, so one that fills its last packet is followed by an empty one.
- Its memory says how strong it may send on each channel, and which amplifiers it has.
- Its light blinks while there is no connection, and is on with one. So it shows that the adapter has power and a driver.

## The Broadcom BCM4331

The card has a processor of its own and needs a program for it, `System\Drivers\BCM4331.fw`. That is Broadcom's and may not be passed on, so it is in no repository of TightOS.
The image build of TightOS-Build puts it on the images when the PC that builds them has `C:\tOSBuildTools\b43\BCM4331.fw`, or the file that `BCM4331_FIRMWARE`
names: do not pass such images on. Without the file, the card does not work. It has the microcode 784.2 and its values, taken out of Broadcom's driver for Linux,
version 6.30.163.46, in this order, each with its length in 4 bytes in front: `ucode29_mimo.fw`, `ht0initvals29.fw` and `ht0bsinitvals29.fw`, as `b43-fwcutter` writes them.

Unlike the rest of TightOS, the driver is under the GNU General Public License, see `System\Drivers\BCM4331.license.txt`: what it does is from the drivers `b43` and
`bcma` of Linux. `phy_ht.c`, `radio_2059.c` and `tables_phy_ht.c` are theirs, only without their `#include <...>` lines, and `b43.h` stands in for the rest of Linux.
`Chip.cpp` starts the chip, `Radio.cpp` the radio, and `Mac.cpp` moves the frames.

- 2.4 GHz with the speeds of 802.11b and 802.11g. It sends at 36 MBit/s at most: frames at 48 and 54 do not get through. Why is not known.
- The speed in `wifi` and in the Wireless window can say more than is used for sending.

## The Atheros AR9485

There is no public manual for this one either. What its registers do is from the driver `ath` of FreeBSD, whose licence is in `System\Drivers\AR9485.license.txt`. `Chip.cpp` has the registers, `Tables.cpp` their first values, `Calibration.cpp` what the
factory has measured, and `AR9485.cpp` the frames.

- It needs no software of its own, unlike the RTL8811AU, and it is ready after about 10 ms.
- The card reads and writes the memory itself. It fills buffers that the driver gives it, and sends descriptors that are chained to each other, each with 4 speeds that it tries one after the other.
- Its interrupt is a message (MSI). If the PC can not deliver those, or none arrives, the thread looks every 5 ms.
- The calibration data is in the chip, and only has the differences to one of ten templates. It says how strong the card may send on each channel, and how the antenna is connected.
- With each change of the channel, the whole chip is reset and calibrated again. That takes some milliseconds.
- The noise is measured every 10 seconds, because the signal of a frame is relative to it. `log wi-fi` displays it, with the number of frames and interrupts, 10 seconds after the start.
- When there is a connection and it hears nothing for 5 seconds, the radio starts again. The log says so.
- It uses 802.11n with one stream on channels of 20 MHz, so up to 72 MBit/s.
- There can only be one of these cards. The switch for the radio that some laptops have is not read.

### How Wi-Fi was tested

- `Chip.cpp` and the source of FreeBSD ran on Windows with the same model of the registers: 300 adapters with different factory settings, all channels. The registers get the same values, except a few that are different on purpose.
- `WifiStation` ran on Windows with simulated access points, whose encryption is another implementation: 14 tests, like wrong passwords, lost and repeated frames, new keys, access points that disappear, and 120,000 random frames.
  Another 9 tests are about 802.11n: frames in the wrong order, missing ones, several in one, and 20,000 damaged ones.
- All of it ran in VirtualBox, with the model of the chip behind the real driver: 13,000 requests over the encrypted connection in half a minute, damaged transfers, a chip that stops answering, and an adapter that is unplugged 12 times.

## The address

`Network::Initialize()` reads [`System\Network.yaml`](../Guide/Network.md) from `C:`, and then uses that address or starts DHCP. `ParseNetworkSettings()` in
`Common/NetworkSettings.cpp` understands the file, also for `ipconfig /reload`. A name is asked of each DNS server in turn, for 2 seconds each, until one
answers. That a name does not exist is an answer, and an error of the server is not.

DHCP was tested with the server of Windows on the "Default Switch", and with one that ignores the first question, gives an address for 16 seconds, and refuses it later: TightOS asks again after 3 seconds, renews the address after half of its time,
and asks for a new one at once when it is refused. A server that starts with TightOS uses `Network::WaitForAddress()`, which only waits. It must not ask by itself, that would throw away an address that has just come.

## The Realtek 8111

All versions of the chip have the same numbers on the PCI bus. The driver reads which one it is, and displays it: `Network: Realtek 8111H at port 0xe000`. A version that it does not know is not used, the
log says which. `gVersions` in `RTL8111.cpp` has them all, in families that are set up in the same way.

- The driver uses the I/O ports of the card, like those of the other cards. Interrupts come over the interrupt line, not as messages (MSI).
- `PCI::PowerOn()` wakes the card, because Windows can leave it asleep, and forbids it to turn off its PCI Express connection when it is idle.
- From the 8111G on, the chip can still work for the BIOS. `TakeFromBios()` ends that.
- If there is a link already, it stays. Otherwise the card and the switch agree on a speed, which takes about 3 seconds. DHCP asks again until then.
- After an error of the bus the card does nothing anymore. The driver starts it again, and the log says `the card stopped`.

## The Realtek 8125

It is the successor of the 8111 and sends and receives in the same way. `Common\Realtek.cpp` has that part, the rings of descriptors, for both drivers. The log displays the version too, for example
`Network: Realtek 8125B`.

- Its registers are memory and not I/O ports. `PCI::MemoryBase()` says where, and `Paging_MapRegisters()` makes the pages available that the driver uses. That must be below 512 GB.
- It needs many settings that Realtek does not explain. They are tables in `RTL8125.cpp`, one for each version and part of the chip, with the values that the drivers of Linux and OpenBSD use.
- The PHY is the part of the chip that drives the cable. Realtek has newer software for it, in files that other systems load into the chip at each start. TightOS does not: the chip works with the software that it came with.
  If a link is slower than with Windows, or gets lost, that is the first suspect.
- The PHY always starts again with its new settings, so there is no link in the first few seconds. DHCP asks again until then.
- It does not save power: no Energy Efficient Ethernet, and the PCI Express connection stays on.

## The Broadcom BCM57765

What its registers do, and in which order the chip is started, is from the drivers `bge` and `brgphy` of FreeBSD, whose licence is in `System\Drivers\BCM57765.license.txt`.

- Starting the chip takes about a second, so a thread of the driver does that, and the boot does not wait for it. The thread then asks the PHY twice a second whether there is a cable.
- The card is an adapter to the network stack: without a cable it leaves the network to another card, such as the Wi-Fi of the same computer.
- In tests, a few frames of many thousands raised no interrupt. The network thread looks at the card every 100 ms anyway, so such a frame is that late at most.
- Without a cable it was tried how frames get through the chip, but not the speed that it agrees on with a switch, DHCP, or how fast it is.

## The Intel I217 to I219

They have two halves: the MAC is a part of the chipset, and the PHY, which drives the cable, is a chip of its own. The log only displays the name, like `Network: Intel I219`. `gVersions` in `I217.cpp` has the
device numbers and the generation of each. `Common\Intel.cpp` has the registers and the rings of descriptors, for this driver and the next.

- The management engine of the chipset (ME) uses the PHY too. The driver takes a flag before each access and gives it back afterwards. The ME can also forbid to reset the PHY, then the driver leaves that out.
- The PHY can be in a deep sleep, or on its slow connection, when TightOS starts. `WakePhy()` tries one way after the other until it answers. If it does not, the log says `the PHY of the Intel card does not answer`.
- Some settings of the PHY are in the flash memory of the BIOS. The driver reads them there. It never writes to the flash memory.
- `LinkChanged()` sets the connection of the two halves for the speed of the link, each time that this changes.
- An I219 can hang in a reset while it still has descriptors. `FlushRings()` prevents that.

## The Intel I225 and I226

One chip with everything, and simpler. Its firmware uses the PHY too, so there is a semaphore for that. The first revision of the I225 loses frames at 2.5 Gbit/s that come too close together. The driver then leaves
a larger gap, but the other side does not know about it.

Both drivers start the card again if it has not sent a frame for 2 seconds although there is a link, and the log says `the card stopped`. Neither saves power: no Energy Efficient Ethernet, and the PCI Express connection
stays on.

## How it works

The card interrupts when a frame arrives. The handler only turns off that interrupt and wakes a network thread. The thread takes all frames,
handles them, runs the timers of DHCP and TCP, and wakes the system calls that wait. It also looks every 100 ms without an interrupt, and the log
says so if frames keep arriving without one ("do not arrive anymore"). A card
whose interrupt does not work, or does not come anymore, is polled every 5 ms.

PCI cards use the interrupt that the BIOS gave them. For an ISA NE2000, which is set with jumpers, the driver makes the card interrupt and looks
which one came.

ARP, ping, UDP, DNS and DHCP have one lock, `gNetworkLock`, which is only given back where they wait. Ping, DNS and DHCP also have `gNetQuestionLock`: each
remembers one question at a time. TCP has its own locks, see [Lanes](#lanes). A driver is only called with `gDeviceLock`, except for its interrupt handler, or if it says that it can work on
several CPUs at once (`bParallel`).

The network works while processes do other things: the PC answers pings, and connections go on. Connections belong to the process that made them, and
are closed when it ends.

Packets to its own address or to `127.x.x.x` never go to the card: `SendIp()` puts them in the queue of a lane, which its thread reads first. So a process
can talk to a server on the same system. `127.x.x.x` also works without a card and without an address. Frames of the card with such an address are thrown away.

## Lanes

TCP works on all CPUs at once. There is a lane (`NETLANE`) for each CPU, 16 at most, with its own thread, lock, sockets and buffers. Every connection belongs to one lane for as long as it
exists, so connections of different lanes never wait for each other.

`FlowLane()` chooses the lane from the addresses and ports, with the "Toeplitz" hash that network cards use too. A card that can sort the frames itself gets the same key, and puts each
frame in the queue of the right lane. Only [the adapter of Hyper-V](HyperV.md#a-channel-for-each-cpu) does that so far. With all other cards, the thread of the first lane takes every frame
and does the work of the other lanes with their locks. That is also what happens to a frame in the wrong queue, so nothing depends on the card doing it right.

A handle says which lane it belongs to: 1 + index * 16 + lane. A port that listens has no lane, because its connections come in all of them. It is a `LISTENER`, with a queue of the connections
that are ready.

A system call waits for its own socket (`WaitSocket()`), and is only woken when something happens to that one.

Scroll Lock writes to the log how many frames and interrupts each lane had, and how long threads waited for its lock.

## TCP

Sockets are made when they are first needed, up to 16,384 for the whole system, and used again. Each one in use has a send and a receive
buffer, which start with 16 KB. They are freed as soon as the connection is closed on both sides, before the time that it is remembered. Without memory for them, a connection is refused. Up to 16 connections can wait for `Accept()` on a port.

**Receiving.** The other side can only send as much as fits in the receive buffer in the time that a packet and its ACK take. With 16 KB and 40 ms that is
400 KB/s, however fast the line is. So the buffer doubles while the process reads fast (`GrowReceiveBuffer()`), up to 256 KB. It stays that large until the connection
ends. All buffers together get at most 1/16 of the memory for growing; after that, connections keep what they have. Connections of the system to
itself don't grow: they are fast enough with 16 KB.

A window above 64 KB needs the option "window scale" (RFC 7323), which both sides must have. Without it the buffer grows to 64 KB.

Segments that arrive after a lost one are kept in the buffer, at the place where they belong, and `Ranges` says which parts are there. The ACKs tell the
other side ("SACK", RFC 2018), so it only has to send the lost one again. A connection remembers up to 32 such parts.

**Sending.** The send buffer has everything that is on the way, so it grows like the receive buffer: it doubles when it is full and the connection could have more on the
way (`GrowSendBuffer()`), up to 256 KB.

How much is on the way at once is limited by the window of the other side, and by the congestion window (RFC 5681), which guesses what the line can take. It starts with 10
segments and doubles with every round trip. When something gets lost it is halved, and from then on grows by one segment per round trip. After a pause it starts with 10
segments again.

The SACKs of the other side say what is missing. A segment counts as lost when more than two segments after it arrived, and only the lost ones are sent again (RFC 6675). If the
other side has no SACK, three ACKs for the same byte mean that the segment there is lost, and one lost segment is sent again per round trip.

When no ACK comes in time, everything after the last confirmed byte is sent again, starting with one segment. That time comes from the measured round trips (RFC 6298): at least
300 ms, 1 second until one was measured, and twice as long after each try. When the other side has no room, one byte is sent from time to time: the answer says if there
is room again, in case the message about that got lost.

[`netstress`](../Guide/Running.md#applications-that-test-tightos) tests all of this. Run it after every change.

## What is left out

- IPv6, and IP fragments: they are dropped, and packets that are sent have "don't fragment".
- A routing table: there is one gateway.
- TCP options except the segment size, window scale and SACK.

## Constants

| Constant | Where | Value | Meaning |
|---|---|---|---|
| `TCP_SOCKETS` | `TCP.cpp` | 16384 | The most connections |
| `TCP_RX_SIZE`, `TCP_TX_SIZE` | `TCP.cpp` | 16384 | The buffers of a connection at first, in bytes |
| `TCP_RX_MAX`, `TCP_RX_UNSCALED` | `TCP.cpp` | 262144, 65536 | How large the receive buffer gets, with and without window scale |
| `TCP_TX_MAX` | `TCP.cpp` | 262144 | How large the send buffer and the congestion window get |
| `TCP_FIRST_WINDOW` | `TCP.cpp` | 14600 | The congestion window of a new connection, 10 segments |
| `TCP_GROW_TIME` | `TCP.cpp` | 500 | The receive buffer doubles when half of its size is read within so many milliseconds |
| `TCP_GROW_SHARE`, `TCP_GROW_MOST` | `TCP.cpp` | 16, 1 GB | All buffers together grow by at most this part of the memory, and never by more than 1 GB |
| `TCP_MAX_RANGES` | `TCP.cpp` | 32 | Parts of a connection that can wait for something missing before them |
| `TCP_MAX_PENDING` | `TCP.cpp` | 16 | Connections that wait for `Accept()` |
| `TCP_MSS` | `TCP.cpp` | 1460 | The most data in one packet |
| `TCP_FIRST_RTO`, `TCP_MIN_RTO`, `TCP_MAX_RTO`, `TCP_MAX_RETRIES` | `TCP.cpp` | 1000, 300, 8000, 10 | Milliseconds before something is sent again: before a round trip was measured, at least, and at most. And how often |
| `TCP_DUPLICATES` | `TCP.cpp` | 3 | ACKs for the same byte until it is sent again at once |
| `TCP_TIME_WAIT` | `TCP.cpp` | 2000 | Milliseconds that a closed connection is remembered. Much shorter than the standard |
| `TCP_ORPHAN_LIMIT` | `TCP.cpp` | 30000 | Milliseconds until a closed connection that the other side does not finish is reset |
| `NET_MAX_LANES` | `NetStack.h` | 16 | The most lanes |
| `NET_FLOWS` | `NetStack.h` | 128 | Values of the hash, which are dealt out to the lanes in turn |
| `LOOP_FRAMES` | `NetStack.h` | 256 | Packets of the system to itself that can wait in a lane. More are lost, and sent again |
| `UDP_SOCKETS`, `UDP_BUFFER_SIZE` | `UDP.cpp` | 8, 8192 | UDP ports of all processes, and the buffer of each |
| `ARP_ENTRIES`, `ARP_LIFETIME` | `Network.cpp` | 16, 600000 | Addresses that are remembered, and for how many milliseconds |
| `NET_DNS_SERVERS` | `SysCall.H` | 3 | The most DNS servers |
| `DHCP_RETRY` | `Network.cpp` | 3000 | Milliseconds between questions for an address |
| `NET_WAIT_INTERRUPT`, `NET_WAIT_POLLING` | `Network.cpp` | 100, 5 | Milliseconds that a network thread waits, with and without interrupts |

A UDP port of 0 picks a free one from 40000 to 49151.
