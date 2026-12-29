////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _HTTP_HTTPSERVER_H_
#define _HTTP_HTTPSERVER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    HttpServer: listens on a port and gives each connection an HttpSession of its own, on a thread of its own. An application makes a session
        class that answers the requests, and a server class that makes them:

            class HelloSession : public HttpSession {
            protected:
                virtual bool OnRequest(void)
                {
                    if(strcmp(this->Path(), "/hello") != 0)
                    {
                        return this->SendError(404);
                    }
                    return this->SendText(200, "text/plain; charset=utf-8", "Hello!\n");
                }
            };

            class HelloServer : public HttpServer {
            protected:
                virtual HttpSession *NewSession(void) { return new HelloSession(); }
            };

            HelloServer Server;
            if(Server.Start(8080))
            {
                Server.Run();		//Until Stop() or CTRL+C.
            }

    It does HTTP/1.1, and 1.0. A connection stays open for the next request. There is no date in the answers, because the clock of the system
        has no time zone. There is no encryption.
    Sessions run at the same time, so what they share needs a Mutex. An object of a session answers all requests of its connection, one after
        the other.

    An application that uses it names these directories in its Build.bat: BuildApplication.bat "%~dp0" NAME Http Text Tls
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define HTTP_REQUEST_SIZE		16384	//The longest request: its first line and its headers.
#define HTTP_CHUNKED			0xFFFFFFFFFFFFFFFFull	//The length of an answer that is not known yet, for HttpSession::Begin().
#define HTTP_BODY_FAILED		0xFFFFFFFFu		//From HttpSession::Read().
#define HTTP_DEFAULT_CLIENTS	32
#define HTTP_DEFAULT_IDLE		15000
#define HTTP_EVERYONE			"0.0.0.0"		//For HttpServer::SetAllowed().

#define HTTP_BODY_BUFFER		4096	//For what comes after the headers.
#define HTTP_HEADER_BUFFER		4096	//The headers of an answer.
#define HTTP_DATA_BUFFER		32768	//Its content is sent in pieces of this size.
#define HTTP_CHUNK_START		10		//"00008000\r\n" before a piece, when the length is not known.
#define HTTP_CHUNK_END			16		//"\r\n" after it, and "0\r\n\r\n" after the last one.

const char *HttpStatusText(uint uStatus);	//"Not Found" for 404.

class HttpServer;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class HttpSession {
public:
	HttpSession(void);
	virtual ~HttpSession(void);

	uint Number(void) const { return this->uNumber; }		//1 for the first connection of the server, then 2...
	HttpServer *Server(void) const { return this->pServer; }

protected:
	friend class HttpServer;

	//Answers one request: with one of the Send functions, or with Begin(), Write() and End(). False closes the connection.
	virtual bool OnRequest(void) = 0;
	//After each answer, for a log. Also for the errors that the server sends itself, then Method() and Path() can be "".
	virtual void OnAnswered(uint uStatus, ui64 uBytes) {}
	virtual void OnClose(void) {}							//It ended, for whatever reason. Its connection may be closed.

	//The request. These are only valid in OnRequest():
	const char *Method(void) const { return this->sMethod; }	//Like "GET".
	const char *Path(void) const { return this->sPath; }		//"/page", as the client sent it: with %XX, and without what is after the "?".
	const char *Query(void) const { return this->sQuery; }		//That, or "".
	const char *Headers(void) const { return this->sHeaders; }	//All of them, from the "\n" before the first one, for HttpFindHeader().
	bool GetHeader(const char *sName, char *sOut, uint uSize) const;	//False if it is not there. Cuts off what does not fit.
	const char *Peer(void) const { return this->sPeer; }		//The address of the client, like "10.0.0.5".

	//What comes after the headers, like for a POST. What is not read is skipped.
	bool HasBody(void) const { return this->bBodyChunked || this->uBodySize; }
	ui64 BodySize(void) const { return this->bBodyChunked ? HTTP_CHUNKED : this->uBodySize; }	//HTTP_CHUNKED if the client did not say.
	uint Read(void *pOut, uint uMaxBytes);					//The bytes, 0 at the end, HTTP_BODY_FAILED if the connection ended or gave nothing.
	//All of it, with a null after it, for the caller to free(). NULL if it is larger than uMaxBytes, did not come, or there is no memory:
	//	*pStatus is then the status to answer with.
	char *ReadAll(uint uMaxBytes, uint *pLength, uint *pStatus);

	//A complete answer. All return false if the connection can not be used any more, so OnRequest() can return what they do.
	//	sHeaders has more headers, each with "\r\n" at the end, or is NULL. Without content, sType is NULL.
	bool Send(uint uStatus, const char *sType, const void *pContent, uint uBytes, const char *sHeaders = NULL);
	bool SendText(uint uStatus, const char *sType, const char *sText, const char *sHeaders = NULL);
	bool SendFile(uint uStatus, const char *sType, File *pFile, ui64 uBytes, const char *sHeaders = NULL);	//The next bytes of it. Closes it.
	virtual bool SendError(uint uStatus, const char *sHeaders = NULL);	//A line like "404 Not Found". The server calls it too, for its own errors.

	//An answer in pieces. uLength is the size of all of them, or HTTP_CHUNKED. They are collected until the buffer is full: Flush() sends them
	//	now, for a client that waits for each.
	bool Begin(uint uStatus, const char *sType, ui64 uLength, const char *sHeaders = NULL);
	bool Write(const void *pContent, uint uBytes);
	bool Flush(void);
	bool End(void);											//False also if it was less than uLength.

	bool IsHead(void) const { return this->bHead; }			//HEAD: the answer goes without its content. Write() takes care of that.
	void CloseAfterwards(void) { this->bKeepAlive = false; }	//Before the answer: the connection is not used for another request.

private:
	//Not copied: two objects would close the same connection.
	HttpSession(const HttpSession &);
	HttpSession &operator=(const HttpSession &);

	static int ThreadProc(void *pArgument);
	void Run(void);
	uint ReadRequest(void);
	uint ParseRequest(void);
	uint ParseBody(void);
	bool SkipBody(void);
	void NextRequest(void);
	bool FillBody(void);
	bool ReadBodyLine(char *sOut, uint uSize);
	uint ReadRaw(void *pOut, uint uMaxBytes);
	bool SendBuffer(bool bLast);
	void StartPiece(void);
	bool Fail(void);

	HttpServer *pServer;
	TcpConnection Connection;
	char sPeer[IP_TEXT_SIZE];
	uint uNumber;
	uint uThread;
	volatile uint uFinished;	//The thread has ended, or is about to.

	//The request:
	char InBuffer[HTTP_REQUEST_SIZE + HTTP_BODY_BUFFER];
	uint uReceived;				//Bytes in it, also of the next one when the client does not wait.
	uint uRequestSize;			//Of the first line and the headers.
	uint uPosition;				//What comes next of the body.
	char sMethod[16];
	const char *sPath;			//These are in InBuffer.
	const char *sQuery;
	const char *sHeaders;
	bool bOld;					//HTTP/1.0
	bool bHead;
	bool bKeepAlive;
	bool bExpects;				//It waits until it hears that the body is wanted.
	bool bBodyChunked;
	bool bFirstChunk;
	bool bBodyEnd;
	ui64 uBodySize;
	ui64 uBodyLeft;				//Of all of it, or of this chunk.

	//The answer:
	byte OutBuffer[HTTP_HEADER_BUFFER + HTTP_CHUNK_START + HTTP_DATA_BUFFER + HTTP_CHUNK_END];
	uint uUsed;					//Bytes in it.
	uint uPiece;				//Where the chunk starts in it.
	bool bBegun;
	bool bAnswered;
	bool bNoContent;			//None is sent, whatever Write() gets.
	bool bChunked;
	uint uStatus;
	ui64 uLeft;					//What Write() still has to get.
	ui64 uSent;					//Of the content.
	bool bBroken;				//The connection can not be used any more.

protected:
	//Room for new virtual functions, see Documentation\Kernel\Compatibility.md.
	virtual void ReservedHttpSession1(void);
	virtual void ReservedHttpSession2(void);
	virtual void ReservedHttpSession3(void);
	virtual void ReservedHttpSession4(void);

private:
	void *pReserved[8];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class HttpServer {
public:
	HttpServer(void);
	virtual ~HttpServer(void);

	//Before Start():
	void SetIdleTime(uint uMilliseconds) { this->uIdleTime = uMilliseconds; }	//That a connection can be silent. 15 seconds if it is not set.
	//Who can connect: HTTP_EVERYONE, which it is if it is not set, one address like "10.0.0.5", or a network like "10.0.0.0/24". False if it is
	//	something else.
	bool SetAllowed(const char *sAddress);

	bool Start(uint uPort, uint uMaxClients = HTTP_DEFAULT_CLIENTS);	//False if the port is taken, or there is no network.
	void Run(void);								//Accepts connections until Stop(), CTRL+C or an error.
	void Stop(void) { this->bStopping = true; }
	bool Stopping(void) const { return this->bStopping; }
	uint ClientCount(void);
	uint Port(void) const { return this->uPort; }

protected:
	friend class HttpSession;

	virtual HttpSession *NewSession(void) = 0;
	virtual void OnIdle(void) {}				//About twice a second or more often, on the thread of Run(). And when it ends, after the last session.
	virtual void OnRefused(uint uIp) {}			//There were too many, or it is not allowed to connect.

private:
	//Not copied: two objects would free the same sessions.
	HttpServer(const HttpServer &);
	HttpServer &operator=(const HttpServer &);

	void Reap(bool bWait);						//Frees the sessions that ended. With bWait, waits for all of them first.
	bool IsAllowed(uint uIp) const;

	TcpListener Listener;
	HttpSession **pSessions;					//uMaxClients of them, NULL where there is none.
	volatile uint uSessions;
	uint uMaxClients;
	uint uPort;
	uint uNextNumber;
	uint uIdleTime;
	uint uAllowedIp;							//Everyone with these bits in uAllowedMask.
	uint uAllowedMask;
	volatile bool bStopping;

protected:
	//Room for new virtual functions, see Documentation\Kernel\Compatibility.md.
	virtual void ReservedHttpServer1(void);
	virtual void ReservedHttpServer2(void);
	virtual void ReservedHttpServer3(void);
	virtual void ReservedHttpServer4(void);

private:
	void *pReserved[8];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
