////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Sockets, poll() and select(), and the names of systems, on the network calls of TightOS. A socket is a file number, see Descriptors.h.

    A socket gets a handle of the network when bind(), listen(), connect() or the first datagram needs one. That of TCP is a connection or a port that
        waits for them, never both, so bind() only remembers the port.

    Where this is not as on other systems:
    - Only IPv4.
    - socketpair() and pipe() are connections of the system to itself. So they also work with poll().
    - The options of TCP and the sizes of the buffers are chosen by the system: setsockopt() accepts them, and nothing changes.
    - MSG_PEEK shows what one read of the network got, at most PEEK_BYTES.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Descriptors.h"
#include <stdio.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/tcp.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/uio.h>
#include <poll.h>
#include "../Application/API/Keyboard.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PEEK_BYTES			4096u
#define CONNECT_TIME		30000u	//How long a connect() that waits tries.
#define REFUSED_TIME		10000u	//A connection that failed later than this had no answer, and was not refused.
#define BUFFER_BYTES		65536	//What SO_SNDBUF and SO_RCVBUF say.

struct SOCKETSTATE {
	int iFamily;
	int iType;				//SOCK_STREAM or SOCK_DGRAM
	bool bListening;
	bool bConnecting;		//connect() has not finished.
	bool bConnected;
	bool bShutRead;
	bool bShutWrite;
	bool bBound;
	uint uBoundIp;			//Like s_addr.
	uint uBoundPort;		//As the computer has numbers.
	uint uPeerIp;
	uint uPeerPort;
	int iError;				//For SO_ERROR.
	uint uConnectStart;
	uint uReceiveTime;		//SO_RCVTIMEO in milliseconds, WAIT_FOREVER for none.
	uint uSendTime;
	byte *pPeek;			//What MSG_PEEK showed and was not read yet.
	uint uPeekFirst;
	uint uPeekBytes;
	SYSNETPEER PeekFrom;	//For a datagram.
};

const struct in6_addr in6addr_any = IN6ADDR_ANY_INIT;
const struct in6_addr in6addr_loopback = IN6ADDR_LOOPBACK_INIT;
int h_errno;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The socket of a used file, NULL with errno if it is none.
static SOCKETSTATE *SocketOf(const UsedFile &File)
{
	if(!File.Get())
	{
		return NULL;
	}
	if(File->Kind != KIND_SOCKET)
	{
		errno = ENOTSOCK;
		return NULL;
	}
	return File->pSocket;
}

//A new socket with a file number, -1 with errno. uHandle is 0 or a connection that it gets.
static int NewSocket(int iFamily, int iType, int iFlags, uint uHandle)
{
	OPENFILE *pFile = (OPENFILE *)calloc(1, sizeof(OPENFILE));
	SOCKETSTATE *pSocket = (SOCKETSTATE *)calloc(1, sizeof(SOCKETSTATE));
	if(!pFile || !pSocket)
	{
		free(pFile);
		free(pSocket);
		if(uHandle)
		{
			SysCall(SYS_NET_CLOSE, uHandle);
		}
		return Newlib::Fail(ENOMEM);
	}
	pSocket->iFamily = iFamily;
	pSocket->iType = iType;
	pSocket->uReceiveTime = WAIT_FOREVER;
	pSocket->uSendTime = WAIT_FOREVER;
	pSocket->bConnected = uHandle != 0;
	pFile->Kind = KIND_SOCKET;
	pFile->uReferences = 1;
	pFile->iFlags = O_RDWR | (iFlags & O_NONBLOCK);
	pFile->uHandle = uHandle;
	pFile->pSocket = pSocket;
	const int iFile = Newlib::AddNumber(pFile, 0);
	if(iFile < 0)
	{
		Newlib::ReleaseFile(pFile);
		return Newlib::Fail(EMFILE);
	}
	return iFile;
}

bool Newlib::CloseSocket(OPENFILE *pFile)
{
	free(pFile->pSocket->pPeek);
	free(pFile->pSocket);
	return !pFile->uHandle || SysCall(SYS_NET_CLOSE, pFile->uHandle) != 0;
}

//A datagram socket gets its port when something first needs it. 0, or -1 with errno.
static int NeedUdp(OPENFILE *pFile)
{
	MutexGuard Guard(&pFile->Lock);
	if(pFile->uHandle)
	{
		return 0;
	}
	pFile->uHandle = SysCall(SYS_NET_UDP_OPEN, pFile->pSocket->uBoundPort);
	return pFile->uHandle ? 0 : Newlib::Fail(pFile->pSocket->uBoundPort ? EADDRINUSE : EMFILE);
}

//What is so of one handle right now, NETPOLL_*.
static uint EventsNow(uint uHandle)
{
	NETPOLL Item = { uHandle, NETPOLL_IN | NETPOLL_OUT, 0 };
	SysCall(SYS_NET_POLL, (uintptr_t)&Item, 1, 0);
	return Item.uReady;
}

//Has a connect() that did not wait finished? pFile->Lock is held.
static void CheckConnect(OPENFILE *pFile)
{
	SOCKETSTATE *pSocket = pFile->pSocket;
	if(!pSocket->bConnecting)
	{
		return;
	}
	const uint uEvents = EventsNow(pFile->uHandle);
	if(uEvents & NETPOLL_ERROR)
	{
		pSocket->iError = (GetTickCount() - pSocket->uConnectStart >= REFUSED_TIME) ? ETIMEDOUT : ECONNREFUSED;
		pSocket->bConnecting = false;
	}
	else if(uEvents & NETPOLL_OUT)
	{
		pSocket->bConnected = true;
		pSocket->bConnecting = false;
	}
}

//An address of the application. 0, or -1 with errno.
static int ReadAddress(const struct sockaddr *pAddress, socklen_t uLength, uint *pIp, uint *pPort)
{
	if(!pAddress || uLength < sizeof(struct sockaddr_in))
	{
		return Newlib::Fail(EINVAL);
	}
	const struct sockaddr_in *pIn = (const struct sockaddr_in *)pAddress;
	if(pIn->sin_family != AF_INET)
	{
		return Newlib::Fail(EAFNOSUPPORT);
	}
	*pIp = pIn->sin_addr.s_addr;
	*pPort = ntohs(pIn->sin_port);
	return 0;
}

//As much of it as fits, and *puLength becomes its real size, as these functions do.
static void WriteAddress(struct sockaddr *pAddress, socklen_t *puLength, uint uIp, uint uPort)
{
	if(!pAddress || !puLength)
	{
		return;
	}
	struct sockaddr_in In;
	memset(&In, 0, sizeof(In));
	In.sin_family = AF_INET;
	In.sin_port = htons(uPort);
	In.sin_addr.s_addr = uIp;
	memcpy(pAddress, &In, (*puLength < sizeof(In)) ? *puLength : sizeof(In));
	*puLength = sizeof(In);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int socket(int iFamily, int iType, int)
{
	const int iKind = iType & ~(SOCK_NONBLOCK | SOCK_CLOEXEC);
	if(iFamily != AF_INET)
	{
		return Newlib::Fail(EAFNOSUPPORT);
	}
	if(iKind != SOCK_STREAM && iKind != SOCK_DGRAM)
	{
		return Newlib::Fail(EPROTOTYPE);
	}
	return NewSocket(iFamily, iKind, (iType & SOCK_NONBLOCK) ? O_NONBLOCK : 0, 0);
}

//Two connected sockets: handles for both ends of a connection of the system to itself. 0, or -1 with errno.
static int ConnectPair(int iType, uint *pTwo)
{
	const uint uLoopback = htonl(INADDR_LOOPBACK);
	SYSNETPEER Peer, Other;
	if(iType == SOCK_DGRAM)
	{
		pTwo[0] = SysCall(SYS_NET_UDP_OPEN, 0);
		pTwo[1] = SysCall(SYS_NET_UDP_OPEN, 0);
		return (pTwo[0] && pTwo[1]) ? 0 : -1;
	}
	const uint uListener = SysCall(SYS_NET_LISTEN, 0);
	if(!uListener || !SysCall(SYS_NET_GETPEER, uListener, (uintptr_t)&Peer))
	{
		return -1;
	}
	pTwo[0] = SysCall(SYS_NET_CONNECT, uLoopback, Peer.uLocalPort, CONNECT_TIME);
	pTwo[1] = 0;
	if(pTwo[0] && SysCall(SYS_NET_GETPEER, pTwo[0], (uintptr_t)&Peer))
	{
		//Somebody else could have connected to the port: only the one that answers to ours is good.
		while((pTwo[1] = SysCall(SYS_NET_ACCEPT, uListener, CONNECT_TIME)) != 0)
		{
			if(SysCall(SYS_NET_GETPEER, pTwo[1], (uintptr_t)&Other) && Other.uRemotePort == Peer.uLocalPort
				&& (Other.uRemoteIp & 0xFF) == 127)
			{
				break;
			}
			SysCall(SYS_NET_CLOSE, pTwo[1]);
		}
	}
	SysCall(SYS_NET_CLOSE, uListener);
	return (pTwo[0] && pTwo[1]) ? 0 : -1;
}

extern "C" int socketpair(int iFamily, int iType, int, int iFiles[2])
{
	const int iKind = iType & ~(SOCK_NONBLOCK | SOCK_CLOEXEC);
	if(iFamily != AF_UNIX && iFamily != AF_INET)
	{
		return Newlib::Fail(EAFNOSUPPORT);
	}
	if(iKind != SOCK_STREAM && iKind != SOCK_DGRAM)
	{
		return Newlib::Fail(EPROTOTYPE);
	}
	uint uTwo[2] = { 0, 0 };
	if(ConnectPair(iKind, uTwo) != 0)
	{
		for(uint uEnd = 0; uEnd < 2; uEnd++)
		{
			if(uTwo[uEnd])
			{
				SysCall(SYS_NET_CLOSE, uTwo[uEnd]);
			}
		}
		return Newlib::Fail(EMFILE);
	}
	for(uint uEnd = 0; uEnd < 2; uEnd++)
	{
		iFiles[uEnd] = NewSocket(iFamily, iKind, (iType & SOCK_NONBLOCK) ? O_NONBLOCK : 0, uTwo[uEnd]);
		if(iFiles[uEnd] < 0)
		{
			if(uEnd == 0)
			{
				SysCall(SYS_NET_CLOSE, uTwo[1]);
			}
			else{
				close(iFiles[0]);
			}
			return -1;
		}
	}
	if(iKind == SOCK_DGRAM)
	{
		for(uint uEnd = 0; uEnd < 2; uEnd++)
		{
			SYSNETPEER Peer;
			UsedFile File(iFiles[uEnd]);
			SysCall(SYS_NET_GETPEER, uTwo[1 - uEnd], (uintptr_t)&Peer);
			File->pSocket->uPeerIp = htonl(INADDR_LOOPBACK);
			File->pSocket->uPeerPort = Peer.uLocalPort;
		}
	}
	return 0;
}

//What is written to the second number is read from the first one.
extern "C" int pipe(int iFiles[2])
{
	if(socketpair(AF_UNIX, SOCK_STREAM, 0, iFiles) != 0)
	{
		return -1;
	}
	UsedFile Reader(iFiles[0]);
	UsedFile Writer(iFiles[1]);
	Reader->iFlags = O_RDONLY;
	Writer->iFlags = O_WRONLY;
	Writer->pSocket->bShutRead = true;
	return 0;
}

extern "C" int bind(int iFile, const struct sockaddr *pAddress, socklen_t uLength)
{
	uint uIp, uPort;
	UsedFile File(iFile);
	SOCKETSTATE *pSocket = SocketOf(File);
	if(!pSocket || ReadAddress(pAddress, uLength, &uIp, &uPort) != 0)
	{
		return -1;
	}
	{
		MutexGuard Guard(&File->Lock);
		if(pSocket->bBound || File->uHandle)
		{
			return Newlib::Fail(EINVAL);
		}
		pSocket->bBound = true;
		pSocket->uBoundIp = uIp;
		pSocket->uBoundPort = uPort;
	}
	if(pSocket->iType == SOCK_DGRAM && NeedUdp(File.Get()) != 0) //Now: it can receive from here on.
	{
		pSocket->bBound = false;
		return -1;
	}
	return 0;
}

extern "C" int listen(int iFile, int)
{
	UsedFile File(iFile);
	SOCKETSTATE *pSocket = SocketOf(File);
	if(!pSocket)
	{
		return -1;
	}
	if(pSocket->iType != SOCK_STREAM)
	{
		return Newlib::Fail(EOPNOTSUPP);
	}
	MutexGuard Guard(&File->Lock);
	if(pSocket->bListening)
	{
		return 0;
	}
	if(File->uHandle)
	{
		return Newlib::Fail(EINVAL);
	}
	File->uHandle = SysCall(SYS_NET_LISTEN, pSocket->uBoundPort);
	if(!File->uHandle)
	{
		return Newlib::Fail(EADDRINUSE);
	}
	pSocket->bListening = true;
	return 0;
}

extern "C" int accept4(int iFile, struct sockaddr *pAddress, socklen_t *puLength, int iFlags)
{
	UsedFile File(iFile);
	SOCKETSTATE *pSocket = SocketOf(File);
	if(!pSocket)
	{
		return -1;
	}
	if(!pSocket->bListening)
	{
		return Newlib::Fail(EINVAL);
	}
	const uint uTime = (File->iFlags & O_NONBLOCK) ? 0 : pSocket->uReceiveTime;
	const uint uHandle = SysCall(SYS_NET_ACCEPT, File->uHandle, uTime);
	if(!uHandle)
	{
		return Newlib::CheckBreak() ? -1 : Newlib::Fail(EAGAIN);
	}
	SYSNETPEER Peer;
	memset(&Peer, 0, sizeof(Peer));
	SysCall(SYS_NET_GETPEER, uHandle, (uintptr_t)&Peer);
	const int iNew = NewSocket(AF_INET, SOCK_STREAM, (iFlags & SOCK_NONBLOCK) ? O_NONBLOCK : 0, uHandle);
	if(iNew >= 0)
	{
		UsedFile New(iNew);
		New->pSocket->uPeerIp = Peer.uRemoteIp;
		New->pSocket->uPeerPort = Peer.uRemotePort;
		WriteAddress(pAddress, puLength, Peer.uRemoteIp, Peer.uRemotePort);
	}
	return iNew;
}

extern "C" int accept(int iFile, struct sockaddr *pAddress, socklen_t *puLength)
{
	return accept4(iFile, pAddress, puLength, 0);
}

extern "C" int connect(int iFile, const struct sockaddr *pAddress, socklen_t uLength)
{
	uint uIp, uPort;
	UsedFile File(iFile);
	SOCKETSTATE *pSocket = SocketOf(File);
	if(!pSocket || ReadAddress(pAddress, uLength, &uIp, &uPort) != 0)
	{
		return -1;
	}
	uIp = uIp ? uIp : htonl(INADDR_LOOPBACK); //"Any" is this system.
	if(pSocket->iType == SOCK_DGRAM)
	{
		if(NeedUdp(File.Get()) != 0)
		{
			return -1;
		}
		pSocket->uPeerIp = uIp;
		pSocket->uPeerPort = uPort;
		pSocket->bConnected = true;
		return 0;
	}

	const bool bNonBlocking = (File->iFlags & O_NONBLOCK) != 0;
	MutexGuard Guard(&File->Lock);
	CheckConnect(File.Get());
	if(pSocket->bConnected)
	{
		return Newlib::Fail(EISCONN);
	}
	if(pSocket->bConnecting)
	{
		return Newlib::Fail(EALREADY);
	}
	if(pSocket->bListening || File->uHandle) //A connection that failed stays failed.
	{
		return Newlib::Fail(pSocket->iError ? pSocket->iError : EINVAL);
	}
	const uint uStart = GetTickCount();
	const uint uHandle = SysCall(SYS_NET_CONNECT, uIp, uPort, (pSocket->uSendTime == WAIT_FOREVER) ? CONNECT_TIME : pSocket->uSendTime,
		bNonBlocking ? NET_NOWAIT : 0);
	if(!uHandle)
	{
		if(Newlib::CheckBreak())
		{
			return -1;
		}
		const bool bTimedOut = GetTickCount() - uStart >= REFUSED_TIME;
		return Newlib::Fail(bNonBlocking ? ENETUNREACH : bTimedOut ? ETIMEDOUT : ECONNREFUSED);
	}
	File->uHandle = uHandle;
	pSocket->uPeerIp = uIp;
	pSocket->uPeerPort = uPort;
	if(!bNonBlocking)
	{
		pSocket->bConnected = true;
		return 0;
	}
	pSocket->bConnecting = true;
	pSocket->uConnectStart = uStart;
	return Newlib::Fail(EINPROGRESS);
}

extern "C" int shutdown(int iFile, int iHow)
{
	UsedFile File(iFile);
	SOCKETSTATE *pSocket = SocketOf(File);
	if(!pSocket)
	{
		return -1;
	}
	if(iHow != SHUT_RD && iHow != SHUT_WR && iHow != SHUT_RDWR)
	{
		return Newlib::Fail(EINVAL);
	}
	MutexGuard Guard(&File->Lock);
	CheckConnect(File.Get());
	if(!pSocket->bConnected)
	{
		return Newlib::Fail(ENOTCONN);
	}
	if(iHow != SHUT_WR)
	{
		pSocket->bShutRead = true;
	}
	if(iHow != SHUT_RD && !pSocket->bShutWrite)
	{
		pSocket->bShutWrite = true;
		if(pSocket->iType == SOCK_STREAM)
		{
			SysCall(SYS_NET_SHUTDOWN, File->uHandle);
		}
	}
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" ssize_t sendto(int iFile, const void *pData, size_t uBytes, int iFlags, const struct sockaddr *pAddress, socklen_t uLength)
{
	UsedFile File(iFile);
	SOCKETSTATE *pSocket = SocketOf(File);
	if(!pSocket || Newlib::CheckBreak())
	{
		return -1;
	}
	if(pSocket->iType == SOCK_DGRAM)
	{
		uint uIp = pSocket->uPeerIp, uPort = pSocket->uPeerPort;
		if(pAddress && ReadAddress(pAddress, uLength, &uIp, &uPort) != 0)
		{
			return -1;
		}
		if(!uPort)
		{
			return Newlib::Fail(EDESTADDRREQ);
		}
		if(uBytes > NET_UDP_MAX_DATA)
		{
			return Newlib::Fail(EMSGSIZE);
		}
		if(NeedUdp(File.Get()) != 0)
		{
			return -1;
		}
		const uint uSent = SysCall(SYS_NET_UDP_SEND, File->uHandle, uIp, uPort, (uintptr_t)pData, uBytes);
		return (uSent == NET_TIMEOUT) ? Newlib::Fail(EHOSTUNREACH) : (uSent == NET_ERROR) ? Newlib::Fail(ENETUNREACH) : (ssize_t)uSent;
	}

	{
		MutexGuard Guard(&File->Lock);
		CheckConnect(File.Get());
		if(pSocket->bConnecting)
		{
			return Newlib::Fail(EAGAIN);
		}
		if(!pSocket->bConnected)
		{
			return Newlib::Fail(pSocket->iError ? pSocket->iError : ENOTCONN);
		}
		if(pSocket->bShutWrite)
		{
			return Newlib::Fail(EPIPE);
		}
	}
	const bool bNonBlocking = (File->iFlags & O_NONBLOCK) || (iFlags & MSG_DONTWAIT);
	const uint uPart = (uBytes > 0x40000000u) ? 0x40000000u : (uint)uBytes;
	const uint uSent = SysCall(SYS_NET_SEND, File->uHandle, (uintptr_t)pData, uPart, bNonBlocking ? NET_NOWAIT : 0);
	if(uSent == NET_TIMEOUT)
	{
		return Newlib::Fail(EAGAIN);
	}
	if(uSent == NET_ERROR)
	{
		return Newlib::CheckBreak() ? -1 : Newlib::Fail(EPIPE);
	}
	return uSent;
}

extern "C" ssize_t send(int iFile, const void *pData, size_t uBytes, int iFlags)
{
	return sendto(iFile, pData, uBytes, iFlags, NULL, 0);
}

//One datagram from the one that the socket is connected to, if it is. Returns its bytes, or -1 with errno.
static ssize_t ReceiveDatagram(OPENFILE *pFile, void *pOut, size_t uBytes, uint uTime, SYSNETPEER *pFrom)
{
	const SOCKETSTATE *pSocket = pFile->pSocket;
	const uint uStart = GetTickCount();
	for(;;)
	{
		const uint uPassed = GetTickCount() - uStart;
		const uint uLeft = (uTime == WAIT_FOREVER) ? WAIT_FOREVER : (uPassed < uTime) ? uTime - uPassed : 0;
		const uint uGot = SysCall(SYS_NET_UDP_RECEIVE, pFile->uHandle, (uintptr_t)pOut, uBytes, uLeft, (uintptr_t)pFrom);
		if(uGot == NET_TIMEOUT)
		{
			return Newlib::CheckBreak() ? -1 : Newlib::Fail(EAGAIN);
		}
		if(uGot == NET_ERROR)
		{
			return Newlib::Fail(EBADF);
		}
		if(!pSocket->bConnected || (pFrom->uRemoteIp == pSocket->uPeerIp && pFrom->uRemotePort == pSocket->uPeerPort))
		{
			return uGot;
		}
	}
}

//From a stream, waiting at most uTime for the first byte. Returns the bytes, 0 at the end, or -1 with errno.
static ssize_t ReceiveStream(OPENFILE *pFile, void *pOut, size_t uBytes, uint uTime)
{
	const uint uPart = (uBytes > 0x40000000u) ? 0x40000000u : (uint)uBytes;
	const uint uGot = SysCall(SYS_NET_RECEIVE, pFile->uHandle, (uintptr_t)pOut, uPart, uTime);
	if(uGot == NET_TIMEOUT)
	{
		return Newlib::CheckBreak() ? -1 : Newlib::Fail(EAGAIN);
	}
	return (uGot == NET_ERROR) ? Newlib::Fail(ECONNRESET) : (ssize_t)uGot;
}

extern "C" ssize_t recvfrom(int iFile, void *pOut, size_t uBytes, int iFlags, struct sockaddr *pAddress, socklen_t *puLength)
{
	UsedFile File(iFile);
	SOCKETSTATE *pSocket = SocketOf(File);
	if(!pSocket || Newlib::CheckBreak())
	{
		return -1;
	}
	const bool bDatagram = pSocket->iType == SOCK_DGRAM;
	if(bDatagram)
	{
		if(NeedUdp(File.Get()) != 0)
		{
			return -1;
		}
	}
	else{
		MutexGuard Guard(&File->Lock);
		CheckConnect(File.Get());
		if(pSocket->bConnecting)
		{
			return Newlib::Fail(EAGAIN);
		}
		if(!pSocket->bConnected)
		{
			return Newlib::Fail(pSocket->iError ? pSocket->iError : ENOTCONN);
		}
	}
	if(pSocket->bShutRead || (!uBytes && !bDatagram))
	{
		return 0;
	}
	const uint uTime = ((File->iFlags & O_NONBLOCK) || (iFlags & MSG_DONTWAIT)) ? 0 : pSocket->uReceiveTime;

	//What MSG_PEEK showed comes first.
	File->Lock.Lock();
	if((iFlags & MSG_PEEK) && !pSocket->uPeekBytes)
	{
		if(!pSocket->pPeek && !(pSocket->pPeek = (byte *)malloc(PEEK_BYTES)))
		{
			File->Lock.Unlock();
			return Newlib::Fail(ENOMEM);
		}
		File->Lock.Unlock(); //Not while it waits.
		byte Got[PEEK_BYTES];
		SYSNETPEER From;
		const ssize_t iGot = bDatagram ? ReceiveDatagram(File.Get(), Got, sizeof(Got), uTime, &From)
			: ReceiveStream(File.Get(), Got, (uBytes < sizeof(Got)) ? uBytes : sizeof(Got), uTime);
		if(iGot <= 0 && (!bDatagram || iGot < 0))
		{
			return iGot;
		}
		File->Lock.Lock();
		memcpy(pSocket->pPeek, Got, iGot);
		pSocket->uPeekFirst = 0;
		pSocket->uPeekBytes = iGot;
		pSocket->PeekFrom = From;
	}
	if(pSocket->uPeekBytes)
	{
		const size_t uTake = (uBytes < pSocket->uPeekBytes) ? uBytes : pSocket->uPeekBytes;
		memcpy(pOut, pSocket->pPeek + pSocket->uPeekFirst, uTake);
		if(bDatagram)
		{
			WriteAddress(pAddress, puLength, pSocket->PeekFrom.uRemoteIp, pSocket->PeekFrom.uRemotePort);
		}
		if(!(iFlags & MSG_PEEK))
		{
			pSocket->uPeekFirst += uTake;
			pSocket->uPeekBytes = bDatagram ? 0 : pSocket->uPeekBytes - uTake; //The rest of a datagram is gone.
		}
		File->Lock.Unlock();
		return uTake;
	}
	File->Lock.Unlock();

	if(bDatagram)
	{
		SYSNETPEER From;
		const ssize_t iGot = ReceiveDatagram(File.Get(), pOut, uBytes, uTime, &From);
		if(iGot >= 0)
		{
			WriteAddress(pAddress, puLength, From.uRemoteIp, From.uRemotePort);
		}
		return iGot;
	}
	ssize_t iDone = ReceiveStream(File.Get(), pOut, uBytes, uTime);
	while((iFlags & MSG_WAITALL) && iDone > 0 && (size_t)iDone < uBytes)
	{
		const ssize_t iMore = ReceiveStream(File.Get(), (byte *)pOut + iDone, uBytes - iDone, uTime);
		if(iMore <= 0)
		{
			break;
		}
		iDone += iMore;
	}
	return iDone;
}

extern "C" ssize_t recv(int iFile, void *pOut, size_t uBytes, int iFlags)
{
	return recvfrom(iFile, pOut, uBytes, iFlags, NULL, NULL);
}

//The parts of a message one after the other, or for a datagram all of them as one.
extern "C" ssize_t sendmsg(int iFile, const struct msghdr *pMessage, int iFlags)
{
	UsedFile File(iFile);
	const SOCKETSTATE *pSocket = SocketOf(File);
	if(!pSocket)
	{
		return -1;
	}
	if(pSocket->iType == SOCK_DGRAM)
	{
		byte Datagram[NET_UDP_MAX_DATA];
		size_t uBytes = 0;
		for(int iPart = 0; iPart < pMessage->msg_iovlen; iPart++)
		{
			const struct iovec *pPart = &pMessage->msg_iov[iPart];
			if(pPart->iov_len > sizeof(Datagram) - uBytes)
			{
				return Newlib::Fail(EMSGSIZE);
			}
			memcpy(Datagram + uBytes, pPart->iov_base, pPart->iov_len);
			uBytes += pPart->iov_len;
		}
		return sendto(iFile, Datagram, uBytes, iFlags, (const struct sockaddr *)pMessage->msg_name, pMessage->msg_namelen);
	}
	ssize_t iDone = 0;
	for(int iPart = 0; iPart < pMessage->msg_iovlen; iPart++)
	{
		const struct iovec *pPart = &pMessage->msg_iov[iPart];
		if(!pPart->iov_len)
		{
			continue;
		}
		const ssize_t iSent = send(iFile, pPart->iov_base, pPart->iov_len, iFlags);
		if(iSent < 0)
		{
			return iDone ? iDone : -1;
		}
		iDone += iSent;
		if((size_t)iSent < pPart->iov_len)
		{
			break;
		}
	}
	return iDone;
}

extern "C" ssize_t recvmsg(int iFile, struct msghdr *pMessage, int iFlags)
{
	UsedFile File(iFile);
	const SOCKETSTATE *pSocket = SocketOf(File);
	if(!pSocket)
	{
		return -1;
	}
	pMessage->msg_controllen = 0;
	pMessage->msg_flags = 0;
	byte Datagram[NET_UDP_MAX_DATA];
	const bool bDatagram = pSocket->iType == SOCK_DGRAM;
	socklen_t uLength = pMessage->msg_namelen;
	ssize_t iGot = 0;
	if(bDatagram)
	{
		iGot = recvfrom(iFile, Datagram, sizeof(Datagram), iFlags, (struct sockaddr *)pMessage->msg_name, pMessage->msg_name ? &uLength : NULL);
		if(iGot < 0)
		{
			return -1;
		}
		pMessage->msg_namelen = uLength;
	}
	ssize_t iDone = 0;
	for(int iPart = 0; iPart < pMessage->msg_iovlen; iPart++)
	{
		const struct iovec *pPart = &pMessage->msg_iov[iPart];
		if(bDatagram)
		{
			const size_t uTake = (pPart->iov_len < (size_t)(iGot - iDone)) ? pPart->iov_len : (size_t)(iGot - iDone);
			memcpy(pPart->iov_base, Datagram + iDone, uTake);
			iDone += uTake;
		}
		else if(pPart->iov_len)
		{
			//Only the first one waits.
			const ssize_t iPiece = recv(iFile, pPart->iov_base, pPart->iov_len, iDone ? (iFlags | MSG_DONTWAIT) : iFlags);
			if(iPiece < 0)
			{
				return iDone ? iDone : -1;
			}
			iDone += iPiece;
			if((size_t)iPiece < pPart->iov_len)
			{
				break;
			}
		}
	}
	if(bDatagram && iDone < iGot)
	{
		pMessage->msg_flags = MSG_TRUNC;
	}
	return iDone;
}

//Also for files: one write after the other.
extern "C" ssize_t writev(int iFile, const struct iovec *pParts, int iCount)
{
	ssize_t iDone = 0;
	for(int iPart = 0; iPart < iCount; iPart++)
	{
		if(!pParts[iPart].iov_len)
		{
			continue;
		}
		const ssize_t iWritten = write(iFile, pParts[iPart].iov_base, pParts[iPart].iov_len);
		if(iWritten < 0)
		{
			return iDone ? iDone : -1;
		}
		iDone += iWritten;
		if((size_t)iWritten < pParts[iPart].iov_len)
		{
			break;
		}
	}
	return iDone;
}

//Returns after the first part that was not filled: then there is nothing more for now.
extern "C" ssize_t readv(int iFile, const struct iovec *pParts, int iCount)
{
	ssize_t iDone = 0;
	for(int iPart = 0; iPart < iCount; iPart++)
	{
		if(!pParts[iPart].iov_len)
		{
			continue;
		}
		const ssize_t iRead = read(iFile, pParts[iPart].iov_base, pParts[iPart].iov_len);
		if(iRead < 0)
		{
			return iDone ? iDone : -1;
		}
		iDone += iRead;
		if((size_t)iRead < pParts[iPart].iov_len)
		{
			break;
		}
	}
	return iDone;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int getsockopt(int iFile, int iLevel, int iName, void *pValue, socklen_t *puLength)
{
	UsedFile File(iFile);
	SOCKETSTATE *pSocket = SocketOf(File);
	if(!pSocket)
	{
		return -1;
	}
	int iValue = 0;
	struct timeval Time;
	const void *pFrom = &iValue;
	socklen_t uBytes = sizeof(iValue);
	MutexGuard Guard(&File->Lock);
	CheckConnect(File.Get());
	if(iLevel == SOL_SOCKET)
	{
		switch(iName)
		{
			case SO_ERROR:
				iValue = pSocket->iError;
				pSocket->iError = 0;
				break;
			case SO_TYPE:
				iValue = pSocket->iType;
				break;
			case SO_SNDBUF:
			case SO_RCVBUF:
				iValue = BUFFER_BYTES;
				break;
			case SO_ACCEPTCONN:
				iValue = pSocket->bListening;
				break;
			case SO_RCVTIMEO:
			case SO_SNDTIMEO:
			{
				const uint uTime = (iName == SO_RCVTIMEO) ? pSocket->uReceiveTime : pSocket->uSendTime;
				Time.tv_sec = (uTime == WAIT_FOREVER) ? 0 : uTime / 1000;
				Time.tv_usec = (uTime == WAIT_FOREVER) ? 0 : (uTime % 1000) * 1000;
				pFrom = &Time;
				uBytes = sizeof(Time);
				break;
			}
			default:
				break; //Off.
		}
	}
	memcpy(pValue, pFrom, (*puLength < uBytes) ? *puLength : uBytes);
	*puLength = uBytes;
	return 0;
}

extern "C" int setsockopt(int iFile, int iLevel, int iName, const void *pValue, socklen_t uLength)
{
	UsedFile File(iFile);
	SOCKETSTATE *pSocket = SocketOf(File);
	if(!pSocket)
	{
		return -1;
	}
	if(iLevel == SOL_SOCKET && (iName == SO_RCVTIMEO || iName == SO_SNDTIMEO))
	{
		if(uLength < sizeof(struct timeval))
		{
			return Newlib::Fail(EINVAL);
		}
		const struct timeval *pTime = (const struct timeval *)pValue;
		const ui64 uTime = (ui64)pTime->tv_sec * 1000 + pTime->tv_usec / 1000;
		(iName == SO_RCVTIMEO ? pSocket->uReceiveTime : pSocket->uSendTime) = (!uTime || uTime >= WAIT_FOREVER) ? WAIT_FOREVER : (uint)uTime;
	}
	return 0;
}

extern "C" int getsockname(int iFile, struct sockaddr *pAddress, socklen_t *puLength)
{
	UsedFile File(iFile);
	const SOCKETSTATE *pSocket = SocketOf(File);
	if(!pSocket)
	{
		return -1;
	}
	uint uIp = pSocket->uBoundIp, uPort = pSocket->uBoundPort;
	SYSNETPEER Peer;
	memset(&Peer, 0, sizeof(Peer));
	if(File->uHandle && SysCall(SYS_NET_GETPEER, File->uHandle, (uintptr_t)&Peer))
	{
		uPort = Peer.uLocalPort;
		//That of a connection. A port that waits has the one that it was bound to.
		uIp = (pSocket->iType == SOCK_STREAM && !pSocket->bListening) ? Peer.uLocalIp : uIp;
	}
	WriteAddress(pAddress, puLength, uIp, uPort);
	return 0;
}

extern "C" int getpeername(int iFile, struct sockaddr *pAddress, socklen_t *puLength)
{
	UsedFile File(iFile);
	SOCKETSTATE *pSocket = SocketOf(File);
	if(!pSocket)
	{
		return -1;
	}
	MutexGuard Guard(&File->Lock);
	CheckConnect(File.Get());
	if(!pSocket->bConnected)
	{
		return Newlib::Fail(ENOTCONN);
	}
	WriteAddress(pAddress, puLength, pSocket->uPeerIp, pSocket->uPeerPort);
	return 0;
}

int Newlib::BytesToRead(int iFile, int *pBytes)
{
	UsedFile File(iFile);
	const SOCKETSTATE *pSocket = SocketOf(File);
	if(!pSocket)
	{
		return -1;
	}
	//Only what MSG_PEEK has is known, otherwise whether there is something: at least one byte.
	*pBytes = pSocket->uPeekBytes ? pSocket->uPeekBytes : (File->uHandle && (EventsNow(File->uHandle) & NETPOLL_IN)) ? 1 : 0;
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//What one of the files of poll() has right now. A socket with a handle goes into pItem instead, and 0 is returned.
static short LookAt(OPENFILE *pFile, short iEvents, NETPOLL *pItem, bool *pbKeyboard)
{
	if(pFile->Kind == KIND_INPUT)
	{
		if(SysCall(SYS_PIPE_GETSTATE) & PIPESTATE_INPUT)
		{
			return iEvents & (POLLIN | POLLRDNORM);
		}
		*pbKeyboard = *pbKeyboard || (iEvents & (POLLIN | POLLRDNORM));
		return Keyboard::HasKey() ? iEvents & (POLLIN | POLLRDNORM) : 0;
	}
	if(pFile->Kind != KIND_SOCKET) //A file and the output never wait.
	{
		return iEvents & (POLLIN | POLLOUT | POLLRDNORM | POLLWRNORM);
	}
	SOCKETSTATE *pSocket = pFile->pSocket;
	if(pSocket->iType == SOCK_DGRAM && NeedUdp(pFile) != 0)
	{
		return POLLERR;
	}
	if(!pFile->uHandle)
	{
		return (iEvents & POLLOUT) | POLLHUP; //Not connected.
	}
	short iNow = (pSocket->uPeekBytes || pSocket->bShutRead) ? iEvents & (POLLIN | POLLRDNORM) : 0;
	pItem->uHandle = pFile->uHandle;
	pItem->uWanted = ((iEvents & (POLLIN | POLLRDNORM)) ? NETPOLL_IN : 0) | ((iEvents & (POLLOUT | POLLWRNORM)) ? NETPOLL_OUT : 0);
	return iNow;
}

extern "C" int poll(struct pollfd *pFiles, nfds_t uCount, int iTime)
{
	if(uCount > NETPOLL_MAX)
	{
		return Newlib::Fail(EINVAL);
	}
	if(Newlib::CheckBreak())
	{
		return -1;
	}
	const uint uFiles = uCount ? uCount : 1;
	NETPOLL *pItems = (NETPOLL *)malloc(uFiles * sizeof(NETPOLL));
	UsedFile **ppUsed = (UsedFile **)malloc(uFiles * sizeof(UsedFile *));
	if(!pItems || !ppUsed)
	{
		free(pItems);
		free(ppUsed);
		return Newlib::Fail(ENOMEM);
	}
	for(uint uFile = 0; uFile < uCount; uFile++) //They stay open until this returns.
	{
		ppUsed[uFile] = (pFiles[uFile].fd < 0) ? NULL : new UsedFile(pFiles[uFile].fd);
	}

	const uint uStart = GetTickCount();
	const uint uTime = (iTime < 0) ? WAIT_FOREVER : (uint)iTime;
	int iReady = 0;
	for(;;)
	{
		bool bKeyboard = false;
		uint uItems = 0;
		iReady = 0;
		for(uint uFile = 0; uFile < uCount; uFile++)
		{
			pFiles[uFile].revents = 0;
			if(!ppUsed[uFile])
			{
				continue;
			}
			OPENFILE *pFile = ppUsed[uFile]->Get();
			NETPOLL Item = { 0, 0, 0 };
			pFiles[uFile].revents = pFile ? LookAt(pFile, pFiles[uFile].events, &Item, &bKeyboard) : POLLNVAL;
			iReady += pFiles[uFile].revents ? 1 : 0;
			if(Item.uHandle)
			{
				pItems[uItems++] = Item;
			}
		}
		const uint uPassed = GetTickCount() - uStart;
		uint uWait = iReady ? 0 : (uTime == WAIT_FOREVER) ? WAIT_FOREVER : (uPassed < uTime) ? uTime - uPassed : 0;
		uWait = (bKeyboard && uWait > 20) ? 20 : uWait; //The kernel does not wait for keys and the network at once.
		SysCall(SYS_NET_POLL, (uintptr_t)pItems, uItems, uWait);

		//What came for the sockets. They are in the same order as the files.
		iReady = 0;
		for(uint uFile = 0, uItem = 0; uFile < uCount; uFile++)
		{
			OPENFILE *pFile = ppUsed[uFile] ? ppUsed[uFile]->Get() : NULL;
			if(uItem < uItems && pFile && pFile->Kind == KIND_SOCKET && pFile->uHandle == pItems[uItem].uHandle)
			{
				const ushort uReady = pItems[uItem++].uReady;
				pFiles[uFile].revents |= ((uReady & NETPOLL_IN) ? pFiles[uFile].events & (POLLIN | POLLRDNORM) : 0)
					| ((uReady & NETPOLL_OUT) ? pFiles[uFile].events & (POLLOUT | POLLWRNORM) : 0)
					| ((uReady & NETPOLL_ERROR) ? POLLERR : 0) | ((uReady & NETPOLL_HANGUP) ? POLLHUP : 0)
					| ((uReady & NETPOLL_INVALID) ? POLLNVAL : 0);
			}
			iReady += pFiles[uFile].revents ? 1 : 0;
		}
		if(iReady || (uTime != WAIT_FOREVER && GetTickCount() - uStart >= uTime))
		{
			break;
		}
		if(Newlib::CheckBreak())
		{
			iReady = -1;
			break;
		}
	}

	const int iError = errno;
	for(uint uFile = 0; uFile < uCount; uFile++)
	{
		delete ppUsed[uFile];
	}
	free(ppUsed);
	free(pItems);
	errno = iError;
	return iReady;
}

//With poll().
extern "C" int select(int iCount, fd_set *pRead, fd_set *pWrite, fd_set *pError, struct timeval *pTime)
{
	if(iCount < 0 || iCount > FD_SETSIZE)
	{
		return Newlib::Fail(EINVAL);
	}
	struct pollfd Files[FD_SETSIZE];
	nfds_t uFiles = 0;
	for(int iFile = 0; iFile < iCount; iFile++)
	{
		const short iEvents = ((pRead && FD_ISSET(iFile, pRead)) ? POLLIN : 0) | ((pWrite && FD_ISSET(iFile, pWrite)) ? POLLOUT : 0)
			| ((pError && FD_ISSET(iFile, pError)) ? POLLPRI : 0);
		if(iEvents)
		{
			Files[uFiles].fd = iFile;
			Files[uFiles].events = iEvents;
			uFiles++;
		}
	}
	const ui64 uTime = pTime ? (ui64)pTime->tv_sec * 1000 + (pTime->tv_usec + 999) / 1000 : 0;
	if(poll(Files, uFiles, !pTime ? -1 : (uTime > INT_MAX) ? INT_MAX : (int)uTime) < 0)
	{
		return -1;
	}
	for(nfds_t uFile = 0; uFile < uFiles; uFile++)
	{
		if(Files[uFile].revents & POLLNVAL)
		{
			return Newlib::Fail(EBADF);
		}
	}
	int iReady = 0;
	for(nfds_t uFile = 0; uFile < uFiles; uFile++)
	{
		const int iFile = Files[uFile].fd;
		const short iGot = Files[uFile].revents;
		if(pRead && FD_ISSET(iFile, pRead))
		{
			if(iGot & (POLLIN | POLLERR | POLLHUP))
			{
				iReady++;
			}
			else{
				FD_CLR(iFile, pRead);
			}
		}
		if(pWrite && FD_ISSET(iFile, pWrite))
		{
			if(iGot & (POLLOUT | POLLERR))
			{
				iReady++;
			}
			else{
				FD_CLR(iFile, pWrite);
			}
		}
		if(pError && FD_ISSET(iFile, pError))
		{
			FD_CLR(iFile, pError); //There is no urgent data.
		}
	}
	return iReady;
}
