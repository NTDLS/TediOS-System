////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _HTTP_HTTPCLIENT_H_
#define _HTTP_HTTPCLIENT_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    HttpClient: asks a web server for something, over http or https.

        HttpClient Client;
        TextBuffer Page;
        if(Client.Get("https://example.com/") && Client.ReadAll(&Page, 1024 * 1024))
        {
            printf("%u\n%s\n", Client.Status(), Page.Text());
        }
        else{
            printf("%s\n", Client.ErrorText());
        }

    Get() is true when the server answered, also with an error like 404: look at Status(). Then the body is read, with ReadAll(), or in pieces
        with Read() when it can be larger than the memory. It comes with a length, in chunks, or until the connection closes, and Read()
        takes care of that. One object can do one request after the other, each ends the one before.
    Something large is sent in pieces too: Begin(), Write() until all of it was sent, and ReadAnswer().
    One thread at a time can use an object.

    An application that uses it names these directories in its Build.bat: BuildApplication.bat "%~dp0" NAME Http Text Tls
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "HttpConnections.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define HTTP_FAILED			0xFFFFFFFFu			//From HttpClient::Read().
#define HTTP_NO_LENGTH		0xFFFFFFFFFFFFFFFFull
#define HTTP_ERROR_SIZE		384
#define HTTP_MAX_HEADERS	65536				//Of an answer, together.
#define HTTP_REDIRECTS		10					//The default of SetRedirects().

class HttpClient {
public:
	HttpClient(void);
	~HttpClient(void);

	//For all requests that come after:
	void SetAgent(const char *sAgent);						//Who asks, "TightOS" if it is not set.
	//Milliseconds: for connecting, and how long nothing may come while it waits for the answer. 15 and 30 seconds if it is not set.
	void SetTimeouts(uint uConnect, uint uAnswer);
	//How often it goes where the server sends it, 0 for never: then Status() is like 302, and GetHeader("Location") says where. bStaySecure: not
	//	from https to http.
	void SetRedirects(uint uMost, bool bStaySecure = false);
	void SetKeepAlive(bool bKeep);							//Leave the connection open for the next request of the process. It is off if it is not set.
	void SetCancel(const volatile bool *pCancel);			//Another thread can set *pCancel to end it. NULL for none.
	//Sent with each request. Authorization and Cookie are not sent on to another server. False if it has a line break in it.
	bool AddHeader(const char *sName, const char *sValue);
	void ClearHeaders(void);

	//Send a request, and read the start of the answer. False if there is none: ErrorText() says why.
	bool Get(const char *sUrl);
	bool Post(const char *sUrl, const char *sType, const void *pBody, uint uBytes);		//sType is like "application/json".
	bool Request(const char *sMethod, const char *sUrl, const char *sType = NULL, const void *pBody = NULL, uint uBytes = 0);
	//The same in pieces, for a large body. It never goes where the server sends it. Without a body, sType is NULL.
	bool Begin(const char *sMethod, const WEBADDRESS *pAddress, const char *sType, ui64 uBodySize);
	bool Write(const void *pIn, uint uBytes);
	bool ReadAnswer(void);

	//The answer:
	uint Status(void) const { return this->uStatus; }		//Like 200.
	const char *StatusLine(void) const;						//Like "HTTP/1.1 200 OK".
	bool GetHeader(const char *sName, char *sOut, uint uSize) const;	//False if it is not there. Cuts off what does not fit.
	ui64 Length(void) const { return this->uLength; }		//Of the body, HTTP_NO_LENGTH if the server did not say.
	const char *Url(void) const { return this->sUrl; }		//Where it was in the end.
	const char *Encryption(void) const { return this->sEncryption; }	//Like "TLSv1.3, TLS1-3-AES-256-GCM-SHA384", "" for http.
	//The body ended because the connection did. What came is right, but the server did not say that it was all.
	bool WasCutOff(void) const { return this->bCutOff; }

	uint Read(void *pOut, uint uMaxBytes);					//The bytes, 0 at the end, or HTTP_FAILED.
	bool ReadExact(void *pOut, uint uBytes);				//False also if it ends before that.
	bool ReadAll(TextBuffer *pOut, uint uMaxBytes);			//The rest of it, after what is in pOut. False also if it is larger.
	void Close(void);										//Before the end of the body, if the rest is not needed.

	const char *ErrorText(void) const { return this->sError; }	//Why the last function failed, a sentence. "" if none did.

private:
	//Not copied: two objects would use the same connection.
	HttpClient(const HttpClient &);
	HttpClient &operator=(const HttpClient &);

	bool Fail(const char *sFormat, ...);
	bool FailConnection(void);
	bool Cancelled(void) const;
	void Finish(bool bClean);
	bool SendHeaders(bool bAllowKept);
	uint Fill(uint uTimeout);
	bool ReadHeaders(bool *pNothing);
	bool ParseHeaders(void);
	uint ReadRaw(void *pOut, uint uMaxBytes);
	bool ReadLine(char *sOut, uint uSize, uint uTimeout);
	bool NextChunk(void);
	bool SkipBody(void);
	bool NextAddress(bool bStaySecure);

	//The settings:
	char sAgent[128];
	uint uConnectTime;
	uint uAnswerTime;
	uint uMaxRedirects;
	bool bOnlySecure;
	bool bKeepAlive;
	const volatile bool *pCancel;
	TextBuffer Extra;				//The headers of AddHeader(), each with its "\r\n".

	//The request:
	WEBADDRESS Address;
	TextBuffer Out;					//Its headers.
	bool bHead;
	bool bOtherServer;				//It was sent on to another one.
	bool bHasBody;
	HTTPCONNECTION *pConnection;	//NULL before, and after the end of the body.

	//The answer:
	TextBuffer Headers;				//The first line and the headers.
	uint uStatus;
	ui64 uLength;
	char sUrl[URL_MAX];
	char sEncryption[96];
	bool bStaysOpen;				//The server leaves the connection open after it.
	bool bChunked;
	bool bFirstChunk;
	bool bEnd;						//There is no more of the body.
	bool bFailed;					//Nor will there be.
	bool bCutOff;
	ui64 uLeft;						//Of the body, or of this chunk.

	byte *pBuffer;					//What was received, and nobody has read yet.
	uint uFilled;
	uint uPosition;
	char sError[HTTP_ERROR_SIZE];

private:
	void *pReserved[8];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
