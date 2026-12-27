////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BROWSER_WEBFILE_CPP_
#define _BROWSER_WEBFILE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of WebFile.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/sprintf.H"
#include "Common/Http/HttpClient.h"

#include "WebFile.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define RECEIVE_STEP		32768

static const struct {
	const char *sExtension;
	const char *sType;
} gFileTypes[] = {
	{ ".html", "text/html" }, { ".htm", "text/html" }, { ".css", "text/css" }, { ".png", "image/png" }, { ".bmp", "image/bmp" },
	{ ".txt", "text/plain" }, { ".md", "text/plain" }, { ".log", "text/plain" }, { ".yaml", "text/plain" }, { ".json", "text/plain" },
	{ ".xml", "text/plain" }, { ".js", "text/plain" }, { ".csv", "text/plain" }, { ".ini", "text/plain" }, { ".bat", "text/plain" }
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

WebFile::WebFile(void)
{
	this->sError[0] = '\0';
	this->uStatus = 0;
	this->sUrl[0] = '\0';
	this->sType[0] = '\0';
	this->sCharset[0] = '\0';
}

bool WebFile::Fail(const char *sWhy)
{
	CopyText(this->sError, sizeof(this->sError), sWhy);
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool WebFile::LoadFile(WEBPROGRESS *pProgress)
{
	char sPath[APPLICATION_MAX_PATH];
	File Input;
	if(!Url::ToPath(this->sUrl, sPath))
	{
		return this->Fail("This is not the address of a file.");
	}
	if(!Input.Open(sPath, FILE_READ))
	{
		snprintf(this->sError, sizeof(this->sError), "The file could not be opened: %s", FileSystem::LastErrorText());
		return false;
	}
	while(true)
	{
		if(pProgress->bCancel)
		{
			return this->Fail("Stopped.");
		}
		if(this->Body.Length() > WEBFILE_MAX_SIZE || !this->Body.Reserve(RECEIVE_STEP))
		{
			return this->Fail("The file is too large.");
		}
		const uint uBytes = Input.Read(this->Body.Data() + this->Body.Length(), RECEIVE_STEP);
		if(uBytes == FILE_ERROR)
		{
			return this->Fail("The file could not be read.");
		}
		if(!uBytes)
		{
			break;
		}
		this->Body.SetLength(this->Body.Length() + uBytes);
		pProgress->uReceived = this->Body.Length();
	}
	if(this->Body.Data())
	{
		this->Body.Cut(this->Body.Length());
	}
	const int iDot = LastIndexOf(sPath, '.');
	CopyText(this->sType, sizeof(this->sType), "application/octet-stream");
	for(uint uType = 0; iDot >= 0 && uType < sizeof(gFileTypes) / sizeof(gFileTypes[0]); uType++)
	{
		if(strcmpi(sPath + iDot, gFileTypes[uType].sExtension) == 0)
		{
			CopyText(this->sType, sizeof(this->sType), gFileTypes[uType].sType);
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//"text/html; charset=utf-8" to the type and the character set.
void WebFile::SplitType(const char *sValue)
{
	CopyText(this->sType, sizeof(this->sType), sValue);
	LCase(this->sType);
	const int iCharset = InStr("charset=", this->sType);
	if(iCharset >= 0)
	{
		const char *pName = this->sType + iCharset + 8;
		uint uLength = 0;
		for(; *pName && *pName != ';' && uLength < sizeof(this->sCharset) - 1; pName++)
		{
			if(*pName != '"' && *pName != '\'' && *pName != ' ')
			{
				this->sCharset[uLength++] = *pName;
			}
		}
		this->sCharset[uLength] = '\0';
	}
	const int iEnd = IndexOf(this->sType, ';');
	if(iEnd >= 0)
	{
		this->sType[iEnd] = '\0';
	}
	Trim(this->sType);
}

bool WebFile::Load(const char *sAddress, const char *sPost, bool bLocal, bool bStaySecure, WEBPROGRESS *pProgress)
{
	CopyText(this->sUrl, sizeof(this->sUrl), sAddress);
	if(Url::Is(this->sUrl, "file"))
	{
		//A page of the web must not see the files of this system.
		return bLocal ? this->LoadFile(pProgress) : this->Fail("A page of the web can not open files.");
	}
	if(!Url::IsWeb(this->sUrl))
	{
		return this->Fail("This browser can not open this kind of address.");
	}

	HttpClient Client;
	Client.SetAgent("TediOS-Browser/1.0");
	Client.AddHeader("Accept", "text/html, text/*;q=0.9, image/png, image/bmp, */*;q=0.5");
	Client.SetKeepAlive(true);
	Client.SetRedirects(HTTP_REDIRECTS, bStaySecure);
	Client.SetCancel(&pProgress->bCancel);
	const bool bAnswered = sPost ? Client.Post(this->sUrl, "application/x-www-form-urlencoded", sPost, strlen(sPost)) : Client.Get(this->sUrl);
	CopyText(this->sUrl, sizeof(this->sUrl), Client.Url());
	if(!bAnswered)
	{
		return this->Fail(Client.ErrorText());
	}
	this->uStatus = Client.Status();
	char sValue[128];
	Client.GetHeader("Content-Type", sValue, sizeof(sValue));
	this->SplitType(sValue);

	const ui64 uLength = Client.Length();
	const bool bTooLarge = uLength != HTTP_NO_LENGTH && uLength > WEBFILE_MAX_SIZE;
	pProgress->uTotal = (uLength == HTTP_NO_LENGTH || bTooLarge) ? 0 : (uint)uLength;
	while(!bTooLarge && this->Body.Length() <= WEBFILE_MAX_SIZE)
	{
		if(!this->Body.Reserve(RECEIVE_STEP))
		{
			return this->Fail("There is not enough memory for it.");
		}
		const uint uBytes = Client.Read(this->Body.Data() + this->Body.Length(), RECEIVE_STEP);
		if(uBytes == HTTP_FAILED)
		{
			return this->Fail(Client.ErrorText());
		}
		this->Body.SetLength(this->Body.Length() + uBytes);
		this->Body.Cut(this->Body.Length()); //Puts the null after it.
		pProgress->uReceived = this->Body.Length();
		if(!uBytes)
		{
			return true;
		}
	}
	return this->Fail("It is larger than 32 MB.");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
