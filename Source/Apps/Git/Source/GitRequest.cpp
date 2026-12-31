////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GIT_GITREQUEST_CPP_
#define _GIT_GITREQUEST_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions and the class of GitRequest.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "GitRequest.h"
#include "Output.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CONNECT_TIMEOUT		20000
#define ANSWER_TIMEOUT		120000		//A server can need long to put a large repository together.
#define FILE_STEP			32768

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool IsAddress(const char *sText)
{
	if(InStr("://", sText) > 0)
	{
		return true;
	}
	const int iAt = IndexOf(sText, '@');
	const int iColon = IndexOf(sText, ':');
	return iAt > 0 && iColon > iAt && IndexOf(sText, '\\') < 0;
}

bool ParseAddress(const char *sText, WEBADDRESS *pOut)
{
	if(!Url::IsWeb(sText))
	{
		return Fail("Git on TightOS can not use this kind of address, only https:// and http://: %s", sText);
	}
	return Url::Parse(sText, pOut) || Fail("This address is not valid.");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//"https://user:password@name/path" without the user and the password. The name of a remote or a path stays as it is.
const char *WithoutLogin(const char *sText, char *sOut)
{
	WEBADDRESS Address;
	if(!Url::Parse(sText, &Address))
	{
		return sText;
	}
	Url::Format(&Address, sOut, URL_MAX);
	return sOut;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

GitRequest::GitRequest(void)
{
	this->Client.SetAgent(GIT_AGENT);
	this->Client.SetTimeouts(CONNECT_TIMEOUT, ANSWER_TIMEOUT);
}

bool GitRequest::FailClient(void)
{
	return Cancelled() ? false : Fail("%s", this->Client.ErrorText());
}

bool GitRequest::Start(const WEBADDRESS *pAddress, const char *sAuthorization, const char *sContentType, const char *sAccept, const ByteBuffer *pBody,
	const char *sBodyFile, Progress *pShown)
{
	File Input;
	ui64 uFileSize = 0;
	if(sBodyFile)
	{
		if(!Input.Open(sBodyFile, FILE_READ))
		{
			return FailFile("Could not open", sBodyFile);
		}
		uFileSize = Input.Size();
	}
	this->Client.ClearHeaders();
	this->Client.AddHeader("Accept", sAccept);
	if(sAuthorization && sAuthorization[0])
	{
		this->Client.AddHeader("Authorization", sAuthorization);
	}
	const ui64 uSize = pBody ? (ui64)pBody->Size() + uFileSize : 0;
	if(!this->Client.Begin(pBody ? "POST" : "GET", pAddress, pBody ? sContentType : NULL, uSize)
		|| (pBody && !this->Client.Write(pBody->Data(), (uint)pBody->Size())))
	{
		return this->FailClient();
	}
	if(uFileSize)
	{
		ByteBuffer Part;
		Part.SetSize(FILE_STEP);
		for(ui64 uSent = 0; uSent < uFileSize; )
		{
			const uint uBytes = Input.Read(Part.Data(), FILE_STEP);
			if(!uBytes || uBytes == FILE_ERROR)
			{
				return FailFile("Could not read", sBodyFile);
			}
			if(!this->Client.Write(Part.Data(), uBytes))
			{
				return this->FailClient();
			}
			uSent += uBytes;
			if(pShown)
			{
				pShown->UpdateBytes(uSent);
			}
		}
	}
	return this->Client.ReadAnswer() || this->FailClient();
}

uint GitRequest::Read(void *pOut, uint uMaxBytes)
{
	const uint uBytes = this->Client.Read(pOut, uMaxBytes);
	if(uBytes == HTTP_FAILED)
	{
		this->FailClient();
	}
	return uBytes;
}

bool GitRequest::ReadExact(void *pOut, uint uBytes)
{
	return this->Client.ReadExact(pOut, uBytes) || this->FailClient();
}

bool GitRequest::FailStatus(const WEBADDRESS *pAddress)
{
	char sText[512], sType[128];
	const uint uStatus = this->Status();
	uint uLength = 0;
	const char *sReason = (uStatus == 401) ? "the user or the password is wrong" : (uStatus == 403) ? "this is not allowed"
		: (uStatus == 404) ? "there is no such repository" : (uStatus / 100 == 5) ? "the server has a problem" : "it did not work";
	//Many servers say more in the text, but some have a page with HTML there.
	if(this->GetHeader("Content-Type", sType, sizeof(sType)) && strnicmp(sType, "text/plain", 10) == 0)
	{
		uint uRead;
		while(uLength < sizeof(sText) - 1 && (uRead = this->Client.Read(sText + uLength, sizeof(sText) - 1 - uLength)) != 0 && uRead != HTTP_FAILED)
		{
			uLength += uRead;
		}
	}
	sText[uLength] = '\0';
	for(uint uChar = 0; uChar < uLength; uChar++)
	{
		sText[uChar] = ((byte)sText[uChar] < ' ') ? ' ' : sText[uChar];
	}
	Trim(sText);
	return Fail("%s: %s (%u).%s%s", pAddress->sHost, sReason, uStatus, sText[0] ? "\nThe server says: " : "", sText);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
