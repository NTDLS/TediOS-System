////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _HTTPTEST_ENTRY_CPP_
#define _HTTPTEST_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Tests Common/Http, all inside this system: HttpClient with HttpServer, HttpServer with requests that no good client sends, and HttpClient
        with answers that no good server sends. Without a failure, it returns 0. "HTTPTEST serve [port]" only runs the server, to try it from
        another system.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/sprintf.H"
#include "Common/HttpText.h"
#include "Common/Http/HttpClient.h"
#include "Common/Http/HttpServer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TEST_PORT		18080
#define RAW_PORT		18081
#define LIMITED_PORT	18082
#define TEST_IDLE		1500
#define THIS_SYSTEM		"127.0.0.1"
#define SPEED_BYTES		(64 * 1024 * 1024)
#define SPEED_REQUESTS	1000
#define THREADS			8
#define THREAD_REQUESTS	100
#define CLIENT_STACK	(2 * THREAD_STACK_SIZE)

static int gPassed;
static int gFailed;
static volatile uint gAnswers;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void Check(const char *sName, bool bGood, const char *sWhy = "")
{
	gPassed += bGood ? 1 : 0;
	gFailed += bGood ? 0 : 1;
	if(!bGood)
	{
		printf("FAIL %s %s\n", sName, sWhy);
	}
}

//What the byte at this place of a test body is.
static byte TestByte(ui64 uAt)
{
	return (byte)(uAt * 7 + (uAt >> 8) * 13 + (uAt >> 16));
}

static void FillTest(byte *pOut, uint uBytes, ui64 uAt)
{
	for(uint uByte = 0; uByte < uBytes; uByte++)
	{
		pOut[uByte] = TestByte(uAt + uByte);
	}
}

static bool SameTest(const byte *pIn, uint uBytes, ui64 uAt)
{
	for(uint uByte = 0; uByte < uBytes; uByte++)
	{
		if(pIn[uByte] != TestByte(uAt + uByte))
		{
			return false;
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The server.

class TestSession : public HttpSession {
protected:
	virtual bool OnRequest(void);
	virtual void OnAnswered(uint uStatus, ui64 uBytes) { AtomicAdd(&gAnswers, 1); }

private:
	bool SendTest(ui64 uBytes, bool bChunked, uint uPiece);
	bool Echo(void);
};

//A body of so many bytes, written in pieces of this size.
bool TestSession::SendTest(ui64 uBytes, bool bChunked, uint uPiece)
{
	byte Piece[8192];
	if(!this->Begin(200, "application/octet-stream", bChunked ? HTTP_CHUNKED : uBytes))
	{
		return false;
	}
	for(ui64 uAt = 0; uAt < uBytes; )
	{
		const uint uPart = (uBytes - uAt < uPiece) ? (uint)(uBytes - uAt) : uPiece;
		FillTest(Piece, uPart, uAt);
		if(!this->Write(Piece, uPart))
		{
			return false;
		}
		uAt += uPart;
	}
	return this->End();
}

bool TestSession::Echo(void)
{
	uint uLength, uStatus;
	char sType[64];
	char *pBody = this->ReadAll(4 * 1024 * 1024, &uLength, &uStatus);
	if(!pBody)
	{
		return this->SendError(uStatus);
	}
	this->GetHeader("Content-Type", sType, sizeof(sType));
	const bool bSent = this->Send(200, sType[0] ? sType : "text/plain", pBody, uLength);
	free(pBody);
	return bSent;
}

bool TestSession::OnRequest(void)
{
	const char *sPath = this->Path();
	const uint uNumber = atoi(this->Query());
	char sText[256];
	if(strcmp(sPath, "/text") == 0)
	{
		return this->SendText(200, "text/plain; charset=utf-8", "Hello!\n", "X-Test: one\r\n");
	}
	if(strcmp(sPath, "/length") == 0)
	{
		return this->SendTest(uNumber, false, 5000);
	}
	if(strcmp(sPath, "/chunks") == 0)
	{
		return this->SendTest(uNumber, true, 777);
	}
	if(strcmp(sPath, "/speed") == 0)
	{
		//Without making the bytes, so that only the connection is measured.
		static byte Zeros[32768];
		bool bSent = this->Begin(200, "application/octet-stream", uNumber);
		for(uint uLeft = uNumber; bSent && uLeft; )
		{
			const uint uPart = (uLeft < sizeof(Zeros)) ? uLeft : sizeof(Zeros);
			bSent = this->Write(Zeros, uPart);
			uLeft -= uPart;
		}
		return bSent && this->End();
	}
	if(strcmp(sPath, "/flush") == 0)
	{
		//Two parts with a wait between them.
		return this->Begin(200, "text/event-stream", HTTP_CHUNKED) && this->Write("first\n", 6) && this->Flush() && (Sleep(400), true)
			&& this->Write("second\n", 7) && this->End();
	}
	if(strcmp(sPath, "/echo") == 0)
	{
		return this->Echo();
	}
	if(strcmp(sPath, "/request") == 0)
	{
		char sValue[64], sKey[64];
		this->GetHeader("X-Key", sValue, sizeof(sValue));
		this->GetHeader("Authorization", sKey, sizeof(sKey));
		snprintf(sText, sizeof(sText), "%s|%s|%s|%s|%s|%s", this->Method(), this->Path(), this->Query(), this->Peer(), sValue, sKey);
		return this->SendText(200, "text/plain", sText);
	}
	if(strcmp(sPath, "/number") == 0)
	{
		snprintf(sText, sizeof(sText), "%u", this->Number());
		return this->SendText(200, "text/plain", sText);
	}
	if(strcmp(sPath, "/status") == 0)
	{
		return this->Send(uNumber, NULL, NULL, 0);
	}
	if(strcmp(sPath, "/go") == 0)
	{
		//The query is the status, a comma, and where it is.
		const int iComma = IndexOf(this->Query(), ',');
		snprintf(sText, sizeof(sText), "Location: %s\r\n", this->Query() + iComma + 1);
		return this->SendError(uNumber, sText);
	}
	if(strcmp(sPath, "/again") == 0)
	{
		return this->SendError(302, "Location: /again\r\n");
	}
	if(strcmp(sPath, "/forget") == 0)
	{
		return true;
	}
	if(strcmp(sPath, "/short") == 0)
	{
		return this->Begin(200, "text/plain", 100) && this->Write("not all", 7) && this->End();
	}
	if(strcmp(sPath, "/toomuch") == 0)
	{
		return this->Begin(200, "text/plain", 3) && this->Write("four", 4) && this->End();
	}
	if(strcmp(sPath, "/slow") == 0)
	{
		Sleep(uNumber);
		return this->SendText(200, "text/plain", "slow");
	}
	if(strcmp(sPath, "/refuse") == 0)
	{
		return this->SendError(403);		//Without reading the body.
	}
	return this->SendError(404);
}

class TestServer : public HttpServer {
protected:
	virtual HttpSession *NewSession(void) { return new TestSession(); }
};

static int ServerThread(void *pArgument)
{
	((HttpServer *)pArgument)->Run();
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The client with the server.

static bool Fetch(HttpClient *pClient, const char *sPath, TextBuffer *pOut, uint uPort = TEST_PORT)
{
	char sUrl[URL_MAX];
	snprintf(sUrl, sizeof(sUrl), "http://" THIS_SYSTEM ":%u%s", uPort, sPath);
	pOut->Clear();
	return pClient->Get(sUrl) && pClient->ReadAll(pOut, 16 * 1024 * 1024);
}

//The body must be this text.
static void CheckText(const char *sName, HttpClient *pClient, const char *sPath, uint uStatus, const char *sText, uint uPort = TEST_PORT)
{
	TextBuffer Body;
	char sWhy[512];
	const bool bGood = Fetch(pClient, sPath, &Body, uPort);
	snprintf(sWhy, sizeof(sWhy), "(%u, \"%s\", %s)", pClient->Status(), Body.Text(), pClient->ErrorText());
	Check(sName, bGood && pClient->Status() == uStatus && strcmp(Body.Text(), sText) == 0, sWhy);
}

//It must fail, and have said so.
static void CheckFails(const char *sName, HttpClient *pClient, const char *sPath, const char *sError, uint uPort = TEST_PORT)
{
	TextBuffer Body;
	const bool bGood = Fetch(pClient, sPath, &Body, uPort);
	Check(sName, !bGood && InStr(sError, pClient->ErrorText()) >= 0, pClient->ErrorText());
}

static void TestAnswers(bool bKeep)
{
	HttpClient Client;
	Client.SetKeepAlive(bKeep);
	char sValue[64];
	CheckText("a text", &Client, "/text", 200, "Hello!\n");
	Check("its status line", strcmp(Client.StatusLine(), "HTTP/1.1 200 OK") == 0, Client.StatusLine());
	Check("its length", Client.Length() == 7);
	Check("its type", Client.GetHeader("content-type", sValue, sizeof(sValue)) && strcmp(sValue, "text/plain; charset=utf-8") == 0, sValue);
	Check("its header", Client.GetHeader("X-Test", sValue, sizeof(sValue)) && strcmp(sValue, "one") == 0, sValue);
	Check("no header", !Client.GetHeader("X-Tes", sValue, sizeof(sValue)) && !sValue[0]);
	CheckText("404", &Client, "/nothing", 404, "404 Not Found\n");
	CheckText("a forgotten answer", &Client, "/forget", 500, "500 Internal Server Error\n");
	CheckText("204", &Client, "/status?204", 204, "");
	CheckText("202 without a body", &Client, "/status?202", 202, "");
	CheckText("304", &Client, "/status?304", 304, "");
	CheckText("two parts", &Client, "/flush", 200, "first\nsecond\n");

	//Around the sizes of the buffers.
	static const uint uSizes[] = { 0, 1, 2, 776, 777, 778, 4095, 4096, 32767, 32768, 32769, 36863, 36864, 36865, 65536, 1000000 };
	for(uint uSize = 0; uSize < sizeof(uSizes) / sizeof(uSizes[0]); uSize++)
	{
		for(uint uKind = 0; uKind < 2; uKind++)
		{
			TextBuffer Body;
			char sPath[64];
			snprintf(sPath, sizeof(sPath), "/%s?%u", uKind ? "chunks" : "length", uSizes[uSize]);
			const bool bGood = Fetch(&Client, sPath, &Body);
			Check(sPath, bGood && Body.Length() == uSizes[uSize] && SameTest((const byte *)Body.Text(), Body.Length(), 0), Client.ErrorText());
		}
	}

	CheckFails("a body that is too short", &Client, "/short", "lost");
	CheckFails("a body that is too long", &Client, "/toomuch", "lost");
	CheckText("after that", &Client, "/text", 200, "Hello!\n");

	TextBuffer Small;
	Check("a limit", Client.Get("http://" THIS_SYSTEM ":18080/length?5000") && !Client.ReadAll(&Small, 4999) && Client.Get("http://" THIS_SYSTEM
		":18080/chunks?50000") && !Client.ReadAll(&Small, 4999));
	byte Exact[100];
	Check("exactly so many bytes", Client.Get("http://" THIS_SYSTEM ":18080/chunks?100") && Client.ReadExact(Exact, 100) && SameTest(Exact, 100, 0)
		&& Client.Read(Exact, 100) == 0 && Client.Read(Exact, 100) == 0);
	Check("more than there is", Client.Get("http://" THIS_SYSTEM ":18080/length?50") && !Client.ReadExact(Exact, 51) && Client.Read(Exact, 1) == HTTP_FAILED);
	Check("HEAD", Client.Request("HEAD", "http://" THIS_SYSTEM ":18080/length?5000") && Client.Status() == 200 && Client.Length() == 5000
		&& Client.Read(Exact, 100) == 0, Client.ErrorText());
	Check("HEAD of chunks", Client.Request("HEAD", "http://" THIS_SYSTEM ":18080/chunks?5000") && Client.Read(Exact, 100) == 0, Client.ErrorText());
}

static void TestRequests(bool bKeep)
{
	HttpClient Client;
	TextBuffer Body;
	Client.SetKeepAlive(bKeep);
	Check("a header", Client.AddHeader("X-Key", "abc") && Client.AddHeader("Authorization", "secret"));
	Check("a header with a line break", !Client.AddHeader("X-Bad", "a\r\nX-Other: b") && !Client.AddHeader("X-B\nad", "a"));
	CheckText("what the server gets", &Client, "/request?a=1&b=2#part", 200, "GET|/request|a=1&b=2|" THIS_SYSTEM "|abc|secret");
	CheckText("sent on to the same server", &Client, "/go?302,/request?x", 200, "GET|/request|x|" THIS_SYSTEM "|abc|secret");
	CheckText("sent on to another port", &Client, "/go?307,http://" THIS_SYSTEM ":18082/request", 200, "GET|/request||" THIS_SYSTEM "|abc|");
	Client.ClearHeaders();
	CheckText("without the headers", &Client, "/request", 200, "GET|/request||" THIS_SYSTEM "||");

	static const uint uSizes[] = { 0, 1, 4096, 20000, 500000, 4 * 1024 * 1024 };
	byte *pTest = (byte *)malloc(5 * 1024 * 1024);
	FillTest(pTest, 5 * 1024 * 1024, 0);
	for(uint uSize = 0; uSize < sizeof(uSizes) / sizeof(uSizes[0]); uSize++)
	{
		char sName[64];
		snprintf(sName, sizeof(sName), "POST of %u bytes", uSizes[uSize]);
		Body.Clear();
		const bool bGood = Client.Post("http://" THIS_SYSTEM ":18080/echo", "test/test", pTest, uSizes[uSize]) && Client.ReadAll(&Body, 8 * 1024 * 1024);
		Check(sName, bGood && Client.Status() == 200 && Body.Length() == uSizes[uSize] && SameTest((const byte *)Body.Text(), Body.Length(), 0),
			Client.ErrorText());
	}
	Check("POST of too much", !Client.Post("http://" THIS_SYSTEM ":18080/echo", "test/test", pTest, 4 * 1024 * 1024 + 1) || Client.Status() == 413);
	Check("POST that nobody reads", Client.Post("http://" THIS_SYSTEM ":18080/refuse", "test/test", pTest, 50000) && Client.Status() == 403, Client.ErrorText());
	free(pTest);

	//303 becomes a GET, 307 stays what it was.
	Body.Clear();
	Check("POST and 303", Client.Post("http://" THIS_SYSTEM ":18080/go?303,/request", "text/plain", "abc", 3) && Client.ReadAll(&Body, 1000)
		&& strncmp(Body.Text(), "GET|", 4) == 0, Body.Text());
	Body.Clear();
	Check("POST and 307", Client.Post("http://" THIS_SYSTEM ":18080/go?307,/echo", "text/plain", "abc", 3) && Client.ReadAll(&Body, 1000)
		&& strcmp(Body.Text(), "abc") == 0, Body.Text());
	Check("where it was in the end", strcmp(Client.Url(), "http://" THIS_SYSTEM ":18080/echo") == 0, Client.Url());
	CheckFails("a circle", &Client, "/again", "keeps sending");
	CheckFails("sent on to a file", &Client, "/go?302,file:///C:/Startup.yaml", "not valid");
	Client.SetRedirects(0);
	char sTo[64];
	Check("not sent on", Client.Get("http://" THIS_SYSTEM ":18080/go?302,/text") && Client.Status() == 302 && Client.GetHeader("Location", sTo, sizeof(sTo))
		&& strcmp(sTo, "/text") == 0, Client.ErrorText());

	Check("no web address", !Client.Get("ftp://" THIS_SYSTEM "/") && !Client.Get("http:///") && !Client.Get("http://a:99999/") && !Client.Get(""));
	Check("nobody there", !Client.Get("http://" THIS_SYSTEM ":18099/") && Client.ErrorText()[0]);
}

static void TestKeepAlive(void)
{
	HttpClient Client, Other;
	TextBuffer First, Second;
	Client.SetKeepAlive(true);
	Fetch(&Client, "/number", &First);
	Fetch(&Client, "/text", &Second);
	Fetch(&Client, "/chunks?5000", &Second);
	Fetch(&Client, "/number", &Second);
	Check("the same connection", First.Length() && strcmp(First.Text(), Second.Text()) == 0, Second.Text());
	Other.SetKeepAlive(true);
	Fetch(&Other, "/number", &Second);
	Check("shared with another client", strcmp(First.Text(), Second.Text()) == 0, Second.Text());
	Client.SetKeepAlive(false);
	Fetch(&Client, "/number", &Second);
	Check("another connection", Second.Length() && strcmp(First.Text(), Second.Text()) != 0, Second.Text());
	Sleep(TEST_IDLE + 700);		//The server closes it.
	Fetch(&Other, "/number", &Second);
	Check("a new one after a while", Second.Length() && strcmp(First.Text(), Second.Text()) != 0, Other.ErrorText());
}

static volatile bool gCancel;

static int CancelThread(void *pArgument)
{
	Sleep(300);
	gCancel = true;
	return 0;
}

static void TestTimes(void)
{
	HttpClient Client;
	Client.SetTimeouts(1000, 300);
	CheckFails("a server that is too slow", &Client, "/slow?800", "does not answer");
	Client.SetTimeouts(1000, 5000);
	CheckText("a slow server", &Client, "/slow?500", 200, "slow");
	uint uThread;
	int iExitCode;
	gCancel = false;
	Client.SetCancel(&gCancel);
	CreateThread(&CancelThread, NULL, &uThread);
	const uint uStart = GetTickCount();
	CheckFails("cancelled", &Client, "/slow?3000", "Stopped");
	Check("soon", GetTickCount() - uStart < 1500);
	WaitThread(uThread, WAIT_FOREVER, &iExitCode);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The server with requests as text.

//Sends sRequest, a byte at a time if bSlow, and compares the start of the answer, and how often one starts.
static void CheckRaw(const char *sName, const char *sRequest, const char *sAnswer, uint uAnswers, bool bSlow = false)
{
	TcpConnection Connection;
	TextBuffer Got;
	uint uIp;
	Network::ParseIp(THIS_SYSTEM, &uIp);
	if(!Connection.Connect(uIp, TEST_PORT, 5000))
	{
		Check(sName, false, "(no connection)");
		return;
	}
	if(bSlow)
	{
		for(const char *p = sRequest; *p; p++)
		{
			Connection.Send(p, 1);
			Sleep(1);
		}
	}
	else{
		Connection.SendText(sRequest);
	}
	char Part[1024];
	uint uBytes;
	while((uBytes = Connection.Receive(Part, sizeof(Part), 5000)) != 0 && uBytes != NET_TIMEOUT && uBytes != NET_ERROR)
	{
		Got.Add(Part, uBytes);
	}
	uint uFound = 0;
	for(const char *p = Got.Text(); *p; p++)
	{
		uFound += (strncmp(p, "HTTP/1.1 ", 9) == 0) ? 1 : 0;
	}
	Check(sName, strncmp(Got.Text(), sAnswer, strlen(sAnswer)) == 0 && uFound == uAnswers, Got.Text());
}

static void TestRaw(void)
{
	#define END "Connection: close\r\n\r\n"
	CheckRaw("a byte at a time", "GET /text HTTP/1.1\r\nHost: a\r\n" END, "HTTP/1.1 200 OK\r\n", 1, true);
	CheckRaw("three at once", "GET /text HTTP/1.1\r\nHost: a\r\n\r\nGET /nothing HTTP/1.1\r\nHost: a\r\n\r\nGET /text HTTP/1.1\r\nHost: a\r\n" END,
		"HTTP/1.1 200 OK\r\n", 3);
	CheckRaw("a body between two", "POST /echo HTTP/1.1\r\nHost: a\r\nContent-Length: 5\r\n\r\nhelloGET /text HTTP/1.1\r\nHost: a\r\n" END, "HTTP/1.1 200 OK\r\n", 2);
	CheckRaw("a body that nobody reads", "POST /refuse HTTP/1.1\r\nHost: a\r\nContent-Length: 5\r\n\r\nhelloGET /text HTTP/1.1\r\nHost: a\r\n" END,
		"HTTP/1.1 403 Forbidden\r\n", 2);
	CheckRaw("chunks", "POST /echo HTTP/1.1\r\nHost: a\r\nTransfer-Encoding: chunked\r\n\r\n5\r\nhello\r\n6;x=y\r\n world\r\n0\r\nX-End: 1\r\n\r\n"
		"GET /text HTTP/1.1\r\nHost: a\r\n" END, "HTTP/1.1 200 OK\r\nServer: TightOS\r\nContent-Type: text/plain\r\nContent-Length: 11\r\n", 2);
	CheckRaw("chunks, a byte at a time", "POST /echo HTTP/1.1\r\nHost: a\r\nTransfer-Encoding: chunked\r\n" END "5\r\nhello\r\n0\r\n\r\n",
		"HTTP/1.1 200 OK\r\nServer: TightOS\r\nContent-Type: text/plain\r\nContent-Length: 5\r\n", 1, true);
	CheckRaw("damaged chunks", "POST /echo HTTP/1.1\r\nHost: a\r\nTransfer-Encoding: chunked\r\n\r\nxyz\r\n", "", 0);
	CheckRaw("100-continue", "POST /echo HTTP/1.1\r\nHost: a\r\nExpect: 100-continue\r\nContent-Length: 5\r\n" END "hello",
		"HTTP/1.1 100 Continue\r\n\r\nHTTP/1.1 200 OK\r\n", 2);
	CheckRaw("HTTP/1.0", "GET /text HTTP/1.0\r\n\r\n", "HTTP/1.1 200 OK\r\n", 1);
	CheckRaw("HTTP/1.0 without chunks", "GET /chunks?5 HTTP/1.0\r\n\r\n",
		"HTTP/1.1 200 OK\r\nServer: TightOS\r\nContent-Type: application/octet-stream\r\nConnection: close\r\n\r\n", 1);
	CheckRaw("a whole address", "GET http://a/text HTTP/1.1\r\nHost: a\r\n" END, "HTTP/1.1 200 OK\r\n", 1);
	CheckRaw("no host", "GET /text HTTP/1.1\r\n" END, "HTTP/1.1 400 Bad Request\r\n", 1);
	CheckRaw("no version", "GET /text\r\nHost: a\r\n" END, "HTTP/1.1 400 Bad Request\r\n", 1);
	CheckRaw("another version", "GET /text HTTP/2.0\r\nHost: a\r\n" END, "HTTP/1.1 505 HTTP Version Not Supported\r\n", 1);
	CheckRaw("no path", "GET text HTTP/1.1\r\nHost: a\r\n" END, "HTTP/1.1 400 Bad Request\r\n", 1);
	CheckRaw("a wrong length", "POST /echo HTTP/1.1\r\nHost: a\r\nContent-Length: -5\r\n\r\n", "HTTP/1.1 400 Bad Request\r\n", 1);
	CheckRaw("a huge length", "POST /echo HTTP/1.1\r\nHost: a\r\nContent-Length: 99999999999999999999\r\n\r\n", "HTTP/1.1 413 Content Too Large\r\n", 1);
	CheckRaw("a length and chunks", "POST /echo HTTP/1.1\r\nHost: a\r\nContent-Length: 5\r\nTransfer-Encoding: chunked\r\n\r\n", "HTTP/1.1 400 Bad Request\r\n", 1);
	CheckRaw("an unknown encoding", "POST /echo HTTP/1.1\r\nHost: a\r\nTransfer-Encoding: gzip\r\n\r\n", "HTTP/1.1 501 Not Implemented\r\n", 1);
	CheckRaw("half a request", "GET /text HTTP/1.1\r\nHos", "", 0);
	CheckRaw("half a body", "POST /echo HTTP/1.1\r\nHost: a\r\nContent-Length: 50\r\n\r\nhello", "", 0);

	TextBuffer Long;
	Long.Add("GET /text HTTP/1.1\r\nHost: a\r\nX-Long: ");
	while(Long.Length() < HTTP_REQUEST_SIZE)
	{
		Long.Add('a');
	}
	CheckRaw("headers that are too long", Long.Text(), "HTTP/1.1 431 ", 1);
	Long.Cut(HTTP_REQUEST_SIZE - 23);
	Long.Add("\r\n" END);
	Check("the longest request", Long.Length() == HTTP_REQUEST_SIZE);
	CheckRaw("the longest request", Long.Text(), "HTTP/1.1 200 OK\r\n", 1);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The client with answers as text.

static const char *gRawAnswer;
static bool gRawSlow;
static uint gRawRequests;		//That it answers in one connection.
static TcpListener *gRawListener;

static int RawThread(void *pArgument)
{
	while(gRawListener->IsOpen())
	{
		TcpConnection Connection;
		if(!gRawListener->Accept(&Connection, 300))
		{
			continue;
		}
		char sLine[1024];
		for(uint uRequest = 0; uRequest < gRawRequests; uRequest++)
		{
			do
			{
				if(!Connection.ReceiveLine(sLine, sizeof(sLine), 2000))
				{
					sLine[0] = '\0';
				}
			}
			while(sLine[0]);
			if(!gRawSlow)
			{
				Connection.SendText(gRawAnswer);
				continue;
			}
			for(const char *p = gRawAnswer; *p; p++)
			{
				Connection.Send(p, 1);
				Sleep(1);
			}
		}
		Connection.Close();
	}
	return 0;
}

static void CheckAnswer(const char *sName, const char *sAnswer, const char *sBody, const char *sError)
{
	for(uint uTry = 0; uTry < 4; uTry++)
	{
		HttpClient Client;
		char sWhole[128];
		Client.SetKeepAlive((uTry & 2) != 0);
		gRawAnswer = sAnswer;
		gRawSlow = (uTry & 1) != 0;
		gRawRequests = 1;
		snprintf(sWhole, sizeof(sWhole), "%s%s%s", sName, (uTry & 1) ? ", a byte at a time" : "", (uTry & 2) ? ", kept" : "");
		if(sError)
		{
			CheckFails(sWhole, &Client, "/", sError, RAW_PORT);
		}
		else{
			CheckText(sWhole, &Client, "/", 200, sBody, RAW_PORT);
		}
	}
}

static void TestRawAnswers(void)
{
	TcpListener Listener;
	uint uThread;
	int iExitCode;
	gRawListener = &Listener;
	if(!Listener.Listen(RAW_PORT) || !CreateThread(&RawThread, NULL, &uThread))
	{
		Check("the port for the answers", false);
		return;
	}
	CheckAnswer("until the end", "HTTP/1.1 200 OK\r\n\r\nhello", "hello", NULL);
	CheckAnswer("without \\r", "HTTP/1.1 200 OK\nContent-Length: 5\n\nhello", "hello", NULL);
	CheckAnswer("no text in the status", "HTTP/1.1 200\r\nContent-Length: 5\r\n\r\nhello", "hello", NULL);
	CheckAnswer("an empty text in the status", "HTTP/1.1 200 \r\nContent-Length: 5\r\n\r\nhello", "hello", NULL);
	CheckAnswer("more than the length", "HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\nhello world", "hello", NULL);
	CheckAnswer("100 before it", "HTTP/1.1 100 Continue\r\nX: y\r\n\r\nHTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\nhello", "hello", NULL);
	CheckAnswer("chunks with more", "HTTP/1.1 200 OK\r\nTransfer-Encoding: Chunked\r\n\r\n0005;a=b\r\nhello\r\nA\r\n, 0123456\n\r\n0\r\nX-End: 1\r\n\r\n",
		"hello, 0123456\n", NULL);
	CheckAnswer("chunks without the last line", "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n5\r\nhello\r\n0\r\n", "hello", NULL);
	CheckAnswer("chunks that stop", "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n5\r\nhello\r\n", NULL, "lost");
	CheckAnswer("half a chunk", "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n5\r\nhel", NULL, "lost");
	CheckAnswer("no chunks", "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\nhello\r\n", NULL, "damaged");
	CheckAnswer("too short", "HTTP/1.1 200 OK\r\nContent-Length: 50\r\n\r\nhello", NULL, "lost");
	CheckAnswer("compressed", "HTTP/1.1 200 OK\r\nContent-Encoding: gzip\r\nContent-Length: 5\r\n\r\nhello", NULL, "compressed");
	CheckAnswer("nothing", "", NULL, "lost");
	CheckAnswer("half the headers", "HTTP/1.1 200 OK\r\nContent-Le", NULL, "lost");
	CheckAnswer("something else", "SSH-2.0-Other\r\n", NULL, "like a web server");
	CheckAnswer("only a line", "\r\n\r\n\r\n", NULL, "like a web server");

	//The server closes the connection after two answers, although it said nothing: the third request needs a new one.
	HttpClient Client;
	Client.SetKeepAlive(true);
	gRawAnswer = "HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\nhello";
	gRawSlow = false;
	gRawRequests = 2;
	for(uint uRequest = 0; uRequest < 7; uRequest++)
	{
		CheckText("a connection that ends", &Client, "/", 200, "hello", RAW_PORT);
	}
	Listener.Close();
	WaitThread(uThread, WAIT_FOREVER, &iExitCode);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void TestAddresses(void)
{
	WEBADDRESS Address, Other;
	char sText[URL_MAX];
	Check("an address", Url::Parse("https://user:p%40ss:x@Example.com:8443/a b?c=\xE9#d", &Address) && Address.bSecure && Address.uPort == 8443
		&& strcmp(Address.sHost, "Example.com") == 0 && strcmp(Address.sPath, "/a%20b?c=%E9") == 0 && strcmp(Address.sUser, "user") == 0
		&& strcmp(Address.sPassword, "p@ss:x") == 0, Address.sPath);
	Url::Format(&Address, sText, sizeof(sText));
	Check("and back", strcmp(sText, "https://Example.com:8443/a%20b?c=%E9") == 0, sText);
	Check("a short one", Url::Parse("http://a?b", &Address) && Address.uPort == 80 && strcmp(Address.sPath, "/?b") == 0, Address.sPath);
	Check("without a path", Url::Parse("http://a:/", &Address) && Url::Parse("HTTP://A#b", &Other) && Url::SameServer(&Address, &Other)
		&& strcmp(Other.sPath, "/") == 0);
	Check("not the same server", Url::Parse("https://a/", &Other) && !Url::SameServer(&Address, &Other));
	static const char *const sWrong[] = { "", "a", "http:", "http://", "http://:80/", "http://a:0/", "http://a:65536/", "http://a:8x/", "http://a b/",
		"http://a\r\nb/", "file:///C:/a", "http:/a", "http://%00@a/" };
	for(uint uWrong = 0; uWrong < sizeof(sWrong) / sizeof(sWrong[0]); uWrong++)
	{
		Check("a wrong address", !Url::Parse(sWrong[uWrong], &Address), sWrong[uWrong]);
	}
}

//The limited server, by the address that this system has for others.
static bool FetchByAddress(const char *sIp)
{
	HttpClient Client;
	char sUrl[64];
	snprintf(sUrl, sizeof(sUrl), "http://%s:%d/text", sIp, LIMITED_PORT);
	return Client.Get(sUrl) && Client.Status() == 200;
}

//127.0.0.1 is always allowed, so this needs a network card.
static void TestAddresses(TestServer *pLimited)
{
	static const char *const sOther[] = { "192.0.2.1", "192.0.2.0/24", "198.51.100.0/30", "255.255.255.255/32" };
	static const char *const sBits[] = { "", "/32", "/31", "/24", "/9", "/1", "/0" };
	HttpClient Client;
	TextBuffer Body;
	SYSNETINFO Info;
	char sIp[IP_TEXT_SIZE], sAllowed[IP_TEXT_SIZE + 4];
	if(!Network::GetInfo(&Info) || !Info.bConfigured)
	{
		printf("  Without a network, who can connect is not tested.\n");
		return;
	}
	Network::FormatIp(Info.uIp, sIp);
	for(uint uText = 0; uText < sizeof(sBits) / sizeof(sBits[0]); uText++)
	{
		snprintf(sAllowed, sizeof(sAllowed), "%s%s", sIp, sBits[uText]);
		Check("allowed", pLimited->SetAllowed(sAllowed) && FetchByAddress(sIp), sAllowed);
	}
	for(uint uText = 0; uText < sizeof(sOther) / sizeof(sOther[0]); uText++)
	{
		Check("not allowed", pLimited->SetAllowed(sOther[uText]) && !FetchByAddress(sIp), sOther[uText]);
		Check("this system", Fetch(&Client, "/text", &Body, LIMITED_PORT), sOther[uText]);
	}
}

static void TestAllowed(TestServer *pLimited)
{
	HttpClient Client;
	TextBuffer Body;
	static const char *const sGood[] = { THIS_SYSTEM, "10.0.0.5", "0.0.0.0", "0.0.0.0/0", "0.0.0.0/32" };
	static const char *const sWrong[] = { "", "abc", "10.0.0", "10.0.0.0/33", "10.0.0.0/", "10.0.0.0/x", "10.0.0.0/123", "255.255.255.255/320" };
	for(uint uText = 0; uText < sizeof(sGood) / sizeof(sGood[0]); uText++)
	{
		Check("allowed", pLimited->SetAllowed(sGood[uText]) && Fetch(&Client, "/text", &Body, LIMITED_PORT), sGood[uText]);
	}
	TestAddresses(pLimited);
	for(uint uText = 0; uText < sizeof(sWrong) / sizeof(sWrong[0]); uText++)
	{
		Check("no address", !pLimited->SetAllowed(sWrong[uText]), sWrong[uText]);
	}
	pLimited->SetAllowed(HTTP_EVERYONE);

	//It takes two connections at once.
	HttpClient First, Second;
	Check("the first two", First.Get("http://" THIS_SYSTEM ":18082/chunks?9000000") && Second.Get("http://" THIS_SYSTEM ":18082/chunks?9000000"));
	Check("the third", Client.Get("http://" THIS_SYSTEM ":18082/text") && Client.Status() == 503, Client.ErrorText());
	First.Close();
	Second.Close();
	Sleep(700);
	CheckText("after them", &Client, "/text", 200, "Hello!\n", LIMITED_PORT);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static volatile uint gThreadErrors;

static int ManyThread(void *pArgument)
{
	const uint uThread = (uint)(uintptr_t)pArgument;
	HttpClient Client;
	Client.SetKeepAlive((uThread & 1) != 0);
	for(uint uRequest = 0; uRequest < THREAD_REQUESTS; uRequest++)
	{
		TextBuffer Body;
		char sPath[64];
		const uint uSize = (uThread * 7919 + uRequest * 3571) % 100000;
		snprintf(sPath, sizeof(sPath), "/%s?%u", (uRequest & 1) ? "chunks" : "length", uSize);
		if(!Fetch(&Client, sPath, &Body) || Body.Length() != uSize || !SameTest((const byte *)Body.Text(), uSize, 0))
		{
			AtomicAdd(&gThreadErrors, 1);
		}
	}
	return 0;
}

static void TestMany(void)
{
	uint uThreads[THREADS];
	int iExitCode;
	const uint uStart = GetTickCount();
	for(uint uThread = 0; uThread < THREADS; uThread++)
	{
		CreateThread(&ManyThread, (void *)(uintptr_t)uThread, &uThreads[uThread], CLIENT_STACK);
	}
	for(uint uThread = 0; uThread < THREADS; uThread++)
	{
		WaitThread(uThreads[uThread], WAIT_FOREVER, &iExitCode);
	}
	Check("many threads at once", !gThreadErrors);
	printf("  %u requests of %u threads: %u ms\n", THREADS * THREAD_REQUESTS, THREADS, GetTickCount() - uStart);
}

static void Measure(void)
{
	static byte Piece[32768];
	HttpClient Client;
	TextBuffer Body;
	char sUrl[128];
	for(uint uKeep = 0; uKeep < 2; uKeep++)
	{
		Client.SetKeepAlive(uKeep != 0);
		const uint uStart = GetTickCount();
		for(uint uRequest = 0; uRequest < SPEED_REQUESTS; uRequest++)
		{
			Fetch(&Client, "/text", &Body);
		}
		printf("  %u requests, %s: %u ms\n", SPEED_REQUESTS, uKeep ? "one connection" : "a connection for each", GetTickCount() - uStart);
	}
	snprintf(sUrl, sizeof(sUrl), "http://" THIS_SYSTEM ":%u/speed?%u", TEST_PORT, SPEED_BYTES);
	const uint uStart = GetTickCount();
	ui64 uTotal = 0;
	uint uBytes;
	for(bool bGood = Client.Get(sUrl); bGood && (uBytes = Client.Read(Piece, sizeof(Piece))) != 0 && uBytes != HTTP_FAILED; )
	{
		uTotal += uBytes;
	}
	Check("a large body", uTotal == SPEED_BYTES, Client.ErrorText());
	const uint uTime = GetTickCount() - uStart;
	printf("  %u MB: %u ms\n", SPEED_BYTES / 1024 / 1024, uTime);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	const char *sArguments = GetArguments();
	char sWord[16], sPort[16];
	TestServer Server;
	if(NextArgument(&sArguments, sWord, sizeof(sWord)))
	{
		const uint uPort = NextArgument(&sArguments, sPort, sizeof(sPort)) ? atoi(sPort) : TEST_PORT;
		if(strcmpi(sWord, "serve") != 0 || !uPort || uPort > 65535)
		{
			printf("Usage: HTTPTEST [serve [port]]\n");
			return 1;
		}
		if(!Server.Start(uPort))
		{
			printf("Port %u is in use.\n", uPort);
			return 1;
		}
		printf("Listening on port %u. CTRL+C stops.\n", uPort);
		Server.Run();
		return 0;
	}

	TestServer Limited;
	uint uServer, uLimited;
	int iExitCode;
	Server.SetIdleTime(TEST_IDLE);
	if(!Server.Start(TEST_PORT) || !Limited.Start(LIMITED_PORT, 2) || !CreateThread(&ServerThread, &Server, &uServer)
		|| !CreateThread(&ServerThread, &Limited, &uLimited))
	{
		printf("The server could not start.\n");
		return 1;
	}
	printf("\n");
	TestAddresses();
	TestAnswers(false);
	TestAnswers(true);
	TestRequests(false);
	TestRequests(true);
	TestKeepAlive();
	TestTimes();
	TestRaw();
	TestRawAnswers();
	TestAllowed(&Limited);
	TestMany();
	Measure();
	Server.Stop();
	Limited.Stop();
	WaitThread(uServer, WAIT_FOREVER, &iExitCode);
	WaitThread(uLimited, WAIT_FOREVER, &iExitCode);
	Check("all sessions ended", !Server.ClientCount() && !Limited.ClientCount());
	printf("%d tests passed, %d failed.\n", gPassed, gFailed);
	return gFailed ? 1 : 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
