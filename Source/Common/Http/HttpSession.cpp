////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _HTTP_HTTPSESSION_CPP_
#define _HTTP_HTTPSESSION_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of HttpSession, see HttpServer.h: reads the requests of one connection, and sends the answers.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"
#include "../HttpText.h"

#include "HttpServer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_SKIPPED		(256 * 1024)	//Of a body that nobody read. With more, the connection is closed.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const char *HttpStatusText(uint uStatus)
{
	switch(uStatus)
	{
		case 100: return "Continue";
		case 200: return "OK";
		case 201: return "Created";
		case 202: return "Accepted";
		case 204: return "No Content";
		case 206: return "Partial Content";
		case 301: return "Moved Permanently";
		case 302: return "Found";
		case 303: return "See Other";
		case 304: return "Not Modified";
		case 307: return "Temporary Redirect";
		case 308: return "Permanent Redirect";
		case 400: return "Bad Request";
		case 401: return "Unauthorized";
		case 403: return "Forbidden";
		case 404: return "Not Found";
		case 405: return "Method Not Allowed";
		case 406: return "Not Acceptable";
		case 408: return "Request Timeout";
		case 409: return "Conflict";
		case 411: return "Length Required";
		case 413: return "Content Too Large";
		case 414: return "URI Too Long";
		case 415: return "Unsupported Media Type";
		case 429: return "Too Many Requests";
		case 431: return "Request Header Fields Too Large";
		case 500: return "Internal Server Error";
		case 501: return "Not Implemented";
		case 502: return "Bad Gateway";
		case 503: return "Service Unavailable";
		case 504: return "Gateway Timeout";
		case 505: return "HTTP Version Not Supported";
	}
	return (uStatus < 400) ? "OK" : "Error";
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

HttpSession::HttpSession(void)
{
	this->pServer = NULL;
	this->sPeer[0] = '\0';
	this->uNumber = 0;
	this->uThread = 0;
	this->uFinished = 0;
	this->uReceived = 0;
	this->uRequestSize = 0;
	this->uPosition = 0;
	this->sMethod[0] = '\0';
	this->sPath = "";
	this->sQuery = "";
	this->sHeaders = "";
	this->bOld = false;
	this->bHead = false;
	this->bKeepAlive = false;
	this->bExpects = false;
	this->bBodyChunked = false;
	this->bFirstChunk = true;
	this->bBodyEnd = true;
	this->uBodySize = 0;
	this->uBodyLeft = 0;
	this->uUsed = 0;
	this->uPiece = 0;
	this->bBegun = false;
	this->bAnswered = false;
	this->bNoContent = false;
	this->bChunked = false;
	this->uStatus = 0;
	this->uLeft = 0;
	this->uSent = 0;
	this->bBroken = false;
}

HttpSession::~HttpSession(void)
{
}

int HttpSession::ThreadProc(void *pArgument)
{
	HttpSession *pSession = (HttpSession *)pArgument;
	pSession->Run();
	pSession->OnClose();
	pSession->Connection.Close();
	AtomicSwap(&pSession->uFinished, 1); //Now the server may free it.
	return 0;
}

void HttpSession::Run(void)
{
	do
	{
		this->bAnswered = false;
		this->bBegun = false;
		this->bBodyEnd = true;
		uint uWrong = this->ReadRequest();
		if(this->bBroken)
		{
			return;
		}
		uWrong = uWrong ? uWrong : this->ParseRequest();
		if(uWrong)
		{
			this->bKeepAlive = false; //Nobody knows where the next request would start.
			this->SendError(uWrong);
			return;
		}
		if(!this->OnRequest() || this->bBroken)
		{
			return;
		}
		if(this->bBegun && !this->End())
		{
			return;
		}
		if(!this->bAnswered && !this->SendError(500))
		{
			return; //The application forgot it.
		}
		if(!this->SkipBody())
		{
			return;
		}
		this->NextRequest();
	}
	while(this->bKeepAlive && !this->pServer->Stopping());
}

bool HttpSession::Fail(void)
{
	this->bBroken = true;
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The request.

//Reads until the empty line after the headers. All of it has to come in the idle time, also from a client that sends it a byte at a time.
//	Returns the status if it is too long, or 0.
uint HttpSession::ReadRequest(void)
{
	const uint uStart = GetTickCount();
	const uint uLimit = this->pServer->uIdleTime;
	uint uChecked = 0;
	this->sMethod[0] = '\0';
	this->sPath = "";
	this->sQuery = "";
	this->sHeaders = "";
	this->bHead = false;
	for(;;)
	{
		for(; uChecked + 4 <= this->uReceived; uChecked++)
		{
			if(strncmp(this->InBuffer + uChecked, "\r\n\r\n", 4) == 0)
			{
				if(uChecked + 4 > HTTP_REQUEST_SIZE)
				{
					return 431;
				}
				this->uRequestSize = uChecked + 4;
				this->uPosition = this->uRequestSize;
				this->InBuffer[uChecked + 2] = '\0'; //The headers are one text now, up to the end of the last one.
				return 0;
			}
		}
		if(this->uReceived >= HTTP_REQUEST_SIZE)
		{
			return 431;
		}
		const uint uPassed = GetTickCount() - uStart;
		if(uPassed >= uLimit || this->pServer->Stopping())
		{
			this->Fail();
			return 0;
		}
		const uint uGot = this->Connection.Receive(this->InBuffer + this->uReceived, HTTP_REQUEST_SIZE - this->uReceived, uLimit - uPassed);
		if(uGot == 0 || uGot == NET_TIMEOUT || uGot == NET_ERROR)
		{
			this->Fail();
			return 0;
		}
		this->uReceived += uGot;
	}
}

//Takes the next word of the first line and ends it with a null. NULL if there is none.
static char *NextWord(char **ppText)
{
	char *sWord = *ppText;
	char *pEnd = sWord;
	while(*pEnd && *pEnd != ' ')
	{
		pEnd++;
	}
	*ppText = *pEnd ? pEnd + 1 : pEnd;
	*pEnd = '\0';
	return *sWord ? sWord : NULL;
}

//Returns the status if it is wrong, or 0.
uint HttpSession::ParseRequest(void)
{
	//The first line: "GET /folder/file.html?query HTTP/1.1".
	char *pEnd = this->InBuffer;
	while(*pEnd && *pEnd != '\r')
	{
		if((uchar)*pEnd < ' ' || (uchar)*pEnd > '~')
		{
			return 400;
		}
		pEnd++;
	}
	if(!*pEnd)
	{
		return 400; //A null in the line.
	}
	*pEnd = '\0';
	char *pLine = this->InBuffer;
	const char *sWord = NextWord(&pLine);
	char *sUrl = NextWord(&pLine);
	const char *sVersion = NextWord(&pLine);
	if(!sWord || !sUrl || !sVersion || *pLine || strlen(sWord) >= sizeof(this->sMethod))
	{
		return 400;
	}
	strcpy(this->sMethod, sWord);
	this->bHead = strcmp(sWord, "HEAD") == 0;
	if(strncmp(sVersion, "HTTP/1.", 7) != 0)
	{
		return 505;
	}
	this->bOld = strcmp(sVersion, "HTTP/1.0") == 0;

	//Also allowed: "http://name/folder/file.html".
	if(strnicmp(sUrl, "http://", 7) == 0)
	{
		sUrl += 7;
		while(*sUrl && *sUrl != '/')
		{
			sUrl++;
		}
	}
	if(*sUrl != '/')
	{
		return 400;
	}
	const int iQuery = IndexOf(sUrl, '?');
	if(iQuery >= 0)
	{
		sUrl[iQuery] = '\0';
		this->sQuery = sUrl + iQuery + 1;
	}
	this->sPath = sUrl;

	this->sHeaders = pEnd + 1;
	char sValue[64];
	if(!this->bOld && !this->GetHeader("Host", sValue, sizeof(sValue)))
	{
		return 400;
	}
	this->bKeepAlive = !this->bOld;
	if(this->GetHeader("Connection", sValue, sizeof(sValue)))
	{
		this->bKeepAlive = this->bOld ? (InStrI("keep-alive", sValue) >= 0) : (InStrI("close", sValue) < 0);
	}
	//When it gets busy, a connection that waits for its client is in the way of others.
	if(this->pServer->uSessions > this->pServer->uMaxClients * 3 / 4)
	{
		this->bKeepAlive = false;
	}
	return this->ParseBody();
}

//How the body comes. Returns the status if that is wrong, or 0.
uint HttpSession::ParseBody(void)
{
	char sValue[64];
	this->uBodySize = 0;
	this->bBodyChunked = false;
	const bool bLength = this->GetHeader("Content-Length", sValue, sizeof(sValue));
	if(bLength)
	{
		if(!sValue[0] || strlen(sValue) > 18)
		{
			return sValue[0] ? 413 : 400;
		}
		for(const char *p = sValue; *p; p++)
		{
			if(!isdigit(*p))
			{
				return 400;
			}
			this->uBodySize = this->uBodySize * 10 + (uint)(*p - '0');
		}
	}
	if(this->GetHeader("Transfer-Encoding", sValue, sizeof(sValue)))
	{
		if(strcmpi(sValue, "chunked") != 0)
		{
			return 501;
		}
		if(bLength)
		{
			return 400; //Two answers to where the next request starts.
		}
		this->bBodyChunked = true;
	}
	this->bFirstChunk = true;
	this->bBodyEnd = !this->HasBody();
	this->uBodyLeft = this->uBodySize;
	this->bExpects = !this->bBodyEnd && this->GetHeader("Expect", sValue, sizeof(sValue)) && strcmpi(sValue, "100-continue") == 0;
	return 0;
}

//After the answer: takes what is left of the body, also when the connection closes then. A client that is still sending it when that happens
//	gets an error, and never sees the answer.
bool HttpSession::SkipBody(void)
{
	if(this->bExpects && !this->bBodyEnd)
	{
		return false; //Nobody asked for the body, and it may come or not.
	}
	char Part[2048];
	for(uint uSkipped = 0; !this->bBodyEnd; )
	{
		const uint uBytes = this->Read(Part, sizeof(Part));
		uSkipped += uBytes;
		if(uBytes == HTTP_BODY_FAILED || uSkipped > MAX_SKIPPED)
		{
			return false;
		}
	}
	return true;
}

//Moves what has come of the next request to the start.
void HttpSession::NextRequest(void)
{
	this->uReceived -= this->uPosition;
	memmove(this->InBuffer, this->InBuffer + this->uPosition, this->uReceived);
}

bool HttpSession::GetHeader(const char *sName, char *sOut, uint uSize) const
{
	sOut[0] = '\0';
	return HttpFindHeader(this->sHeaders, sName, sOut, uSize);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The body of the request.

//Receives more of it, when all that has come was read.
bool HttpSession::FillBody(void)
{
	this->uPosition = this->uRequestSize;
	this->uReceived = this->uRequestSize;
	const uint uGot = this->Connection.Receive(this->InBuffer + this->uReceived, sizeof(this->InBuffer) - this->uReceived, this->pServer->uIdleTime);
	if(uGot == 0 || uGot == NET_TIMEOUT || uGot == NET_ERROR)
	{
		return this->Fail();
	}
	this->uReceived += uGot;
	return true;
}

uint HttpSession::ReadRaw(void *pOut, uint uMaxBytes)
{
	if(this->uPosition == this->uReceived)
	{
		if(uMaxBytes >= HTTP_BODY_BUFFER)
		{
			//Without a copy.
			const uint uGot = this->Connection.Receive(pOut, uMaxBytes, this->pServer->uIdleTime);
			if(uGot == 0 || uGot == NET_TIMEOUT || uGot == NET_ERROR)
			{
				this->Fail();
				return HTTP_BODY_FAILED;
			}
			return uGot;
		}
		if(!this->FillBody())
		{
			return HTTP_BODY_FAILED;
		}
	}
	uint uBytes = this->uReceived - this->uPosition;
	uBytes = (uBytes < uMaxBytes) ? uBytes : uMaxBytes;
	memcpy(pOut, this->InBuffer + this->uPosition, uBytes);
	this->uPosition += uBytes;
	return uBytes;
}

//A line without its end. What does not fit is left out.
bool HttpSession::ReadBodyLine(char *sOut, uint uSize)
{
	uint uCount = 0;
	while(true)
	{
		if(this->uPosition == this->uReceived && !this->FillBody())
		{
			return false;
		}
		const char c = this->InBuffer[this->uPosition++];
		if(c == '\n')
		{
			break;
		}
		if(uCount + 1 < uSize)
		{
			sOut[uCount++] = c;
		}
	}
	uCount -= (uCount && sOut[uCount - 1] == '\r') ? 1 : 0;
	sOut[uCount] = '\0';
	return true;
}

uint HttpSession::Read(void *pOut, uint uMaxBytes)
{
	if(this->bBroken)
	{
		return HTTP_BODY_FAILED;
	}
	if(this->bBodyEnd || !uMaxBytes)
	{
		return 0;
	}
	if(this->bExpects)
	{
		this->bExpects = false;
		if(!this->bBegun && !this->bAnswered && !this->Connection.SendText("HTTP/1.1 100 Continue\r\n\r\n"))
		{
			this->Fail();
			return HTTP_BODY_FAILED;
		}
	}
	if(this->bBodyChunked && !this->uBodyLeft)
	{
		//The size in hexadecimal. There is an empty line after each chunk, and there can be headers after the last one.
		char sLine[64];
		if((!this->bFirstChunk && !this->ReadBodyLine(sLine, sizeof(sLine))) || !this->ReadBodyLine(sLine, sizeof(sLine)))
		{
			return HTTP_BODY_FAILED;
		}
		this->bFirstChunk = false;
		if(HexValue(sLine[0]) < 0)
		{
			this->Fail();
			return HTTP_BODY_FAILED;
		}
		for(const char *sDigit = sLine; HexValue(*sDigit) >= 0 && this->uBodyLeft < ((ui64)1 << 56); sDigit++)
		{
			this->uBodyLeft = this->uBodyLeft * 16 + (uint)HexValue(*sDigit);
		}
		if(!this->uBodyLeft)
		{
			do
			{
				if(!this->ReadBodyLine(sLine, sizeof(sLine)))
				{
					return HTTP_BODY_FAILED;
				}
			}
			while(sLine[0]);
			this->bBodyEnd = true;
			return 0;
		}
	}
	const uint uBytes = this->ReadRaw(pOut, (this->uBodyLeft < uMaxBytes) ? (uint)this->uBodyLeft : uMaxBytes);
	if(uBytes != HTTP_BODY_FAILED)
	{
		this->uBodyLeft -= uBytes;
		this->bBodyEnd = !this->bBodyChunked && !this->uBodyLeft;
	}
	return uBytes;
}

char *HttpSession::ReadAll(uint uMaxBytes, uint *pLength, uint *pStatus)
{
	*pLength = 0;
	*pStatus = 413;
	if(!this->bBodyChunked && this->uBodySize > uMaxBytes)
	{
		return NULL;
	}
	uint uSize = this->bBodyChunked ? HTTP_BODY_BUFFER : (uint)this->uBodySize;
	char *pBody = (char *)malloc((size_t)uSize + 1);
	uint uLength = 0;
	while(pBody)
	{
		if(uLength == uSize && !this->bBodyEnd)
		{
			uSize *= 2;
			char *pLarger = (char *)realloc(pBody, (size_t)uSize + 1);
			if(!pLarger)
			{
				break;
			}
			pBody = pLarger;
		}
		const uint uBytes = this->Read(pBody + uLength, uSize - uLength);
		if(uBytes == HTTP_BODY_FAILED)
		{
			*pStatus = 400;
			free(pBody);
			return NULL;
		}
		if(!uBytes)
		{
			pBody[uLength] = '\0';
			*pLength = uLength;
			*pStatus = 0;
			return pBody;
		}
		uLength += uBytes;
		if(uLength > uMaxBytes)
		{
			free(pBody);
			return NULL;
		}
	}
	free(pBody);
	*pStatus = 503;
	return NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The answer.

bool HttpSession::Send(uint uNewStatus, const char *sType, const void *pContent, uint uBytes, const char *sMore)
{
	return this->Begin(uNewStatus, sType, uBytes, sMore) && this->Write(pContent, uBytes) && this->End();
}

bool HttpSession::SendText(uint uNewStatus, const char *sType, const char *sText, const char *sMore)
{
	return this->Send(uNewStatus, sType, sText, strlen(sText), sMore);
}

bool HttpSession::SendError(uint uNewStatus, const char *sMore)
{
	char sText[64];
	snprintf(sText, sizeof(sText), "%u %s\n", uNewStatus, HttpStatusText(uNewStatus));
	return this->SendText(uNewStatus, "text/plain; charset=utf-8", sText, sMore);
}

bool HttpSession::SendFile(uint uNewStatus, const char *sType, File *pFile, ui64 uBytes, const char *sMore)
{
	if(!this->Begin(uNewStatus, sType, uBytes, sMore))
	{
		return false;
	}
	ui64 uRest = this->bNoContent ? 0 : uBytes;
	while(uRest)
	{
		const uint uFree = this->uPiece + HTTP_DATA_BUFFER - this->uUsed;
		const uint uPart = (uRest > uFree) ? uFree : (uint)uRest;
		if(pFile->Read(this->OutBuffer + this->uUsed, uPart) != uPart)
		{
			return this->Fail(); //The client was told another size: closing the connection tells it that this is not all.
		}
		this->uUsed += uPart;
		this->uLeft -= uPart;
		this->uSent += uPart;
		uRest -= uPart;
		if(!uRest)
		{
			pFile->Close(); //Not held while the last part is sent.
		}
		if(!this->SendBuffer(false))
		{
			return false;
		}
	}
	pFile->Close();
	return this->End();
}

bool HttpSession::Begin(uint uNewStatus, const char *sType, ui64 uLength, const char *sMore)
{
	if(this->bBroken || this->bAnswered || this->bBegun)
	{
		return this->Fail(); //Two answers for one request: the client would take the second one for that of the next.
	}
	const bool bEmpty = uNewStatus == 204 || uNewStatus == 304; //These never have content.
	this->uStatus = uNewStatus;
	this->bNoContent = this->bHead || bEmpty;
	this->bChunked = uLength == HTTP_CHUNKED && !this->bOld;
	this->uLeft = bEmpty ? 0 : uLength;
	this->uSent = 0;
	if(uLength == HTTP_CHUNKED && this->bOld)
	{
		this->bKeepAlive = false; //HTTP/1.0 has no chunks: the end of the connection is the end of it.
	}
	char sLength[64] = "";
	if(this->bChunked && !bEmpty)
	{
		strcpy(sLength, "Transfer-Encoding: chunked\r\n");
	}
	else if(uLength != HTTP_CHUNKED && !bEmpty)
	{
		snprintf(sLength, sizeof(sLength), "Content-Length: %llu\r\n", uLength);
	}
	const bool bType = sType && !bEmpty;
	const uint uHeader = snprintf((char *)this->OutBuffer, HTTP_HEADER_BUFFER, "HTTP/1.1 %u %s\r\nServer: TightOS\r\n%s%s%s%s%sConnection: %s\r\n\r\n",
		uNewStatus, HttpStatusText(uNewStatus), bType ? "Content-Type: " : "", bType ? sType : "", bType ? "\r\n" : "", sLength,
		sMore ? sMore : "", this->bKeepAlive ? "keep-alive" : "close");
	if(uHeader >= HTTP_HEADER_BUFFER)
	{
		return this->Fail();
	}
	this->uUsed = uHeader;
	this->bBegun = true;
	this->bChunked = this->bChunked && !this->bNoContent;
	this->StartPiece();
	return true;
}

//The next part of the content goes behind what is in the buffer.
void HttpSession::StartPiece(void)
{
	this->uPiece = this->uUsed;
	if(this->bChunked)
	{
		this->uPiece += HTTP_CHUNK_START; //SendBuffer() puts the size there.
		this->uUsed = this->uPiece;
	}
}

//Sends what is in the buffer. bLast: that was all of the answer.
bool HttpSession::SendBuffer(bool bLast)
{
	if(this->bChunked)
	{
		const uint uBytes = this->uUsed - this->uPiece;
		if(uBytes)
		{
			char sSize[HTTP_CHUNK_START + 1];
			snprintf(sSize, sizeof(sSize), "%08x\r\n", uBytes);
			memcpy(this->OutBuffer + this->uPiece - HTTP_CHUNK_START, sSize, HTTP_CHUNK_START);
			memcpy(this->OutBuffer + this->uUsed, "\r\n", 2);
			this->uUsed += 2;
		}
		else{
			this->uUsed -= HTTP_CHUNK_START; //A chunk without bytes would be the last one.
		}
		if(bLast)
		{
			memcpy(this->OutBuffer + this->uUsed, "0\r\n\r\n", 5);
			this->uUsed += 5;
		}
	}
	const uint uBytes = this->uUsed;
	this->uUsed = 0;
	if(uBytes && this->Connection.Send(this->OutBuffer, uBytes) != uBytes)
	{
		return this->Fail();
	}
	this->StartPiece();
	return true;
}

bool HttpSession::Write(const void *pContent, uint uBytes)
{
	if(!this->bBegun || this->bBroken || uBytes > this->uLeft)
	{
		return (this->bBegun && this->bNoContent && !this->bBroken) || this->Fail();
	}
	if(this->uLeft != HTTP_CHUNKED)
	{
		this->uLeft -= uBytes;
	}
	if(this->bNoContent)
	{
		return true;
	}
	this->uSent += uBytes;
	const byte *pFrom = (const byte *)pContent;
	while(uBytes)
	{
		const uint uFree = this->uPiece + HTTP_DATA_BUFFER - this->uUsed;
		const uint uPart = (uBytes > uFree) ? uFree : uBytes;
		memcpy(this->OutBuffer + this->uUsed, pFrom, uPart);
		this->uUsed += uPart;
		pFrom += uPart;
		uBytes -= uPart;
		if(uPart == uFree && !this->SendBuffer(false))
		{
			return false;
		}
	}
	return true;
}

bool HttpSession::Flush(void)
{
	return (this->bBegun && !this->bBroken) ? this->SendBuffer(false) : this->Fail();
}

bool HttpSession::End(void)
{
	if(!this->bBegun || this->bBroken)
	{
		return this->Fail();
	}
	const bool bShort = !this->bNoContent && this->uLeft && this->uLeft != HTTP_CHUNKED;
	const bool bSent = this->SendBuffer(true);
	this->bBegun = false;
	this->bAnswered = true;
	this->OnAnswered(this->uStatus, this->uSent);
	return (bSent && !bShort) || this->Fail();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
