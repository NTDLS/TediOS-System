# Network

TCP/IP over the first network card. The address comes from DHCP while TediOS starts, or from
[`System\Network.yaml`](../Guide/Network.md). `ipconfig` displays it.

| Class | Header | For |
|---|---|---|
| [Network](#network) | `API/Network.h` | Addresses, names, ping |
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
			Client.SendText("Hello from TediOS\r\n");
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
| `bool Configure(const SYSNETINFO *pIn)` | A fixed address, from `uIp`, `uMask`, `uGateway` and `uDns`, until TediOS starts again |
| `bool WaitForAddress(SYSNETINFO *pOut)` | Waits until the PC has an address, for a server that starts with TediOS. `false` without a network card, or after Ctrl+C |
| `bool UseDhcp()` | Asks DHCP for an address, for at most 10 seconds |
| `bool Resolve(const char *sName, uint *pIp)` | The address of a name like `example.com`. Also takes `10.0.0.1` |
| `uint Ping(uint uIp, uint uTimeout, uint uSequence)` | Milliseconds, or `NET_TIMEOUT` or `NET_ERROR` |
| `void FormatIp(uint uIp, char *sOut)` | Makes `10.0.0.1` of it. `sOut` needs `IP_TEXT_SIZE` (16) characters |
| `bool ParseIp(const char *sText, uint *pOut)` | The other way around |

| Member of `SYSNETINFO` | Meaning |
|---|---|
| `char sCard[32]`<br>`byte uMac[6]` | The name of the card, and its 6 bytes |
| `bool bDhcp`<br>`bool bConfigured` | The address came from DHCP, and there is one |
| `bool bNoLink` | No cable is connected. Only adapters on USB can tell, it is `false` for all others |
| `uint uIp`<br>`uint uMask`<br>`uint uGateway` | The addresses |
| `uint uDns[NET_DNS_SERVERS]` | The DNS servers, 0 for those that are not there |
| `bool bOwnDns` | The DNS servers were set, and do not come from DHCP |
| `uint uFramesIn`<br>`uint uFramesOut` | How much went through it |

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

There are 8 UDP ports in all applications together. A datagram can get lost, also when it was sent: ask again after a timeout.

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
