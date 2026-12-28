////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Sockets, poll() and select(), with connections of the system to itself. So this needs no network.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/uio.h>
#include <unistd.h>
#include "Tests.h"

#define BULK_BYTES	(4 * 1024 * 1024)
#define PAIRS		300

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static struct sockaddr_in Loopback(int iPort)
{
	struct sockaddr_in Address;
	memset(&Address, 0, sizeof(Address));
	Address.sin_family = AF_INET;
	Address.sin_port = htons(iPort);
	Address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	return Address;
}

static long long Milliseconds(void)
{
	struct timeval Now;
	gettimeofday(&Now, NULL);
	return (long long)Now.tv_sec * 1000 + Now.tv_usec / 1000;
}

//What poll() says about one file.
static int PollOne(int iFile, int iEvents, int iTime)
{
	struct pollfd File = { iFile, (short)iEvents, 0 };
	return (poll(&File, 1, iTime) == 1) ? File.revents : 0;
}

//A socket that waits for connections on the loopback, and its port.
static int Listener(int *piPort)
{
	struct sockaddr_in Address = Loopback(0);
	socklen_t uLength = sizeof(Address);
	const int iSocket = socket(AF_INET, SOCK_STREAM, 0);
	CHECK(iSocket >= 0);
	CHECK(bind(iSocket, (struct sockaddr *)&Address, sizeof(Address)) == 0);
	CHECK(listen(iSocket, 4) == 0);
	CHECK(getsockname(iSocket, (struct sockaddr *)&Address, &uLength) == 0 && Address.sin_port != 0);
	*piPort = ntohs(Address.sin_port);
	return iSocket;
}

static void TestNames(void)
{
	struct in_addr Four;
	unsigned char Six[16];
	char sText[INET6_ADDRSTRLEN];
	CHECK(inet_pton(AF_INET, "192.168.1.20", &Four) == 1);
	CHECK_TEXT(inet_ntop(AF_INET, &Four, sText, sizeof(sText)), "192.168.1.20");
	CHECK(inet_pton(AF_INET, "192.168.1", &Four) == 0 && inet_pton(AF_INET, "1.2.3.256", &Four) == 0);
	CHECK(inet_addr("127.1") == htonl(INADDR_LOOPBACK));
	CHECK(inet_pton(AF_INET6, "2001:db8::8:800:200c:417a", Six) == 1);
	CHECK_TEXT(inet_ntop(AF_INET6, Six, sText, sizeof(sText)), "2001:db8::8:800:200c:417a");
	CHECK(inet_pton(AF_INET6, "::ffff:10.0.0.1", Six) == 1);
	CHECK_TEXT(inet_ntop(AF_INET6, Six, sText, sizeof(sText)), "::ffff:10.0.0.1");
	CHECK(inet_pton(AF_INET6, "::", Six) == 1);
	CHECK_TEXT(inet_ntop(AF_INET6, Six, sText, sizeof(sText)), "::");
	CHECK(inet_pton(AF_INET6, "1::2::3", Six) == 0 && inet_pton(AF_INET6, "1:2:3", Six) == 0);

	struct addrinfo Hints, *pList = NULL;
	memset(&Hints, 0, sizeof(Hints));
	Hints.ai_socktype = SOCK_STREAM;
	CHECK(getaddrinfo("localhost", "https", &Hints, &pList) == 0);
	if(pList)
	{
		const struct sockaddr_in *pAddress = (const struct sockaddr_in *)pList->ai_addr;
		CHECK(pList->ai_family == AF_INET && pList->ai_next == NULL);
		CHECK(pAddress->sin_addr.s_addr == htonl(INADDR_LOOPBACK) && ntohs(pAddress->sin_port) == 443);
		freeaddrinfo(pList);
	}
	Hints.ai_family = AF_INET6;
	CHECK(getaddrinfo("localhost", NULL, &Hints, &pList) != 0);
	CHECK(socket(AF_INET6, SOCK_STREAM, 0) == -1 && errno == EAFNOSUPPORT);
}

static void TestConnections(void)
{
	int iPort, iValue = -1;
	const int iListener = Listener(&iPort);
	struct sockaddr_in Address = Loopback(iPort);
	socklen_t uLength = sizeof(Address);
	char sText[64];

	const int iClient = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0);
	CHECK(iClient >= 0 && (fcntl(iClient, F_GETFL) & O_NONBLOCK));
	CHECK(accept(iClient, NULL, NULL) == -1);
	CHECK(send(iClient, "x", 1, 0) == -1 && errno == ENOTCONN);
	CHECK(PollOne(iListener, POLLIN, 0) == 0);
	CHECK(connect(iClient, (struct sockaddr *)&Address, sizeof(Address)) == -1 && errno == EINPROGRESS);
	CHECK(PollOne(iListener, POLLIN, 5000) == POLLIN);
	CHECK(PollOne(iClient, POLLOUT, 5000) == POLLOUT);
	uLength = sizeof(iValue);
	CHECK(getsockopt(iClient, SOL_SOCKET, SO_ERROR, &iValue, &uLength) == 0 && iValue == 0);
	uLength = sizeof(Address);
	const int iServer = accept(iListener, (struct sockaddr *)&Address, &uLength);
	CHECK(iServer >= 0 && Address.sin_addr.s_addr == htonl(INADDR_LOOPBACK));
	uLength = sizeof(Address);
	CHECK(getpeername(iClient, (struct sockaddr *)&Address, &uLength) == 0 && ntohs(Address.sin_port) == iPort);
	iValue = 1;
	CHECK(setsockopt(iClient, IPPROTO_TCP, TCP_NODELAY, &iValue, sizeof(iValue)) == 0);

	//Both ways, and what has not come yet.
	CHECK(recv(iClient, sText, sizeof(sText), 0) == -1 && errno == EAGAIN);
	CHECK(recv(iServer, sText, sizeof(sText), MSG_DONTWAIT) == -1 && errno == EAGAIN);
	CHECK(send(iClient, "question", 8, 0) == 8);
	CHECK(PollOne(iServer, POLLIN, 5000) == POLLIN);
	memset(sText, 0, sizeof(sText));
	CHECK(recv(iServer, sText, 3, MSG_PEEK) == 3 && memcmp(sText, "que", 3) == 0);
	CHECK(PollOne(iServer, POLLIN, 0) == POLLIN);
	CHECK(recv(iServer, sText, 2, 0) == 2 && memcmp(sText, "qu", 2) == 0);
	CHECK(read(iServer, sText, sizeof(sText)) == 1 && sText[0] == 'e'); //The rest of what was shown.
	CHECK(read(iServer, sText, sizeof(sText)) == 5 && memcmp(sText, "stion", 5) == 0);
	CHECK(write(iServer, "answer", 6) == 6);
	fd_set Read, Write;
	struct timeval Time = { 5, 0 };
	FD_ZERO(&Read);
	FD_ZERO(&Write);
	FD_SET(iClient, &Read);
	CHECK(select(iClient + 1, &Read, NULL, NULL, &Time) == 1 && FD_ISSET(iClient, &Read));
	CHECK(ioctl(iClient, FIONREAD, &iValue) == 0 && iValue > 0);
	CHECK(recv(iClient, sText, 6, MSG_WAITALL) == 6 && memcmp(sText, "answer", 6) == 0);
	Time.tv_sec = 0;
	Time.tv_usec = 50000;
	FD_SET(iClient, &Read);
	FD_SET(iClient, &Write);
	CHECK(select(iClient + 1, &Read, &Write, NULL, &Time) == 1 && !FD_ISSET(iClient, &Read) && FD_ISSET(iClient, &Write));

	//One side stops sending, the other one still can.
	CHECK(shutdown(iClient, SHUT_WR) == 0);
	CHECK(send(iClient, "x", 1, 0) == -1 && errno == EPIPE);
	CHECK(PollOne(iServer, POLLIN, 5000) == POLLIN);
	CHECK(recv(iServer, sText, sizeof(sText), 0) == 0);
	CHECK(send(iServer, "last", 4, 0) == 4);
	CHECK(close(iServer) == 0);
	CHECK(PollOne(iClient, POLLIN, 5000) & POLLIN);
	CHECK(recv(iClient, sText, 4, MSG_WAITALL) == 4 && memcmp(sText, "last", 4) == 0);
	CHECK(PollOne(iClient, POLLIN, 5000) & POLLIN);
	CHECK(recv(iClient, sText, sizeof(sText), 0) == 0);
	CHECK(close(iClient) == 0 && close(iListener) == 0);
	CHECK(recv(iClient, sText, 1, 0) == -1 && errno == EBADF);
}

static void TestRefused(void)
{
	int iPort, iValue = 0;
	close(Listener(&iPort)); //Nobody waits there now.
	struct sockaddr_in Address = Loopback(iPort);
	socklen_t uLength = sizeof(iValue);

	int iSocket = socket(AF_INET, SOCK_STREAM, 0);
	CHECK(connect(iSocket, (struct sockaddr *)&Address, sizeof(Address)) == -1 && errno == ECONNREFUSED);
	CHECK(close(iSocket) == 0);

	iSocket = socket(AF_INET, SOCK_STREAM, 0);
	iValue = 1;
	CHECK(ioctl(iSocket, FIONBIO, &iValue) == 0);
	CHECK(connect(iSocket, (struct sockaddr *)&Address, sizeof(Address)) == -1 && errno == EINPROGRESS);
	CHECK(PollOne(iSocket, POLLOUT, 15000) & POLLERR);
	CHECK(getsockopt(iSocket, SOL_SOCKET, SO_ERROR, &iValue, &uLength) == 0 && iValue == ECONNREFUSED);
	CHECK(send(iSocket, "x", 1, 0) == -1);
	CHECK(close(iSocket) == 0);
}

//Sends BULK_BYTES with a pattern, and closes.
static void *SendBulk(void *pParameter)
{
	const int iSocket = (int)(long)pParameter;
	unsigned char Part[7000];
	long lSent = 0;
	while(lSent < BULK_BYTES)
	{
		long lPart = (BULK_BYTES - lSent < (long)sizeof(Part)) ? BULK_BYTES - lSent : (long)sizeof(Part);
		for(long lByte = 0; lByte < lPart; lByte++)
		{
			Part[lByte] = (unsigned char)((lSent + lByte) % 251);
		}
		if(send(iSocket, Part, lPart, 0) != lPart)
		{
			break;
		}
		lSent += lPart;
	}
	close(iSocket);
	return (void *)lSent;
}

static void *WriteLater(void *pParameter)
{
	usleep(150000);
	const ssize_t iWritten = write((int)(long)pParameter, "!", 1);
	return (void *)iWritten;
}

static void TestPairs(void)
{
	int Pair[2], Pipe[2];
	char sText[16];
	struct stat Info;
	pthread_t Thread;
	void *pResult = NULL;

	//Much through a pair, one side in another thread.
	CHECK(socketpair(AF_UNIX, SOCK_STREAM, 0, Pair) == 0);
	CHECK(pthread_create(&Thread, NULL, SendBulk, (void *)(long)Pair[0]) == 0);
	unsigned char Part[9000];
	long lGot = 0, lWrong = 0;
	ssize_t iPart;
	while((iPart = recv(Pair[1], Part, sizeof(Part), 0)) > 0)
	{
		for(ssize_t iByte = 0; iByte < iPart; iByte++)
		{
			lWrong += (Part[iByte] != (unsigned char)((lGot + iByte) % 251));
		}
		lGot += iPart;
	}
	CHECK(iPart == 0 && lGot == BULK_BYTES && lWrong == 0);
	CHECK(pthread_join(Thread, &pResult) == 0 && (long)pResult == BULK_BYTES);
	CHECK(close(Pair[1]) == 0);

	//Sending without waiting stops when it is full, and can go on once it was read.
	CHECK(socketpair(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK, 0, Pair) == 0);
	long lSent = 0;
	memset(Part, 1, sizeof(Part));
	while((iPart = send(Pair[0], Part, sizeof(Part), 0)) > 0 && lSent < 64 * 1024 * 1024)
	{
		lSent += iPart;
	}
	CHECK(iPart == -1 && errno == EAGAIN && lSent > 0);
	for(lGot = 0; lGot < lSent && PollOne(Pair[1], POLLIN, 5000); )
	{
		iPart = recv(Pair[1], Part, sizeof(Part), 0);
		lGot += (iPart > 0) ? iPart : 0;
	}
	CHECK(lGot == lSent);
	CHECK(PollOne(Pair[0], POLLOUT, 5000) == POLLOUT);
	CHECK(close(Pair[0]) == 0 && close(Pair[1]) == 0);

	//A pipe: poll() wakes when another thread writes.
	CHECK(pipe(Pipe) == 0);
	CHECK(fstat(Pipe[0], &Info) == 0 && S_ISFIFO(Info.st_mode));
	CHECK(write(Pipe[0], "x", 1) == -1 && errno == EBADF);
	const long long llStart = Milliseconds();
	CHECK(PollOne(Pipe[0], POLLIN, 100) == 0);
	CHECK(Milliseconds() - llStart >= 90);
	CHECK(pthread_create(&Thread, NULL, WriteLater, (void *)(long)Pipe[1]) == 0);
	CHECK(PollOne(Pipe[0], POLLIN, -1) == POLLIN);
	CHECK(read(Pipe[0], sText, sizeof(sText)) == 1 && sText[0] == '!');
	CHECK(pthread_join(Thread, NULL) == 0);
	struct iovec Parts[2] = { { (void *)"two ", 4 }, { (void *)"parts", 5 } };
	CHECK(writev(Pipe[1], Parts, 2) == 9);
	CHECK(close(Pipe[1]) == 0);
	for(lGot = 0; (iPart = read(Pipe[0], sText + lGot, sizeof(sText) - lGot)) > 0; lGot += iPart)
	{
	}
	CHECK(lGot == 9 && memcmp(sText, "two parts", 9) == 0);
	CHECK(close(Pipe[0]) == 0);

	//A time limit for a call that waits.
	CHECK(socketpair(AF_UNIX, SOCK_STREAM, 0, Pair) == 0);
	struct timeval Limit = { 0, 200000 };
	CHECK(setsockopt(Pair[0], SOL_SOCKET, SO_RCVTIMEO, &Limit, sizeof(Limit)) == 0);
	CHECK(recv(Pair[0], sText, sizeof(sText), 0) == -1 && errno == EAGAIN);
	CHECK(close(Pair[0]) == 0 && close(Pair[1]) == 0);

	//Many one after the other: closed connections must not use up the network.
	int iGood = 0;
	for(int iPair = 0; iPair < PAIRS; iPair++)
	{
		if(pipe(Pipe) != 0)
		{
			break;
		}
		iGood += (write(Pipe[1], "y", 1) == 1 && read(Pipe[0], sText, 1) == 1);
		close(Pipe[0]);
		close(Pipe[1]);
	}
	CHECK(iGood == PAIRS);
}

static void TestDatagrams(void)
{
	struct sockaddr_in Address = Loopback(0), From;
	socklen_t uLength = sizeof(Address);
	char sText[64];

	const int iReceiver = socket(AF_INET, SOCK_DGRAM, 0);
	const int iSender = socket(AF_INET, SOCK_DGRAM, 0);
	CHECK(bind(iReceiver, (struct sockaddr *)&Address, sizeof(Address)) == 0);
	CHECK(getsockname(iReceiver, (struct sockaddr *)&Address, &uLength) == 0 && Address.sin_port != 0);
	CHECK(PollOne(iReceiver, POLLIN, 0) == 0);
	CHECK(sendto(iSender, "datagram", 8, 0, (struct sockaddr *)&Address, sizeof(Address)) == 8);
	CHECK(PollOne(iReceiver, POLLIN, 5000) == POLLIN);
	uLength = sizeof(From);
	CHECK(recvfrom(iReceiver, sText, sizeof(sText), 0, (struct sockaddr *)&From, &uLength) == 8 && memcmp(sText, "datagram", 8) == 0);
	CHECK(sendto(iReceiver, "back", 4, 0, (struct sockaddr *)&From, sizeof(From)) == 4);
	CHECK(recv(iSender, sText, sizeof(sText), 0) == 4 && memcmp(sText, "back", 4) == 0);
	CHECK(connect(iSender, (struct sockaddr *)&Address, sizeof(Address)) == 0);
	struct iovec Parts[2] = { { (void *)"one ", 4 }, { (void *)"datagram", 8 } };
	struct msghdr Message;
	memset(&Message, 0, sizeof(Message));
	Message.msg_iov = Parts;
	Message.msg_iovlen = 2;
	CHECK(sendmsg(iSender, &Message, 0) == 12);
	CHECK(recv(iReceiver, sText, sizeof(sText), 0) == 12 && memcmp(sText, "one datagram", 12) == 0);
	CHECK(close(iReceiver) == 0 && close(iSender) == 0);

	int Pair[2];
	CHECK(socketpair(AF_UNIX, SOCK_DGRAM, 0, Pair) == 0);
	CHECK(send(Pair[0], "a", 1, 0) == 1 && send(Pair[0], "bc", 2, 0) == 2);
	CHECK(recv(Pair[1], sText, sizeof(sText), 0) == 1);
	CHECK(recv(Pair[1], sText, sizeof(sText), 0) == 2 && memcmp(sText, "bc", 2) == 0);
	CHECK(close(Pair[0]) == 0 && close(Pair[1]) == 0);
}

void TestSockets(void)
{
	TestNames();
	TestConnections();
	TestRefused();
	TestPairs();
	TestDatagrams();
}
