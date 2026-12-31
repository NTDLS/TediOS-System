////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _HTTP_HTTPCLIENT_CPP_
#define _HTTP_HTTPCLIENT_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of HttpClient.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"
#include "../HttpText.h"

#include "HttpClient.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CONNECT_TIME		15000
#define ANSWER_TIME			30000
#define CANCEL_STEP			250		//How often it looks whether it was cancelled.
#define CLOSING_TIME		250		//For the empty line after the last chunk. The body is complete without it.
#define BUFFER_SIZE			32768
#define MAX_SKIPPED			16384	//What is read of a body that nobody wants, to use the connection again.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

HttpClient::HttpClient(void)
{
	CopyText(this->sAgent, sizeof(this->sAgent), "TightOS");
	this->uConnectTime = CONNECT_TIME;
	this->uAnswerTime = ANSWER_TIME;
	this->uMaxRedirects = HTTP_REDIRECTS;
	this->bOnlySecure = false;
	this->bKeepAlive = false;
	this->pCancel = NULL;
	memset(&this->Address, 0, sizeof(this->Address));
	this->bHead = false;
	this->bOtherServer = false;
	this->bHasBody = false;
	this->pConnection = NULL;
	this->uStatus = 0;
	this->uLength = HTTP_NO_LENGTH;
	this->sUrl[0] = '\0';
	this->sEncryption[0] = '\0';
	this->bStaysOpen = false;
	this->bChunked = false;
	this->bFirstChunk = true;
	this->bEnd = true;
	this->bFailed = false;
	this->bCutOff = false;
	this->uLeft = 0;
	this->pBuffer = (byte *)malloc(BUFFER_SIZE);
	this->uFilled = 0;
	this->uPosition = 0;
	this->sError[0] = '\0';
}

HttpClient::~HttpClient(void)
{
	this->Close();
	free(this->pBuffer);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The settings.

void HttpClient::SetAgent(const char *sNew)
{
	CopyText(this->sAgent, sizeof(this->sAgent), sNew);
}

void HttpClient::SetTimeouts(uint uConnect, uint uAnswer)
{
	this->uConnectTime = uConnect;
	this->uAnswerTime = uAnswer;
}

void HttpClient::SetRedirects(uint uMost, bool bStaySecure)
{
	this->uMaxRedirects = uMost;
	this->bOnlySecure = bStaySecure;
}

void HttpClient::SetKeepAlive(bool bKeep)
{
	this->bKeepAlive = bKeep;
}

void HttpClient::SetCancel(const volatile bool *pNew)
{
	this->pCancel = pNew;
}

bool HttpClient::AddHeader(const char *sName, const char *sValue)
{
	//A line break would make another header out of it, or another request.
	if(!*sName || IndexOf(sName, '\n') >= 0 || IndexOf(sName, '\r') >= 0 || IndexOf(sValue, '\n') >= 0 || IndexOf(sValue, '\r') >= 0)
	{
		return false;
	}
	this->Extra.Add(sName);
	this->Extra.Add(": ");
	this->Extra.Add(sValue);
	this->Extra.Add("\r\n");
	return true;
}

void HttpClient::ClearHeaders(void)
{
	this->Extra.Clear();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Always false. Ends the request.
bool HttpClient::Fail(const char *sFormat, ...)
{
	va_list args;
	va_start(args, sFormat);
	vsnprintf(this->sError, sizeof(this->sError), sFormat, args);
	va_end(args);
	this->bFailed = true;
	this->Finish(false);
	return false;
}

bool HttpClient::Cancelled(void) const
{
	return (this->pCancel && *this->pCancel) || Keyboard::KillCommand();
}

//The connection ended or gave an error in the middle.
bool HttpClient::FailConnection(void)
{
	if(this->Cancelled())
	{
		return this->Fail("Stopped.");
	}
	const TlsConnection *pSecure = this->pConnection ? this->pConnection->pSecure : NULL;
	if(pSecure && !pSecure->WasCutOff() && pSecure->ErrorText()[0])
	{
		char sWhy[TLS_ERROR_SIZE];	//Fail() closes the connection that has it. Like data that was changed on its way.
		CopyText(sWhy, sizeof(sWhy), pSecure->ErrorText());
		return this->Fail("%s", sWhy);
	}
	return this->Fail("The connection was lost before all of it was there.");
}

//Lets go of the connection. bClean: the whole answer was read.
void HttpClient::Finish(bool bClean)
{
	this->bEnd = true;
	if(!this->pConnection)
	{
		return;
	}
	//More than the answer is not an answer to anything.
	if(bClean && this->bKeepAlive && this->bStaysOpen && this->uPosition == this->uFilled)
	{
		HttpConnections::Keep(this->pConnection);
	}
	else{
		HttpConnections::Close(this->pConnection);
	}
	this->pConnection = NULL;
}

void HttpClient::Close(void)
{
	this->Finish(false);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The request.

bool HttpClient::Get(const char *sAddress)
{
	return this->Request("GET", sAddress);
}

bool HttpClient::Post(const char *sAddress, const char *sType, const void *pBody, uint uBytes)
{
	return this->Request("POST", sAddress, sType, pBody, uBytes);
}

bool HttpClient::Request(const char *sMethod, const char *sAddress, const char *sType, const void *pBody, uint uBytes)
{
	WEBADDRESS To;
	this->Close();
	this->bOtherServer = false;
	CopyText(this->sUrl, sizeof(this->sUrl), sAddress);
	for(uint uRedirects = 0; ; uRedirects++)
	{
		if(!Url::IsWeb(this->sUrl))
		{
			return this->Fail("Only addresses that start with http:// or https:// can be used.");
		}
		if(!Url::Parse(this->sUrl, &To))
		{
			return this->Fail("This address is not valid.");
		}
		//Begin() shortens the address to what the server gets, but the part after the # is still of interest.
		char sWhole[URL_MAX];
		strcpy(sWhole, this->sUrl);
		const bool bSent = this->Begin(sMethod, &To, sType, uBytes) && this->Write(pBody, uBytes) && this->ReadAnswer();
		strcpy(this->sUrl, sWhole);
		if(!bSent)
		{
			return false;
		}
		char sTo[8];
		const bool bRedirect = this->uStatus == 301 || this->uStatus == 302 || this->uStatus == 303 || this->uStatus == 307 || this->uStatus == 308;
		if(!bRedirect || !this->uMaxRedirects || !this->GetHeader("Location", sTo, sizeof(sTo)) || !sTo[0])
		{
			return true;
		}
		if(uRedirects == this->uMaxRedirects)
		{
			return this->Fail("The server keeps sending it on to other addresses.");
		}
		if(!this->NextAddress(this->bOnlySecure))
		{
			return false;
		}
		if(this->uStatus != 307 && this->uStatus != 308 && !this->bHead)
		{
			//What was sent has been taken, this is the page that follows.
			sMethod = "GET";
			sType = NULL;
			pBody = NULL;
			uBytes = 0;
		}
	}
}

//Puts where the server sends it on to in sUrl.
bool HttpClient::NextAddress(bool bStaySecure)
{
	char sTo[URL_MAX];
	char sNext[URL_MAX];
	WEBADDRESS Next;
	this->GetHeader("Location", sTo, sizeof(sTo));
	if(!this->SkipBody())
	{
		this->Close();
	}
	if(!Url::Resolve(this->sUrl, sTo, sNext) || !Url::Parse(sNext, &Next))
	{
		return this->Fail("The server sent it on to an address that is not valid.");
	}
	if(bStaySecure && this->Address.bSecure && !Next.bSecure)
	{
		return this->Fail("The server sent it on to an address without encryption.");
	}
	this->bOtherServer = this->bOtherServer || !Url::SameServer(&this->Address, &Next);
	strcpy(this->sUrl, sNext);
	return true;
}

bool HttpClient::Begin(const char *sMethod, const WEBADDRESS *pAddress, const char *sType, ui64 uBodySize)
{
	this->Close();
	this->sError[0] = '\0';
	this->bFailed = false;
	this->bCutOff = false;
	this->uStatus = 0;
	this->uLength = HTTP_NO_LENGTH;
	this->Headers.Clear();
	this->Address = *pAddress;
	this->bHead = strcmp(sMethod, "HEAD") == 0;
	this->bHasBody = uBodySize > 0;
	Url::Format(pAddress, this->sUrl, sizeof(this->sUrl));
	if(!this->pBuffer)
	{
		return this->Fail("There is not enough memory for it.");
	}

	this->Out.Clear();
	this->Out.Add(sMethod);
	this->Out.Add(' ');
	this->Out.Add(pAddress->sPath);
	this->Out.Add(" HTTP/1.1\r\nHost: ");
	this->Out.Add(pAddress->sHost);
	if(pAddress->uPort != (pAddress->bSecure ? 443u : 80u))
	{
		this->Out.Add(':');
		this->Out.AddNumber(pAddress->uPort);
	}
	this->Out.Add("\r\nUser-Agent: ");
	this->Out.Add(this->sAgent);
	this->Out.Add("\r\nAccept-Encoding: identity\r\n");
	if(!this->bKeepAlive)
	{
		this->Out.Add("Connection: close\r\n");
	}
	char sText[64];
	if(strnicmp(this->Extra.Text(), "Accept:", 7) != 0 && InStrI("\nAccept:", this->Extra.Text()) < 0)
	{
		this->Out.Add("Accept: */*\r\n");
	}
	for(const char *sLine = this->Extra.Text(); *sLine; )
	{
		const uint uLine = InStr("\r\n", sLine) + 2;
		if(!this->bOtherServer || (strnicmp(sLine, "Authorization:", 14) != 0 && strnicmp(sLine, "Cookie:", 7) != 0))
		{
			this->Out.Add(sLine, uLine);
		}
		sLine += uLine;
	}
	if(sType)
	{
		this->Out.Add("Content-Type: ");
		this->Out.Add(sType);
		this->Out.Add("\r\n");
	}
	if(uBodySize || (strcmp(sMethod, "GET") != 0 && !this->bHead))
	{
		snprintf(sText, sizeof(sText), "Content-Length: %llu\r\n", uBodySize);
		this->Out.Add(sText);
	}
	this->Out.Add("\r\n");

	//What changes something always gets a new connection: if a kept one ends, nobody knows whether the server took the request, and it must
	//	not get it twice.
	return this->SendHeaders(this->bKeepAlive && !this->bHasBody && (this->bHead || strcmp(sMethod, "GET") == 0));
}

//Over a connection that is still open, or a new one.
bool HttpClient::SendHeaders(bool bAllowKept)
{
	while(!this->Cancelled())
	{
		this->uFilled = 0;
		this->uPosition = 0;
		this->bStaysOpen = false;
		this->pConnection = bAllowKept ? HttpConnections::TakeKept(&this->Address) : NULL;
		if(!this->pConnection)
		{
			char sWhy[HTTP_ERROR_SIZE];
			this->pConnection = HttpConnections::Open(&this->Address, this->uConnectTime, sWhy, sizeof(sWhy));
			if(!this->pConnection)
			{
				return this->Fail("%s", this->Cancelled() ? "Stopped." : sWhy);
			}
		}
		const TlsConnection *pSecure = this->pConnection->pSecure;
		this->sEncryption[0] = '\0';
		if(pSecure)
		{
			snprintf(this->sEncryption, sizeof(this->sEncryption), "%s, %s", pSecure->Version(), pSecure->Cipher());
		}
		if(this->pConnection->pStream->Send(this->Out.Text(), this->Out.Length()) == this->Out.Length())
		{
			this->bEnd = false;
			return true;
		}
		if(!this->pConnection->bUsedBefore)
		{
			return this->Fail("The request could not be sent.");
		}
		HttpConnections::Close(this->pConnection); //The server closed it just now: again with another one.
		this->pConnection = NULL;
	}
	return this->Fail("Stopped.");
}

bool HttpClient::Write(const void *pIn, uint uBytes)
{
	if(!uBytes)
	{
		return true;
	}
	if(!this->pConnection)
	{
		return false;
	}
	return this->pConnection->pStream->Send(pIn, uBytes) == uBytes || this->Fail("%s", this->Cancelled() ? "Stopped." : "The request could not be sent.");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The answer.

//Receives into the empty buffer: the bytes, 0 at the end, NET_TIMEOUT or NET_ERROR.
uint HttpClient::Fill(uint uTimeout)
{
	this->uPosition = 0;
	this->uFilled = 0;
	uint uWaited = 0;
	while(true)
	{
		if(this->Cancelled())
		{
			return NET_ERROR;
		}
		uint uStep = uTimeout - uWaited;
		uStep = (this->pCancel && uStep > CANCEL_STEP) ? CANCEL_STEP : uStep;
		const uint uBytes = this->pConnection->pStream->Receive(this->pBuffer, BUFFER_SIZE, uStep);
		if(uBytes == NET_TIMEOUT)
		{
			uWaited += uStep;
			if(uWaited >= uTimeout)
			{
				return NET_TIMEOUT;
			}
			continue;
		}
		if(uBytes == NET_ERROR)
		{
			//Some servers end an encrypted connection without saying that this was all. That is only a problem if more should come.
			if(this->pConnection->pSecure && this->pConnection->pSecure->WasCutOff())
			{
				this->bCutOff = true;
				return 0;
			}
			return NET_ERROR;
		}
		this->uFilled = uBytes;
		return uBytes;
	}
}

bool HttpClient::ReadAnswer(void)
{
	if(!this->pConnection)
	{
		return this->sError[0] ? false : this->Fail("Nothing was asked.");
	}
	do
	{
		bool bNothing;
		while(!this->ReadHeaders(&bNothing))
		{
			if(!bNothing || !this->pConnection->bUsedBefore || this->bHasBody || this->Cancelled())
			{
				return this->bFailed ? false : this->FailConnection();
			}
			HttpConnections::Close(this->pConnection); //The server closed it just now: again with another one.
			this->pConnection = NULL;
			if(!this->SendHeaders(true))
			{
				return false;
			}
		}
		if(!this->ParseHeaders())
		{
			return false;
		}
	}
	while(this->uStatus / 100 == 1); //Only "go on": the real answer comes after it.
	return true;
}

//Reads until the empty line after the headers. False without an error: the connection ended. *pNothing: before anything came.
bool HttpClient::ReadHeaders(bool *pNothing)
{
	*pNothing = false;
	this->Headers.Clear();
	uint uLine = 0;		//The characters of this line so far.
	bool bFirst = true;
	while(true)
	{
		if(this->uPosition == this->uFilled)
		{
			const uint uResult = this->Fill(this->uAnswerTime);
			if(uResult == NET_TIMEOUT)
			{
				return this->Fail("The server does not answer.");
			}
			if(!uResult || uResult == NET_ERROR)
			{
				*pNothing = !this->Headers.Length();
				return false;
			}
		}
		const char c = (char)this->pBuffer[this->uPosition++];
		if(c == '\r')
		{
			continue;
		}
		if(c == '\n' && bFirst)
		{
			this->Headers.Add('\0');	//For StatusLine(). HttpFindHeader() starts at the "\n" after it.
			bFirst = false;
		}
		this->Headers.Add(c);
		if(c == '\n' && !uLine)
		{
			return true;
		}
		uLine = (c == '\n') ? 0 : uLine + 1;
		if(this->Headers.Length() == 5 && strncmp(this->Headers.Text(), "HTTP/", 5) != 0)
		{
			return this->Fail("%s does not answer like a web server.", this->Address.sHost);
		}
		if(this->Headers.Length() > HTTP_MAX_HEADERS)
		{
			return this->Fail("The answer of the server has too many headers.");
		}
	}
}

//How the body comes, and whether there is one.
bool HttpClient::ParseHeaders(void)
{
	char sValue[128];
	const char *sText = this->Headers.Text();
	const int iSpace = IndexOf(sText, ' ');
	if(strncmp(sText, "HTTP/1.", 7) != 0 || iSpace < 0 || !isdigit(sText[iSpace + 1]))
	{
		return this->Fail("%s does not answer like a web server.", this->Address.sHost);
	}
	this->uStatus = atoi(sText + iSpace + 1);

	this->bStaysOpen = strncmp(sText, "HTTP/1.0", 8) != 0;
	if(this->GetHeader("Connection", sValue, sizeof(sValue)))
	{
		this->bStaysOpen = InStrI("close", sValue) < 0 && (this->bStaysOpen || InStrI("keep-alive", sValue) >= 0);
	}
	this->bChunked = this->GetHeader("Transfer-Encoding", sValue, sizeof(sValue)) && InStrI("chunked", sValue) >= 0;
	this->bFirstChunk = true;
	this->bEnd = false;
	this->uLeft = 0;
	this->uLength = HTTP_NO_LENGTH;
	if(!this->bChunked && this->GetHeader("Content-Length", sValue, sizeof(sValue)) && isdigit(sValue[0]))
	{
		this->uLength = 0;
		for(const char *sDigit = sValue; isdigit(*sDigit) && this->uLength < ((ui64)1 << 56); sDigit++)
		{
			this->uLength = this->uLength * 10 + (uint)(*sDigit - '0');
		}
	}
	if(this->uStatus / 100 == 1)
	{
		return true;
	}
	if(this->GetHeader("Content-Encoding", sValue, sizeof(sValue)) && sValue[0] && strcmpi(sValue, "identity") != 0)
	{
		return this->Fail("The server sent it compressed, which was not asked for.");
	}
	if(this->bHead || this->uStatus == 204 || this->uStatus == 304)
	{
		this->bChunked = false;		//These never have a body, whatever the headers say.
		this->Finish(true);
		return true;
	}
	if(this->uLength != HTTP_NO_LENGTH)
	{
		this->uLeft = this->uLength;
		if(!this->uLeft)
		{
			this->Finish(true);
		}
	}
	return true;
}

const char *HttpClient::StatusLine(void) const
{
	return this->uStatus ? this->Headers.Text() : "";
}

bool HttpClient::GetHeader(const char *sName, char *sOut, uint uSize) const
{
	//The first line ends with a null, so this can not start at the beginning.
	const char *pText = this->Headers.Text();
	const uint uTotal = this->Headers.Length();
	uint uLine = 0;
	while(uLine < uTotal && pText[uLine] != '\n')
	{
		uLine++;
	}
	sOut[0] = '\0';
	return uLine < uTotal && HttpFindHeader(pText + uLine, sName, sOut, uSize);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The body.

//Bytes as they come. 0 at the end of the connection, or HTTP_FAILED.
uint HttpClient::ReadRaw(void *pOut, uint uMaxBytes)
{
	if(this->uPosition == this->uFilled)
	{
		const uint uResult = this->Fill(this->uAnswerTime);
		if(uResult == NET_TIMEOUT)
		{
			this->Fail("The server stopped answering.");
			return HTTP_FAILED;
		}
		if(uResult == NET_ERROR)
		{
			this->FailConnection();
			return HTTP_FAILED;
		}
		if(!uResult)
		{
			return 0;
		}
	}
	uint uBytes = this->uFilled - this->uPosition;
	uBytes = (uBytes < uMaxBytes) ? uBytes : uMaxBytes;
	memcpy(pOut, this->pBuffer + this->uPosition, uBytes);
	this->uPosition += uBytes;
	return uBytes;
}

//A line without its end. What does not fit is left out. False if it did not come, which is no error yet.
bool HttpClient::ReadLine(char *sOut, uint uSize, uint uTimeout)
{
	uint uCount = 0;
	while(true)
	{
		if(this->uPosition == this->uFilled)
		{
			const uint uResult = this->Fill(uTimeout);
			if(!uResult || uResult == NET_TIMEOUT || uResult == NET_ERROR)
			{
				return false;
			}
		}
		const char c = (char)this->pBuffer[this->uPosition++];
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

//Each chunk has its size in hexadecimal, a line break, the bytes, and a line break. The last one has size 0, and after it there can be more
//	headers, until an empty line.
bool HttpClient::NextChunk(void)
{
	char sLine[256];
	if((!this->bFirstChunk && !this->ReadLine(sLine, sizeof(sLine), this->uAnswerTime)) || !this->ReadLine(sLine, sizeof(sLine), this->uAnswerTime))
	{
		return this->FailConnection();
	}
	this->bFirstChunk = false;
	if(HexValue(sLine[0]) < 0)
	{
		return this->Fail("The answer of the server is damaged.");
	}
	for(const char *sDigit = sLine; HexValue(*sDigit) >= 0 && this->uLeft < ((ui64)1 << 56); sDigit++)
	{
		this->uLeft = this->uLeft * 16 + (uint)HexValue(*sDigit);
	}
	if(!this->uLeft)
	{
		bool bClean = false;
		while(this->bKeepAlive && this->ReadLine(sLine, sizeof(sLine), CLOSING_TIME))
		{
			if(!sLine[0])
			{
				bClean = true;
				break;
			}
		}
		this->bCutOff = false;		//The body is complete.
		this->Finish(bClean);
	}
	return true;
}

uint HttpClient::Read(void *pOut, uint uMaxBytes)
{
	if(this->bEnd || !uMaxBytes)
	{
		return this->bFailed ? HTTP_FAILED : 0;
	}
	if(this->bChunked && !this->uLeft && !this->NextChunk())
	{
		return HTTP_FAILED;
	}
	if(this->bEnd)
	{
		return 0;
	}
	const bool bLimit = this->bChunked || this->uLength != HTTP_NO_LENGTH;
	const uint uBytes = this->ReadRaw(pOut, (bLimit && this->uLeft < uMaxBytes) ? (uint)this->uLeft : uMaxBytes);
	if(uBytes == HTTP_FAILED)
	{
		return uBytes;
	}
	if(!uBytes)
	{
		if(bLimit)
		{
			this->FailConnection();
			return HTTP_FAILED;
		}
		this->Finish(false);		//Without a length this is how it ends.
		return 0;
	}
	if(bLimit)
	{
		this->uLeft -= uBytes;
		if(!this->uLeft && !this->bChunked)
		{
			this->Finish(true);
		}
	}
	return uBytes;
}

bool HttpClient::ReadExact(void *pOut, uint uBytes)
{
	for(uint uDone = 0; uDone < uBytes; )
	{
		const uint uRead = this->Read((byte *)pOut + uDone, uBytes - uDone);
		if(uRead == HTTP_FAILED)
		{
			return false;
		}
		if(!uRead)
		{
			return this->Fail("The answer of the server is not complete.");
		}
		uDone += uRead;
	}
	return true;
}

bool HttpClient::ReadAll(TextBuffer *pOut, uint uMaxBytes)
{
	const uint uStart = pOut->Length();
	if(!this->bEnd && this->uLength != HTTP_NO_LENGTH && this->uLength > uMaxBytes)
	{
		return this->Fail("The answer is larger than %u KB.", uMaxBytes / 1024);
	}
	while(true)
	{
		if(!pOut->Reserve(BUFFER_SIZE + 1))
		{
			return this->Fail("There is not enough memory for it.");
		}
		const uint uBytes = this->Read(pOut->Data() + pOut->Length(), BUFFER_SIZE);
		if(uBytes == HTTP_FAILED)
		{
			return false;
		}
		pOut->SetLength(pOut->Length() + uBytes);
		pOut->Cut(pOut->Length());	//Puts the null after it.
		if(!uBytes)
		{
			return true;
		}
		if(pOut->Length() - uStart > uMaxBytes)
		{
			return this->Fail("The answer is larger than %u KB.", uMaxBytes / 1024);
		}
	}
}

//Reads the rest of a body that nobody wants, so that the connection can be used again. False if it is too long for that.
bool HttpClient::SkipBody(void)
{
	byte Part[1024];
	if(!this->bKeepAlive || !this->bStaysOpen)
	{
		return this->bEnd;
	}
	for(uint uSkipped = 0; !this->bEnd && uSkipped < MAX_SKIPPED; )
	{
		const uint uBytes = this->Read(Part, sizeof(Part));
		if(uBytes == HTTP_FAILED)
		{
			this->bFailed = false;	//It is not missed.
			this->sError[0] = '\0';
			return false;
		}
		uSkipped += uBytes;
	}
	return this->bEnd;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
