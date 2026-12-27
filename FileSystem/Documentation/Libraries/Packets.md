# Packets: messages over TCP

`Source/Common/Packets` sends messages over TCP, so an application never has to find where one message ends and the next
begins. It is opt-in: an application names it in its `Build.bat`, and `SHA1` too if it checks passwords:

```
CALL "%~dp0..\..\Common\BuildApplication.bat" "%~dp0" FileServ Packets SHA1
```

and includes `Common/Packets/Packets.h`. FILESERV is the application that uses it, see
[FileServ-Protocol.md](../Protocols/FileServ-Protocol.md).

| Class | What it does |
|---|---|
| `Packet` | One message: a type, an id, and data that grows as values are put in. |
| `PacketConnection` | Sends and receives whole packets over a `TcpConnection`. |
| `PacketServer`, `PacketSession` | Listens on a port; each client gets a session on a thread of its own. |
| `PacketAuth` | A password that is checked without being sent. |

## Packet

Values are put in and taken out in the same order:

```cpp
Packet Out(MSG_RENAME);
Out.PutString("C:\\Old.txt");
Out.PutString("C:\\New.txt");
Connection.Send(&Out);
```

```cpp
char sFrom[APPLICATION_MAX_PATH];
In.GetString(sFrom, sizeof(sFrom));
uint uFlags = In.GetUInt();
if(In.Failed()) ...	//Something was missing or did not fit: once, at the end.
```

A `Get` past the end, or a string that does not fit with its 0, gives 0 or `""` and sets `Failed()`, so an application reads everything and
checks once.

| Member | What it does |
|---|---|
| `Packet()`<br>`Packet(ushort uType, uint uId = 0)`<br>`void Reset(ushort uType, uint uId = 0)` | An empty one |
| `ushort Type()`<br>`uint Id()`<br>`void SetId(uint uId)` | What it is. The application decides the types. An answer copies the id of its request |
| `bool PutByte(byte uValue)`<br>`bool PutBool(bool bValue)`<br>`bool PutUShort(ushort uValue)`<br>`bool PutUInt(uint uValue)`<br>`bool PutUInt64(ui64 uValue)`<br>`bool PutString(const char *sText)` | Adds a value. `false` if there was no memory: then `Failed()` is `true` too. `NULL` is an empty text |
| `bool PutBlock(const void *pData, uint uBytes)` | Adds a size and that many bytes |
| `bool PutBytes(const void *pData, uint uBytes)` | Adds only the bytes: the reader must know how many |
| `byte *Reserve(uint uBytes)` | Adds room and returns a pointer to it, to fill in. `NULL` without memory |
| `byte GetByte()`<br>`bool GetBool()`<br>`ushort GetUShort()`<br>`uint GetUInt()`<br>`bool GetString(char *sOut, uint uMaxSize)`<br>`bool GetBytes(void *pOut, uint uBytes)` | Takes out the next value |
| `const byte *GetBlock(uint *uBytes)` | A pointer to the bytes in the packet, without copying them. `NULL` if they are not all there |
| `bool Failed()` | Something went wrong since the start |
| `uint Remaining()`<br>`void Rewind()` | How much is left to read, and reading from the start again |
| `uint Size()`<br>`const byte *Data()` | All of the data |

A packet can not be copied, it owns its buffer.

## PacketConnection

```cpp
PacketConnection Server;
if(Server.Connect(uIp, 2424, 5000))
{
	Packet Ask(MSG_HELLO);
	Server.Send(&Ask);
	Packet Answer;
	if(Server.Receive(&Answer, 10000)) ...
}
```

`Receive()` waits up to its timeout for a packet to begin (`WAIT_FOREVER` for no limit), then up to 30 seconds for the
rest of it (`PACKET_DATA_TIMEOUT`). It returns false if the time was up (`TimedOut()` is true, the connection is still good), or if the connection
ended, failed or sent a packet larger than `MaxSize()` (1 MB by default): those close it, so a bad peer can not make the
application use all of its memory. Every wait also ends with Ctrl+C.

| Member | What it does |
|---|---|
| `bool Connect(uint uIp, uint uPort, uint uTimeout)`<br>`void Close()`<br>`bool IsOpen()`<br>`bool GetPeer(SYSNETPEER *pOut)` | Like [TcpConnection](../API/Network.md#tcpconnection) |
| `bool Send(Packet *pPacket)`<br>`bool Receive(Packet *pPacket, uint uTimeout)`<br>`bool TimedOut()` | See above |
| `void SetMaxSize(uint uBytes)`<br>`uint MaxSize()` | The most data that it takes, `PACKET_MAX_SIZE` (1 MB) at first |
| `TcpConnection Tcp` | The connection itself |

## PacketServer

An application derives a session class with `OnPacket()`, and a server class that makes them:

```cpp
#include "Common/Packets/Packets.h"
#include "Common/sprintf.H"

class EchoSession : public PacketSession {
protected:
	virtual bool OnPacket(Packet *pIn)
	{
		return this->Connection.Send(pIn);	//False ends the session.
	}
};

class EchoServer : public PacketServer {
protected:
	virtual PacketSession *NewSession(void) { return new EchoSession(); }
};

extern "C" int ApplicationMain(void)
{
	EchoServer Server;
	if(!Server.Start(7, 8))					//The port, and the most clients at once.
	{
		printf("\nThe port is in use, or there is no network.");
		return 1;
	}
	Server.Run();							//Until Stop() or Ctrl+C.
	return 0;
}
```

A session can also override `OnOpen()`, `OnIdle()` with `IdleTime()` (how long it waits for a packet before `OnIdle()`;
returning false closes it), and `OnClose()`. A client that comes when the server has as many as `Start()` allows gets
one `PACKET_BUSY` packet and is closed; `OnRefused()` hears of it. `Run()` frees the sessions that ended as it goes,
and when it returns, every session has ended: Ctrl+C closes their connections. Sessions run at the same time, so what
they share needs a `Mutex`. Each thread has a stack of 64 KB, so large buffers belong in the heap.

| Member of `PacketServer` | What it does |
|---|---|
| `bool Start(uint uPort, uint uMaxClients)` | Takes the port. `false` if it is in use, or there is no network |
| `void Run()`<br>`void Stop()`<br>`bool Stopping()` | Takes clients until `Stop()`, Ctrl+C or an error |
| `uint ClientCount()`<br>`uint Port()` | How many there are now, and the port |
| `PacketSession *NewSession()` | To override: a new session |
| `void OnRefused(PacketConnection *pClient)` | To override: there were too many |

| Member of `PacketSession` | What it does |
|---|---|
| `PacketConnection Connection` | Its `PacketConnection` |
| `uint Number()`<br>`PacketServer *Server()` | 1 for the first client, then 2, and the server |
| `bool OnOpen()`<br>`bool OnPacket(Packet *pIn)`<br>`bool OnIdle()`<br>`uint IdleTime()`<br>`void OnClose()` | To override, see above |

## PacketAuth

For an application that names `SHA1` as well.

The server sends `PACKET_CHALLENGE_SIZE` (20) random bytes; the client answers with SHA1(challenge + password), and
`PacketAuth::Check()` compares it with its own. Someone who listens learns neither the password nor an answer that works
again. `PacketAuth::MakeChallenge()` makes the bytes, and `PacketAuth::Answer()` the `PACKET_ANSWER_SIZE` (20) bytes of the answer. Make a new challenge after a wrong one. The data itself is not encrypted, so this is for a local network.

| Function | What it does |
|---|---|
| `void MakeChallenge(byte *pOut)` | For the server: `PACKET_CHALLENGE_SIZE` (20) random bytes, others for each client |
| `void Answer(const byte *pChallenge, const char *sPassword, byte *pOut)` | For the client: `PACKET_ANSWER_SIZE` (20) bytes to send back |
| `bool Check(const byte *pChallenge, const char *sPassword, const byte *pAnswer)` | For the server: is that the answer for this challenge and password? |

## On the wire

Every packet is a header of `PACKET_HEADER_SIZE` (12) bytes and then its data. All numbers are little-endian, like on x86 and in .NET.

| Offset | Size | |
|---|---|---|
| 0 | 4 | The size of the data, without the header |
| 4 | 2 | The type, which the application decides. 0xFF00 and above are for the library: 0xFF00 is `PACKET_BUSY`. |
| 6 | 2 | Flags, 0 for now |
| 8 | 4 | The id. An application sets it in a request, and the answer copies it. |

In the data, a `ushort` is 2 bytes, a `uint` 4, a `bool` 1 byte (0 or 1). A string is a `uint` with its length and then
its bytes, without a 0; TediOS knows no Unicode, so they are Latin-1. A block is a `uint` with its size and then the
bytes. `Tools/FileTransfer/Protocol/Packet.cs` reads and writes the same format in C#.

## TCP in the kernel

Sockets are made when they are first needed, up to 16,384 for the whole system, and kept for reuse. Each one in use has
a send and a receive buffer of 16 to 256 KB, which are freed when it closes; without the memory for them, a connection is
refused. Up to 16 connections can wait for `Accept()` on a listening port. `Send()` sends everything or fails, and
`Receive()` returns whatever has arrived, which can be less than asked: `TcpConnection::ReceiveExact()` waits for all of
it, and `ReceiveLine()` reads up to a line feed.
