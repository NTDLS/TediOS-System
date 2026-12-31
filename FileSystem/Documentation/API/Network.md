# Network

TCP/IP over the first network card. The address comes from DHCP while TightOS starts, or from
[`System\Network.yaml`](../Guide/Network.md). `ipconfig` displays it.

| Class | Header | For |
|---|---|---|
| [Network](#network) | `API/Network.h` | Addresses, names, ping |
| [Wifi](#wifi) | `API/Wifi.h` | Which Wi-Fi networks there are, and the connection to one |
| [TcpConnection](#tcpconnection) | `API/TcpConnection.h` | A connection |
| [TcpListener](#tcplistener) | `API/TcpListener.h` | Waiting for connections |
| [UdpSocket](#udpsocket) | `API/UdpSocket.h` | Datagrams |

An IP address is a `uint` whose bytes in memory are its four numbers. Ports are normal numbers, and timeouts are in milliseconds. Every wait
also stops after Ctrl+C. To send whole messages, and to serve several clients, see [Packets](../Libraries/Packets.md). For the web, there is [Http](../Libraries/Http.md).

`127.0.0.1`, or any address that starts with 127, is this system. It works without a network card too, and other systems can not reach it.

## Example: a page over HTTP

This displays how a connection works. [HttpClient](../Libraries/Http.md#httpclient) does it in one line, with HTTPS and everything else.

```cpp
#include "Common/Application/API.h"
#include "Common/sprintf.H"

extern "C" int ApplicationMain(void)
{
	uint uIp;
	TcpConnection Connection;
	if(!Network::Resolve("example.com", &uIp) || !Connection.Connect(uIp, 80, 5000))
	{
		printf("\nThe server can not be reached.");
		return 1;
	}
	if(!Connection.SendText("GET / HTTP/1.0\r\nHost: example.com\r\n\r\n"))
	{
		return 1;
	}

	char sLine[512];
	if(Connection.ReceiveLine(sLine, sizeof(sLine), 10000))		//"HTTP/1.0 200 OK"
	{
		printf("\n%s\n", sLine);
	}
	uint uBytes;
	while((uBytes = Connection.Receive(sLine, sizeof(sLine) - 1, 10000)) != 0 && uBytes != NET_TIMEOUT && uBytes != NET_ERROR)
	{
		sLine[uBytes] = 0;
		printf("%s", sLine);
	}
	return 0;
}
```

## Example: a server

```cpp
#include "Common/Application/API.h"
#include "Common/sprintf.H"

extern "C" int ApplicationMain(void)
{
	TcpListener Listener;
	if(!Listener.Listen(8080))
	{
		printf("\nThe port is in use, or there is no network.");
		return 1;
	}
	while(!Keyboard::KillCommand())
	{
		TcpConnection Client;
		SYSNETPEER Peer;
		if(Listener.Accept(&Client, WAIT_FOREVER) && Client.GetPeer(&Peer))
		{
			char sIp[IP_TEXT_SIZE];
			Network::FormatIp(Peer.uRemoteIp, sIp);
			printf("\n%s", sIp);
			Client.SendText("Hello from TightOS\r\n");
		}
	}									//Client closes here, each time.
	return 0;
}
```

## Network

| Member | What it does |
|---|---|
| `uint ListConnections(NETCONNECTIONINFO *pOut, uint uMaxCount)` | TCP and UDP of all processes, a `NETCONNECTIONINFO` for each. Returns how many there are, also those that did not fit |
| `bool GetInfo(SYSNETINFO *pOut)` | The card and the addresses, a `SYSNETINFO`. `false` if there is no card |
| `bool Configure(const SYSNETINFO *pIn)` | A fixed address, from `uIp`, `uMask`, `uGateway` and `uDns`, until TightOS starts again |
| `bool WaitForAddress(SYSNETINFO *pOut)` | Waits until the PC has an address, for a server that starts with TightOS. Also without a network card: an adapter on USB can come later. `false` after Ctrl+C |
| `bool UseDhcp()` | Asks DHCP for an address, for at most 10 seconds |
| `bool Resolve(const char *sName, uint *pIp)` | The address of a name like `example.com`. Also takes `10.0.0.1` |
| `uint Ping(uint uIp, uint uTimeout, uint uSequence)` | Milliseconds, or `NET_TIMEOUT` or `NET_ERROR` |
| `void FormatIp(uint uIp, char *sOut)` | Makes `10.0.0.1` of it. `sOut` needs `IP_TEXT_SIZE` (16) characters |
| `bool ParseIp(const char *sText, uint *pOut)` | The other way around |

| Member of `SYSNETINFO` | Meaning |
|---|---|
| `char sCard[32]`<br>`byte uMac[6]` | The name of the card, and its 6 bytes |
| `bool bDhcp`<br>`bool bConfigured` | The address came from DHCP, and there is one |
| `bool bNoLink` | No cable is connected, or no Wi-Fi network. `false` for a card that can not tell, like an NE2000 |
| `bool bWired` | There is a card for a cable, also when another one is used |
| `uint uSpeed` | Of the link in Mbit/s, 0 without one or when the card can not tell. The rate of Wi-Fi is in `WIFISTATUS` |
| `uint uIp`<br>`uint uMask`<br>`uint uGateway` | The addresses |
| `uint uDns[NET_DNS_SERVERS]` | The DNS servers, 0 for those that are not there |
| `bool bOwnDns` | The DNS servers were set, and do not come from DHCP |
| `uint uFramesIn`<br>`uint uFramesOut` | How much went through it |

## Wifi

Only for the connection to an access point. The address and everything else is the same as with a cable, and needs no change in an application.

```cpp
#include "Common/Application/API.h"
#include "Common/sprintf.H"

extern "C" int ApplicationMain(void)
{
	WIFISTATUS Status;
	char sText[WIFI_TEXT_SIZE];
	if(!Wifi::Connect("Home", "the password") || !Wifi::WaitForConnection(30000, &Status))
	{
		if(Wifi::GetStatus(&Status))
		{
			Wifi::DescribeStatus(&Status, sText, sizeof(sText));
			printf("\n%s", sText);				//"No connection to Home. The password is wrong."
		}
		return 1;
	}
	SYSNETINFO Info;
	return Network::WaitForAddress(&Info) ? 0 : 1;	//From the router, a moment later.
}
```

| Member | What it does |
|---|---|
| `bool GetStatus(WIFISTATUS *pOut)` | The adapter and the connection. `false` if there is no adapter for Wi-Fi |
| `bool Search()` | Looks for all networks, which takes about 3 seconds. `bSearch` of the status says when it is over. A connection stays |
| `uint List(WIFINETWORK *pOut, uint uMaxCount)` | What was found, the strongest first. Returns how many there are, also those that did not fit |
| `bool Connect(const char *sName, const char *sPassword, bool bSave = true)` | Returns at once. `sPassword` is `""` for an open network, or for one that is saved. With `bSave`, the system joins it by itself from now on, once it has worked. `false` if the password can not be one, or there is no adapter |
| `bool Disconnect()` | Until its next start, the system joins no network by itself |
| `bool Forget(const char *sName)` | Removes the saved password. `false` if there was none |
| `bool WaitForConnection(uint uTimeout, WIFISTATUS *pOut)` | `true` once there is a connection. Also returns when it has failed, or after Ctrl+C |
| `bool IsPassword(const char *sPassword)` | 8 to 63 characters, or the key itself as 64 hex digits |
| `void DescribeStatus(const WIFISTATUS *pStatus, char *sOut, uint uBytes)` | A sentence for people, like `Connected to Home.` `sOut` should have `WIFI_TEXT_SIZE` (160) characters |
| `const char *SecurityText(uint uSecurity)`<br>`const char *SignalText(int iSignal)` | `WPA2`, and `Very good`, `Good`, `Fair` or `Weak` |

| Member of `WIFISTATUS` | Meaning |
|---|---|
| `uint uState` | `WIFI_IDLE`: no network is wanted. `WIFI_FAILED`: it gave up. `WIFI_SEARCHING`: the network is not there, or it did not work and is tried again. `WIFI_JOINING`. `WIFI_SECURING`: the password is checked. `WIFI_CONNECTED`. `WIFISTATE` is the `enum` |
| `uint uError` | What went wrong last, see below. It can be there while the network is tried again |
| `bool bSearch` | It looks for networks |
| `char sCard[32]`<br>`char sName[WIFI_MAX_NAME + 1]` | The adapter, and the network that is wanted, `""` if there is none |
| `byte uAddress[6]`<br>`uint uChannel`<br>`int iSignal`<br>`uint uSecurity` | Of the access point. 0 without a connection |
| `uint uSpeed` | Of the frames that are sent, in kBit/s |

| Member of `WIFINETWORK` | Meaning |
|---|---|
| `char sName[WIFI_MAX_NAME + 1]`<br>`byte uAddress[6]` | The network, and the best of its access points |
| `uint uChannel` | Up to 14 is 2.4 GHz, the others are 5 GHz |
| `int iSignal` | In dBm: -30 is very strong, -90 hardly there |
| `uint uSecurity` | `WIFISECURITY_OPEN`, `WIFISECURITY_WPA2`, or `WIFISECURITY_OTHER`: TightOS can not join it. `WIFISECURITY` is the `enum` |
| `bool bSaved` | The system knows its password |
| `uint uAge` | Milliseconds since it was heard last |

| `WIFIERROR` | Meaning |
|---|---|
| `WIFIERROR_NONE` | Nothing went wrong |
| `WIFIERROR_NOT_FOUND` | Nobody has this name |
| `WIFIERROR_SECURITY` | It has `WIFISECURITY_OTHER`, or needs a password and none was given, or the other way around |
| `WIFIERROR_NO_ANSWER`<br>`WIFIERROR_REFUSED`<br>`WIFIERROR_LOST` | The access point does not answer, does not want this system, or is not heard anymore |
| `WIFIERROR_KEY` | The password is wrong |
| `WIFIERROR_ADAPTER` | The adapter does not work |

`WIFI_MAX_NAME` is 32 and `WIFI_MAX_PASSWORD` 64. `WIFICONNECT` is what `Connect()` gives to the [system call](SystemCalls.md): `sName`, `sPassword` and `bSave`.

## TcpConnection

| Member | What it does |
|---|---|
| `bool Connect(uint uIp, uint uPort, uint uTimeout)` | Connects, after closing the one that was open |
| `void Close()`<br>`bool IsOpen()` | Sends what is left and closes it |
| `uint Send(const void *pIn, uint uBytes)` | Returns `uBytes`, or `NET_ERROR`. Can wait for the other side |
| `bool SendText(const char *sText)` | The same for text |
| `uint Receive(void *pOut, uint uMaxBytes, uint uTimeout)` | What has come until now: the number of bytes, 0 when the other side closed it, `NET_TIMEOUT` or `NET_ERROR` |
| `bool ReceiveExact(void *pOut, uint uBytes, uint uTimeout)` | Waits for all of it |
| `bool ReceiveLine(char *sOut, uint uMaxSize, uint uTimeout)` | Waits for a line, and leaves out the `\r\n`. `false` if it is too long |
| `bool GetPeer(SYSNETPEER *pOut)` | A `SYSNETPEER`: `uLocalIp`, `uLocalPort`, `uRemoteIp`, `uRemotePort` |

TCP is a stream: one `Send()` can arrive in pieces, and two can arrive as one. Use `ReceiveExact()` and `ReceiveLine()`, or Packets.
`IsOpen()` only says that this side has not closed it.

## TcpListener

| Member | What it does |
|---|---|
| `bool Listen(uint uPort)` | Takes the port. `false` if it is in use |
| `bool Accept(TcpConnection *pConnection, uint uTimeout)` | Waits for the next connection. `false` if none came |
| `void Close()`<br>`bool IsOpen()` | Stops listening. Connections stay |

Up to 16 connections wait until `Accept()`.

## UdpSocket

| Member | What it does |
|---|---|
| `bool Open(uint uPort)` | Takes the port. 0 picks a free one |
| `uint Send(uint uIp, uint uPort, const void *pIn, uint uBytes)` | Returns `uBytes`, `NET_TIMEOUT` if the receiver was not found, or `NET_ERROR`. At most `NET_UDP_MAX_DATA` (1472) bytes |
| `uint Receive(void *pOut, uint uMaxBytes, uint uTimeout, SYSNETPEER *pFrom)` | The bytes of one datagram, cut off at `uMaxBytes`, or `NET_TIMEOUT` or `NET_ERROR`. `&From` can be `NULL` |
| `bool GetPeer(SYSNETPEER *pOut)` | The local port, and who sent the last datagram |
| `void Close()`<br>`bool IsOpen()` | Gives the port back |

There are 32 UDP ports in all applications together. A datagram can get lost, also when it was sent: ask again after a timeout.

## Addresses and settings as text

`Common/IpAddress.h` and `Common/NetworkSettings.h`. Every application has them.

| Function | What it does |
|---|---|
| `bool ParseIpAddress(const char *sText, uint *pOut)` | The address of a text like `10.0.0.1`. `false` if it is something else |
| `bool ParseNetworkSettings(char *sText, NETWORKSETTINGS *pOut)` | Reads the text of [`System\Network.yaml`](../Guide/Network.md), which it changes. `false` with the error, and DHCP in `Info`, if something is wrong |

| Member of `NETWORKSETTINGS` | Meaning |
|---|---|
| `SYSNETINFO Info` | For `Network::Configure()`. `uIp` is 0 for DHCP, and then the rest is too, except `uDns` |
| `uint uErrorLine`<br>`const char *sError` | The error and its line, from 1. The line is 0 if it is about the whole file, and `sError` is `NULL` if there is none |

`NETWORK_SETTINGS_FILE` is the path of the file, and `NETWORK_SETTINGS_SIZE` (8192) the most bytes that it can have.

## Connections of all processes

| Member of `NETCONNECTIONINFO` | Meaning |
|---|---|
| `uint uProcess` | 0 if its process has closed it already |
| `uint uState` | `NETSTATE_UDP` (1), `NETSTATE_LISTENING` (2), `NETSTATE_CONNECTING` (3), `NETSTATE_CONNECTED` (4) or `NETSTATE_CLOSING` (5). `NETCONNECTIONSTATE` is the `enum` |
| `uint uLocalPort` | |
| `uint uRemoteIp`<br>`uint uRemotePort` | The other end. 0 for the first two states |

## Constants

| Constant | Value | Meaning |
|---|---|---|
| `NET_ERROR` | 0xFFFFFFFF | It failed, or Ctrl+C was pressed |
| `NET_TIMEOUT` | 0xFFFFFFFE | The time was up |
| `NET_UDP_MAX_DATA` | 1472 | The most data of a datagram |
| `NET_DNS_SERVERS` | 3 | The most DNS servers |
| `IP_TEXT_SIZE` | 16 | Room for an address as text |

For HTTPS and other encrypted connections, use [TlsConnection](../Libraries/Tls.md). There is no IPv6.
