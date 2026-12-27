////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _BROWSER_WEBFILE_H_
#define _BROWSER_WEBFILE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    WebFile: what is at an address, all of it in memory. It comes from a web server with HttpClient, or from a disk.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/Http/Url.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define WEBFILE_MAX_SIZE	(32 * 1024 * 1024)

//What another thread can see and do while it runs.
struct WEBPROGRESS {
	volatile bool bCancel;		//Set it to stop.
	volatile uint uReceived;	//Bytes so far.
	volatile uint uTotal;		//0 if it is not known.
};

class WebFile {

public:
	WebFile(void);

	//sPost is the body of a form, NULL for GET. bLocal allows file: addresses. bStaySecure: what starts as HTTPS can not be sent on to
	//	HTTP, for what a page consists of. False if it failed: sError says why.
	bool Load(const char *sAddress, const char *sPost, bool bLocal, bool bStaySecure, WEBPROGRESS *pProgress);

	bool Failed(void) const { return this->sError[0] != '\0'; }

	char sError[384];		//"" when there is a body, also when the status is an error like 404.
	uint uStatus;			//Like 200. 0 for a file.
	char sUrl[URL_MAX];		//Where it was in the end.
	char sType[96];			//Like "text/html", without capitals. "" if the server did not say.
	char sCharset[32];		//Like "utf-8", "" if the server did not say.
	TextBuffer Body;

private:
	bool Fail(const char *sWhy);
	bool LoadFile(WEBPROGRESS *pProgress);
	void SplitType(const char *sValue);
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
