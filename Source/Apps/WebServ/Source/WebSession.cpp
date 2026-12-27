////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _WEBSERV_WEBSESSION_CPP_
#define _WEBSERV_WEBSESSION_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of WebSession, see WebServer.h: what the site has at an address.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/sprintf.H"
#include "Common/HttpText.h"
#include "WebServer.h"
#include "WebPages.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

WebSession::WebSession(const WebSettings *pNewSettings, ServiceLog *pNewLog)
{
	this->pSettings = pNewSettings;
	this->pLog = pNewLog;
	this->sFile[0] = '\0';
}

//Nothing outside of the root can be reached: a name can not have a \ or a disk in it, and "." and ".." are refused. Browsers
//	have already worked those out.
uint WebSession::MakePath(void)
{
	strcpy(this->sFile, this->pSettings->sRoot);
	uint uLength = strlen(this->sFile);
	const char *p = this->Path();
	while(*p)
	{
		while(*p == '/')
		{
			p++;
		}
		if(!*p)
		{
			break;
		}
		if(uLength + 2 >= sizeof(this->sFile))
		{
			return 414;
		}
		this->sFile[uLength++] = '\\';
		const uint uName = uLength;
		while(*p && *p != '/')
		{
			char c = *p++;
			if(c == '%')
			{
				const int iHigh = HexValue(p[0]);
				const int iLow = (iHigh >= 0) ? HexValue(p[1]) : -1;
				if(iLow < 0)
				{
					return 400;
				}
				c = (char)(iHigh * 16 + iLow);
				p += 2;
			}
			if((uchar)c < ' ' || IndexOf("\\/:*?\"<>|", c) >= 0)
			{
				return 400;
			}
			if(uLength + 1 >= sizeof(this->sFile))
			{
				return 414;
			}
			this->sFile[uLength++] = c;
		}
		this->sFile[uLength] = '\0';
		if(strcmp(this->sFile + uName, ".") == 0 || strcmp(this->sFile + uName, "..") == 0)
		{
			return 400;
		}
	}
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool WebSession::OnRequest(void)
{
	const char *sMethod = this->Method();
	const bool bPost = strcmp(sMethod, "POST") == 0;
	if(!bPost && !this->IsHead() && strcmp(sMethod, "GET") != 0)
	{
		return this->SendError(405);
	}
	const uint uStatus = this->MakePath();
	if(uStatus)
	{
		return this->SendError(uStatus);
	}

	const WEBAPPLICATION *pApplication = this->pSettings->ApplicationOf(this->sFile + strlen(this->pSettings->sRoot));
	if(pApplication)
	{
		return this->SendApplication(pApplication);
	}
	if(bPost)
	{
		return this->SendError(405);
	}

	const bool bRoot = strcmp(this->sFile, this->pSettings->sRoot) == 0;
	const bool bSlash = this->Path()[strlen(this->Path()) - 1] == '/';
	SYSFILEINFO Info;
	if(!bRoot && !FileSystem::GetFileInfo(this->sFile, &Info))
	{
		return this->SendError(404);
	}
	if(!bRoot && !(Info.uAttributes & FILEATTRIB_DIRECTORY))
	{
		return bSlash ? this->SendError(404) : this->SendSiteFile(&Info);
	}
	if(!bSlash)
	{
		return this->SendToDirectory();
	}

	const uint uDirectory = strlen(this->sFile);
	for(uint uIndex = 0; uIndex < this->pSettings->uIndexCount; uIndex++)
	{
		snprintf(this->sFile + uDirectory, sizeof(this->sFile) - uDirectory, "\\%s", this->pSettings->sIndexes[uIndex]);
		if(FileSystem::GetFileInfo(this->sFile, &Info) && !(Info.uAttributes & FILEATTRIB_DIRECTORY))
		{
			return this->SendSiteFile(&Info);
		}
	}
	this->sFile[uDirectory] = '\0';
	return this->pSettings->bListing ? this->SendListing() : this->SendError(403);
}

bool WebSession::SendSiteFile(const SYSFILEINFO *pInfo)
{
	//The size and the time of the last change: another one when the file is saved again.
	const SYSFILETIME *pTime = &pInfo->Modified;
	char sTag[WEB_ETAG_SIZE];
	snprintf(sTag, sizeof(sTag), "\"%llu-%u-%u-%u-%u-%u-%u\"", pInfo->uSize, (uint)pTime->uYear, (uint)pTime->uMonth,
		(uint)pTime->uDay, (uint)pTime->uHour, (uint)pTime->uMinute, (uint)pTime->uSecond);
	//no-cache: the browser keeps it, but asks each time whether it has changed.
	char sHeaders[128];
	snprintf(sHeaders, sizeof(sHeaders), "ETag: %s\r\nCache-Control: no-cache\r\n", sTag);
	char sMatch[256]; //The ETags that the browser has.
	if(this->GetHeader("If-None-Match", sMatch, sizeof(sMatch)) && (InStr(sTag, sMatch) >= 0 || strcmp(sMatch, "*") == 0))
	{
		return this->Send(304, NULL, NULL, 0, sHeaders);
	}

	File Input;
	if(!Input.Open(this->sFile, FILE_READ))
	{
		return this->SendError(503); //It is there, but only so many files can be open, or another application writes it.
	}
	return this->SendFile(200, this->pSettings->TypeOf(this->sFile), &Input, pInfo->uSize, sHeaders);
}

bool WebSession::SendListing(void)
{
	WebText Page;
	if(!WriteListing(&Page, this->sFile, this->Path()))
	{
		return this->SendError(500);
	}
	return this->Send(200, "text/html; charset=utf-8", Page.Text(), Page.Length(), "Cache-Control: no-cache\r\n");
}

//The same address with a slash at the end: without it, the links in the page of a directory would be wrong.
bool WebSession::SendToDirectory(void)
{
	//Never "//name", which is another server.
	const char *sFrom = this->Path();
	while(sFrom[0] == '/' && sFrom[1] == '/')
	{
		sFrom++;
	}
	char sHeaders[WEB_HEADERS_SIZE];
	if(strlen(sFrom) + 16 >= sizeof(sHeaders))
	{
		return this->SendError(414);
	}
	snprintf(sHeaders, sizeof(sHeaders), "Location: %s/\r\n", sFrom);
	return this->SendError(301, sHeaders);
}

bool WebSession::SendError(uint uStatus, const char *sHeaders)
{
	WebText Page;
	WriteErrorPage(&Page, uStatus);
	if(!sHeaders)
	{
		sHeaders = (uStatus == 405) ? "Allow: GET, HEAD\r\n" : (uStatus == 503) ? "Retry-After: 1\r\n" : NULL;
	}
	return this->Send(uStatus, "text/html; charset=utf-8", Page.Text(), Page.Length(), sHeaders);
}

//A line like "13:05:22 10.0.0.7 200 1234 GET /index.html".
void WebSession::OnAnswered(uint uStatus, ui64 uBytes)
{
	if(!this->pSettings->bLog && !this->pSettings->bLogFile)
	{
		return;
	}
	char sLine[640];
	snprintf(sLine, sizeof(sLine), "%s %u %llu %s %s", this->Peer(), uStatus, uBytes, this->Method()[0] ? this->Method() : "-",
		this->Path()[0] ? this->Path() : "-");
	this->pLog->Write(sLine, this->pSettings->bLog);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
