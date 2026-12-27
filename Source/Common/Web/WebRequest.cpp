////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _WEB_WEBREQUEST_CPP_
#define _WEB_WEBREQUEST_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of WebRequest.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../Application/API.h"
#include "WebRequest.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FORM_TYPE	"application/x-www-form-urlencoded"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

WebRequest::WebRequest(void)
{
	this->sMethod = "";
	this->sPath = "";
	this->sQuery = "";
	this->pHeaders = "";
	this->pBody = "";
	this->uBody = 0;
}

WebRequest::~WebRequest(void)
{
}

//The server sends the request like the browser did: "POST /page?query HTTP/1.1", the headers, an empty line and the body.
bool WebRequest::Read(void)
{
	char Part[2048];
	uint uGot;
	while((uGot = GetPipeInput(Part, sizeof(Part))) != 0)
	{
		this->Text.AddBytes(Part, uGot);
	}
	if(this->Text.Failed())
	{
		return false;
	}

	char *pText = (char *)this->Text.Text();
	const int iLine = InStr("\r\n", pText);
	const int iHeaders = InStr("\r\n\r\n", pText);
	const int iPath = IndexOf(pText, ' ');
	if(iLine < 0 || iHeaders < 0 || iPath < 0 || iPath > iLine)
	{
		return false;
	}
	pText[iLine] = '\0';
	pText[iPath] = '\0';
	this->sMethod = pText;
	char *sTarget = pText + iPath + 1;
	const int iEnd = IndexOf(sTarget, ' ');
	if(iEnd >= 0)
	{
		sTarget[iEnd] = '\0';
	}
	const int iQuery = IndexOf(sTarget, '?');
	if(iQuery >= 0)
	{
		sTarget[iQuery] = '\0';
		this->sQuery = sTarget + iQuery + 1;
	}
	this->sPath = sTarget;
	this->pHeaders = pText + iLine + 1;
	if(iHeaders > iLine)
	{
		pText[iHeaders + 2] = '\0'; //So that a header is never found in the body.
	}
	this->pBody = pText + iHeaders + 4;
	this->uBody = this->Text.Length() - (iHeaders + 4);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool WebRequest::GetHeader(const char *sName, char *sOut, uint uSize) const
{
	return HttpFindHeader(this->pHeaders, sName, sOut, uSize);
}

bool WebRequest::GetValue(const char *sName, char *sOut, uint uSize) const
{
	char sType[64];
	if(this->uBody && this->GetHeader("Content-Type", sType, sizeof(sType)) && strnicmp(sType, FORM_TYPE, strlen(FORM_TYPE)) == 0
		&& this->FindValue(this->pBody, this->uBody, sName, sOut, uSize))
	{
		return true;
	}
	return this->FindValue(this->sQuery, strlen(this->sQuery), sName, sOut, uSize);
}

//In "name=value&other=value".
bool WebRequest::FindValue(const char *pText, uint uLength, const char *sName, char *sOut, uint uSize) const
{
	uint uAt = 0;
	while(uAt < uLength)
	{
		uint uEnd = uAt;
		while(uEnd < uLength && pText[uEnd] != '&')
		{
			uEnd++;
		}
		uint uEqual = uAt;
		while(uEqual < uEnd && pText[uEqual] != '=')
		{
			uEqual++;
		}
		char sFound[64];
		HttpDecode(pText + uAt, uEqual - uAt, sFound, sizeof(sFound));
		if(strcmp(sFound, sName) == 0)
		{
			const uint uValue = (uEqual < uEnd) ? uEqual + 1 : uEnd;
			HttpDecode(pText + uValue, uEnd - uValue, sOut, uSize);
			return true;
		}
		uAt = uEnd + 1;
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#endif
