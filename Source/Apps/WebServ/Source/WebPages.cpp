////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _WEBSERV_WEBPAGES_CPP_
#define _WEBSERV_WEBPAGES_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of WebPages.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/sprintf.H"
#include "Common/Application/API.h"
#include "Common/Http/HttpServer.h"
#include "WebPages.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define LISTING_STEP	64		//Files that are read at a time.

static const char gStyle[] = "<style>body{font-family:sans-serif;margin:2em;color:#222}td{padding:.15em 2em .15em 0}"
	"td+td{text-align:right;color:#666}a{color:#0057a0;text-decoration:none}a:hover{text-decoration:underline}</style>";

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void WriteStart(WebText *pPage, const char *sTitle)
{
	pPage->Add("<!DOCTYPE html>\n<html><head><meta charset=\"utf-8\"><title>");
	pPage->AddHtml(sTitle);
	pPage->Add("</title>");
	pPage->Add(gStyle);
	pPage->Add("</head>\n<body><h1>");
	pPage->AddHtml(sTitle);
	pPage->Add("</h1>\n");
}

void WriteErrorPage(WebText *pPage, uint uStatus)
{
	char sTitle[64];
	snprintf(sTitle, sizeof(sTitle), "%u %s", uStatus, HttpStatusText(uStatus));
	WriteStart(pPage, sTitle);
	pPage->Add("<p>TightOS</p></body></html>\n");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Directories first, then by name.
static bool ComesBefore(const SYSFILEINFO *pLeft, const SYSFILEINFO *pRight)
{
	const bool bLeft = (pLeft->uAttributes & FILEATTRIB_DIRECTORY) != 0;
	const bool bRight = (pRight->uAttributes & FILEATTRIB_DIRECTORY) != 0;
	return (bLeft != bRight) ? bLeft : strcmpi(pLeft->sName, pRight->sName) < 0;
}

//Shell sort: a directory can have thousands of files.
static void SortFiles(SYSFILEINFO **ppFiles, uint uCount)
{
	for(uint uGap = uCount / 2; uGap > 0; uGap /= 2)
	{
		for(uint uFile = uGap; uFile < uCount; uFile++)
		{
			SYSFILEINFO *pFile = ppFiles[uFile];
			uint uAt = uFile;
			for(; uAt >= uGap && ComesBefore(pFile, ppFiles[uAt - uGap]); uAt -= uGap)
			{
				ppFiles[uAt] = ppFiles[uAt - uGap];
			}
			ppFiles[uAt] = pFile;
		}
	}
}

//The row of a file or directory, with a link to it.
static void WriteRow(WebText *pPage, const SYSFILEINFO *pFile)
{
	const char *sSlash = (pFile->uAttributes & FILEATTRIB_DIRECTORY) ? "/" : "";
	pPage->Add("<tr><td><a href=\"./");
	pPage->AddUrl(pFile->sName);
	pPage->Add(sSlash);
	pPage->Add("\">");
	pPage->AddHtml(pFile->sName);
	pPage->Add(sSlash);
	pPage->Add("</a></td><td>");
	if(!*sSlash)
	{
		char sSize[32];
		FriendlySize(sSize, sizeof(sSize), pFile->uSize, 0);
		pPage->Add(sSize);
	}
	pPage->Add("</td></tr>\n");
}

bool WriteListing(WebText *pPage, const char *sDirectory, const char *sUrl)
{
	char sPath[APPLICATION_MAX_PATH];
	snprintf(sPath, sizeof(sPath), "%s%s", sDirectory, (strlen(sDirectory) == 2) ? "\\" : ""); //"C:\" needs it.

	SYSFILEINFO *pFiles = NULL;
	uint uCount = 0;
	uint uPosition = 0;
	uint uRead;
	do
	{
		SYSFILEINFO *pNew = (SYSFILEINFO *)realloc(pFiles, (uCount + LISTING_STEP) * sizeof(SYSFILEINFO));
		if(!pNew)
		{
			free(pFiles);
			return false;
		}
		pFiles = pNew;
		uRead = FileSystem::ReadDirectory(sPath, &uPosition, pFiles + uCount, LISTING_STEP);
		uCount += uRead;
	}
	while(uRead);

	SYSFILEINFO **ppSorted = (SYSFILEINFO **)calloc(uCount + 1, sizeof(SYSFILEINFO *));
	if(!ppSorted)
	{
		free(pFiles);
		return false;
	}
	for(uint uFile = 0; uFile < uCount; uFile++)
	{
		ppSorted[uFile] = &pFiles[uFile];
	}
	SortFiles(ppSorted, uCount);

	WriteStart(pPage, sUrl);
	pPage->Add("<table>\n");
	if(strcmp(sUrl, "/") != 0)
	{
		pPage->Add("<tr><td><a href=\"../\">..</a></td><td></td></tr>\n");
	}
	for(uint uFile = 0; uFile < uCount; uFile++)
	{
		WriteRow(pPage, ppSorted[uFile]);
	}
	pPage->Add("</table></body></html>\n");
	free(ppSorted);
	free(pFiles);
	return !pPage->Failed();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
