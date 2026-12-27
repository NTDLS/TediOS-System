////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _WEBSERV_WEBSERVER_H_
#define _WEBSERV_WEBSERVER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The web server: WebServer gives each connection a WebSession on a thread of its own. Common/Http does the connections and the protocol,
        this is what the site has at an address.

    It takes GET and HEAD, and POST for the pages of applications. There is no date in the answers, because the clock of the system has no time
        zone: a browser knows by the ETag whether a file has changed.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/Application/API.h"
#include "Common/Http/HttpServer.h"
#include "Common/ServiceLog/ServiceLog.h"
#include "Common/Web/WebText.h"
#include "WebSettings.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define WEB_PIPE_SIZE		32768	//What an application prints is read in pieces of this size.
#define WEB_HEADERS_SIZE	1024	//That are only for one answer.
#define WEB_ETAG_SIZE		48
#define WEB_MAX_PAGE		(4 * 1024 * 1024)	//That an application can make.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class WebSession : public HttpSession {
public:
	WebSession(const WebSettings *pSettings, ServiceLog *pLog);

protected:
	virtual bool OnRequest(void);
	virtual void OnAnswered(uint uStatus, ui64 uBytes);
	virtual bool SendError(uint uStatus, const char *sHeaders = NULL);	//A small page that says what went wrong.

private:
	uint MakePath(void);								//sFile from Path(). The status if that is wrong, or 0.
	bool SendSiteFile(const SYSFILEINFO *pInfo);
	bool SendListing(void);
	bool SendToDirectory(void);

	//The page of an application, see WebApplications.cpp:
	bool SendApplication(const WEBAPPLICATION *pApplication);
	uint RunApplication(const WEBAPPLICATION *pApplication, const char *pInput, uint uInput, WebText *pOutput); //The status if it failed, or 0.
	uint ApplicationFailed(const WEBAPPLICATION *pApplication, const char *sWhy, uint uStatus);
	bool SendOutput(const WEBAPPLICATION *pApplication, WebText *pOutput);

	const WebSettings *pSettings;
	ServiceLog *pLog;
	char sFile[APPLICATION_MAX_PATH];	//The file or directory.
	char Piece[WEB_PIPE_SIZE];			//Of what an application prints.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class WebServer : public HttpServer {
public:
	WebServer(const WebSettings *pSettings);

protected:
	virtual HttpSession *NewSession(void) { return new WebSession(this->pSettings, &this->Log); }
	virtual void OnIdle(void) { this->Log.Flush(this->Stopping()); }

private:
	const WebSettings *pSettings;
	ServiceLog Log;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
