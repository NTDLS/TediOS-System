////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TLSTEST_ENTRY_CPP_
#define _TLSTEST_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Tests Common/Tls, all inside this system: a server thread and a client. For that it adds the certificate that it makes to
        System\TrustedRoots.pem, and puts the file back at the end. Without a failure, it returns 0.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/sprintf.H"
#include "Common/Tls/TlsConnection.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TEST_PORT		18443
#define THIS_SYSTEM		0x0100007Fu		//127.0.0.1
#define NAME			"tlstest.local"
#define BIG_BYTES		(2 * 1024 * 1024)
#define MANY			100
#define WAIT			10000u
#define SERVER_STACK	(4 * THREAD_STACK_SIZE)
#define STACK_ROOM		(THREAD_STACK_SIZE - 16384u)	//What TLS may use of a thread with the usual stack.
#define STACK_MARK		0xA5

//What the server does with the next connection.
enum SERVERMODE {
	MODE_ECHO,		//Returns what it gets, BIG_BYTES or one line, and says that this was all.
	MODE_CUT,		//Sends, and ends without saying so.
	MODE_PLAIN,		//Answers without encryption.
	MODE_SILENT,	//Does not answer.
	MODE_STOP
};

static int gPassed;
static int gFailed;
static volatile SERVERMODE gMode;
static const TlsCertificate *volatile gpCertificate;
static uint gServerStack;			//The most that the server thread has used.
static TcpListener *gpListener;		//An application can not have a global object with a destructor.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void Check(const char *sName, bool bGood, const char *sWhy = "")
{
	gPassed += bGood ? 1 : 0;
	gFailed += bGood ? 0 : 1;
	if(!bGood)
	{
		printf("FAIL %s: %s\n", sName, sWhy);
	}
}

//Whether sText has sWords in it.
static bool Has(const char *sText, const char *sWords)
{
	const uint uLength = strlen(sWords);
	for(; *sText; sText++)
	{
		if(memcmp(sText, sWords, uLength) == 0)
		{
			return true;
		}
	}
	return false;
}

//All of uBytes, false if the connection ended before.
static bool ReceiveAll(TcpConnection *pConnection, byte *pOut, uint uBytes)
{
	for(uint uDone = 0; uDone < uBytes; )
	{
		const uint uGot = pConnection->Receive(pOut + uDone, uBytes - uDone, WAIT);
		if(uGot == 0 || uGot == NET_ERROR || uGot == NET_TIMEOUT)
		{
			return false;
		}
		uDone += uGot;
	}
	return true;
}

//Sends uBytes and expects them back, and then that this was all.
static bool Echo(TlsConnection *pConnection, const byte *pSend, byte *pBack, uint uBytes)
{
	byte Last;
	return pConnection->Send(&uBytes, sizeof(uBytes)) == sizeof(uBytes) && pConnection->Send(pSend, uBytes) == uBytes
		&& ReceiveAll(pConnection, pBack, uBytes) && memcmp(pSend, pBack, uBytes) == 0 && pConnection->Receive(&Last, 1, WAIT) == 0;
}

//Marks the part of the stack of this thread that is not used yet.
static __attribute__((noinline)) void MarkStack(void)
{
	void *pLowest;
	uintptr_t uBytes;
	GetThreadStack(&pLowest, &uBytes);
	volatile byte Here = 0;
	for(volatile byte *pByte = (volatile byte *)pLowest; pByte < &Here - 256; pByte++)
	{
		*pByte = STACK_MARK;
	}
}

//How much of the stack of this thread has been used since MarkStack().
static uint UsedStack(void)
{
	void *pLowest;
	uintptr_t uBytes;
	GetThreadStack(&pLowest, &uBytes);
	const byte *pByte = (const byte *)pLowest;
	while(pByte < (const byte *)pLowest + uBytes && *pByte == STACK_MARK)
	{
		pByte++;
	}
	return (uint)((const byte *)pLowest + uBytes - pByte);
}

//Connects once, to see what a client needs of the stack.
static int ConnectOnce(void *pUsed)
{
	MarkStack();
	{
		TlsConnection Connection;
		byte Sent[100] = { 1 }, Back[100];
		if(!Connection.Connect(NAME, THIS_SYSTEM, TEST_PORT, WAIT) || !Echo(&Connection, Sent, Back, sizeof(Sent)))
		{
			return 1;
		}
	}
	*(uint *)pUsed = UsedStack();
	return 0;
}

//One connection after the other, until MODE_STOP.
static int Serve(void *)
{
	MarkStack();
	byte *pData = (byte *)malloc(BIG_BYTES);
	for(;;)
	{
		TlsConnection Connection;
		if(!gpListener->Accept(&Connection, WAIT_FOREVER) || gMode == MODE_STOP)
		{
			break;
		}
		if(gMode == MODE_PLAIN)
		{
			Connection.TcpConnection::Send("HTTP/1.1 400 Bad Request\r\n\r\n", 28);
			Sleep(200);
			continue;
		}
		if(gMode == MODE_SILENT)
		{
			Sleep(2000);
			continue;
		}
		if(!Connection.Accept(gpCertificate, WAIT))
		{
			continue; //The client did not like the certificate.
		}
		if(gMode == MODE_CUT)
		{
			Connection.Send("part", 4);
			Connection.TcpConnection::Close();
			continue;
		}
		uint uBytes = 0;
		if(ReceiveAll(&Connection, (byte *)&uBytes, sizeof(uBytes)) && uBytes <= BIG_BYTES && ReceiveAll(&Connection, pData, uBytes))
		{
			Connection.Send(pData, uBytes);
		}
	}
	free(pData);
	gServerStack = UsedStack();
	return 0;
}

//A connection that must fail, with these words in why.
static void Refused(const char *sName, const char *sHost, SERVERMODE Mode, uint uTimeout, const char *sWords)
{
	gMode = Mode;
	TlsConnection Connection;
	const bool bConnected = Connection.Connect(sHost, THIS_SYSTEM, TEST_PORT, uTimeout);
	Check(sName, !bConnected && Has(Connection.ErrorText(), sWords), Connection.ErrorText());
}

//Writes the file again, with sMore at its end.
static bool WriteRoots(const char *sPath, const byte *pOld, uint uOld, const byte *pMore, uint uMore)
{
	File Output;
	return Output.Open(sPath, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE) && Output.Write(pOld, uOld) == uOld
		&& (!uMore || Output.Write(pMore, uMore) == uMore);
}

//The whole file, NULL if it can not be read. For free().
static byte *ReadAll(const char *sPath, uint *pBytes)
{
	File Input;
	if(!Input.Open(sPath, FILE_READ))
	{
		return NULL;
	}
	*pBytes = (uint)Input.Size();
	byte *pData = (byte *)malloc(*pBytes + 1);
	if(pData && Input.Read(pData, *pBytes) != *pBytes)
	{
		free(pData);
		return NULL;
	}
	return pData;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Makes the certificates, and lets the client trust the first one.
static void Run(const char *sRoots, const byte *pRoots, uint uRoots)
{
	TlsCertificate Trusted, Stranger, Loaded;
	TcpListener Listener;
	gpListener = &Listener;
	char sCertificate[APPLICATION_MAX_PATH], sKey[APPLICATION_MAX_PATH], sOtherKey[APPLICATION_MAX_PATH], sOther[APPLICATION_MAX_PATH];
	char sThumbprint[TLS_THUMBPRINT_SIZE], sAgain[TLS_THUMBPRINT_SIZE];
	snprintf(sCertificate, sizeof(sCertificate), "%c:\\TlsTest.crt", FileSystem::GetBootDisk());
	snprintf(sKey, sizeof(sKey), "%c:\\TlsTest.key", FileSystem::GetBootDisk());
	snprintf(sOther, sizeof(sOther), "%c:\\TlsOther.crt", FileSystem::GetBootDisk());
	snprintf(sOtherKey, sizeof(sOtherKey), "%c:\\TlsOther.key", FileSystem::GetBootDisk());

	Check("make a certificate", Trusted.Make(NAME), Trusted.ErrorText());
	Check("save it", Trusted.Save(sCertificate, sKey), Trusted.ErrorText());
	Check("make another", Stranger.Make(NAME) && Stranger.Save(sOther, sOtherKey), Stranger.ErrorText());
	Check("a key of another", !Loaded.Load(sCertificate, sOtherKey) && Has(Loaded.ErrorText(), "not the one"), Loaded.ErrorText());
	Check("load it", Loaded.Load(sCertificate, sKey), Loaded.ErrorText());
	Check("thumbprint", Trusted.GetThumbprint(sThumbprint) && Loaded.GetThumbprint(sAgain) && strlen(sThumbprint) == 40
		&& strcmp(sThumbprint, sAgain) == 0);

	uint uMore = 0;
	byte *pMore = ReadAll(sCertificate, &uMore);
	Check("trust it", pMore && WriteRoots(sRoots, pRoots, uRoots, pMore, uMore));
	free(pMore);
	FileSystem::DeleteFile(sCertificate);
	FileSystem::DeleteFile(sKey);
	FileSystem::DeleteFile(sOther);
	FileSystem::DeleteFile(sOtherKey);

	uint uThread;
	gpCertificate = &Loaded;
	if(!Listener.Listen(TEST_PORT) || !CreateThread(Serve, NULL, &uThread, SERVER_STACK))
	{
		Check("start the server", false);
		return;
	}

	byte *pSend = (byte *)malloc(BIG_BYTES);
	byte *pBack = (byte *)malloc(BIG_BYTES);
	for(uint uByte = 0; uByte < BIG_BYTES; uByte++)
	{
		pSend[uByte] = (byte)(uByte * 7 + (uByte >> 8));
	}
	{
		gMode = MODE_ECHO;
		TlsConnection Connection;
		Check("connect", Connection.Connect(NAME, THIS_SYSTEM, TEST_PORT, WAIT), Connection.ErrorText());
		Check("TLS 1.3", strcmp(Connection.Version(), "TLSv1.3") == 0, Connection.Version());
		Check("a cipher", Connection.Cipher()[0] != '\0');
		printf("\n%s, %s\n", Connection.Version(), Connection.Cipher());
		const uint uStart = GetTickCount();
		Check("2 MB there and back", Echo(&Connection, pSend, pBack, BIG_BYTES), Connection.ErrorText());
		printf("2 MB each way in %u ms\n", GetTickCount() - uStart);
	}
	{
		const uint uStart = GetTickCount();
		uint uGood = 0;
		for(uint uTime = 0; uTime < MANY; uTime++)
		{
			TlsConnection Connection;
			uGood += (Connection.Connect(NAME, THIS_SYSTEM, TEST_PORT, WAIT) && Echo(&Connection, pSend, pBack, 100)) ? 1 : 0;
		}
		Check("many connections", uGood == MANY);
		printf("%u connections in %u ms\n", uGood, GetTickCount() - uStart);
	}
	{
		uint uClient = 0, uStackThread;
		int iExitCode = 1;
		Check("connect from a thread", CreateThread(ConnectOnce, &uClient, &uStackThread, SERVER_STACK)
			&& WaitThread(uStackThread, WAIT, &iExitCode) == PROCESS_EXITED && iExitCode == 0);
		printf("Stack of a client: %u bytes\n", uClient);
		Check("a client fits in a thread", uClient < STACK_ROOM);
	}
	{
		gMode = MODE_CUT;
		TlsConnection Connection;
		byte Part[16];
		Check("connect to be cut off", Connection.Connect(NAME, THIS_SYSTEM, TEST_PORT, WAIT), Connection.ErrorText());
		Check("what came before", ReceiveAll(&Connection, Part, 4) && memcmp(Part, "part", 4) == 0);
		Check("cut off", Connection.Receive(Part, sizeof(Part), WAIT) == NET_ERROR && Connection.WasCutOff(), Connection.ErrorText());
	}
	Refused("another name", "other.local", MODE_ECHO, WAIT, "for another server");
	gpCertificate = &Stranger;
	Refused("not trusted", NAME, MODE_ECHO, WAIT, "not signed by anybody");
	gpCertificate = &Loaded;
	Refused("no encryption", NAME, MODE_PLAIN, WAIT, "does not use encryption");
	Refused("no answer", NAME, MODE_SILENT, 1000, "stopped answering");

	gMode = MODE_STOP;
	{
		TcpConnection Last;
		(void)Last.Connect(THIS_SYSTEM, TEST_PORT, WAIT);
		int iExitCode;
		Check("the server ended", WaitThread(uThread, WAIT, &iExitCode) == PROCESS_EXITED);
		printf("Stack of a server: %u bytes\n", gServerStack);
		Check("a server fits in a thread", gServerStack < STACK_ROOM);
	}
	free(pSend);
	free(pBack);
}

extern "C" int ApplicationMain(void)
{
	char sRoots[APPLICATION_MAX_PATH];
	uint uRoots = 0;
	byte *pRoots = FindSystemFile("System\\TrustedRoots.pem", sRoots) ? ReadAll(sRoots, &uRoots) : NULL;
	if(!pRoots)
	{
		printf("System\\TrustedRoots.pem can not be read.\n");
		return 1;
	}
	Run(sRoots, pRoots, uRoots);
	Check("the roots are back", WriteRoots(sRoots, pRoots, uRoots, NULL, 0));
	free(pRoots);
	printf("%d tests, %d failed\n", gPassed + gFailed, gFailed);
	return gFailed ? 1 : 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
