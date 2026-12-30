////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _WEB_WEBREQUEST_H_
#define _WEB_WEBREQUEST_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    For an application that makes a page of the web server, see "applications" in Services\WebServ\Settings.yaml: the request that it
        answers. The answer is what it prints, first its headers, then an empty line and the page:

        WebRequest Request;
        char sName[64];
        if(Request.Read() && Request.GetValue("name", sName, sizeof(sName)))
        {
            WebText Page;
            Page.Add("Content-Type: text/html; charset=utf-8\n\n<!DOCTYPE html><h1>Hello ");
            Page.AddHtml(sName);
            Page.Add("</h1>");
            Console::PutS(Page.Text());
        }

    The headers of an answer are optional. "Status: 404" is the status, "Location: /other" sends the browser there. Text that
        does not start with "Content-Type:", "Status:" or "Location:" is displayed as it is.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../HttpText.h"
#include "WebText.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class WebRequest {
public:
	WebRequest(void);
	~WebRequest(void);

	bool Read(void);						//False if the web server did not start this application.

	const char *Method(void) const { return this->sMethod; }	//"GET", "HEAD" or "POST"
	const char *Path(void) const { return this->sPath; }		//"/page", as the browser sent it.
	const char *Query(void) const { return this->sQuery; }		//What is after the "?" of the address.
	const char *Body(void) const { return this->pBody; }		//Of a POST, with a null after it.
	uint BodyLength(void) const { return this->uBody; }

	//These cut off what does not fit, and return false if there is no such thing.
	bool GetValue(const char *sName, char *sOut, uint uSize) const;	//Of a form, or in the query.
	bool GetHeader(const char *sName, char *sOut, uint uSize) const;	//"X-Remote-Address" is the address of the browser.

private:
	//Not copied: two objects would free the same text.
	WebRequest(const WebRequest &);
	WebRequest &operator=(const WebRequest &);

	bool FindValue(const char *pText, uint uLength, const char *sName, char *sOut, uint uSize) const;

	WebText Text;							//All of it. The others point into this.
	const char *sMethod;
	const char *sPath;
	const char *sQuery;
	const char *pHeaders;
	const char *pBody;
	uint uBody;

private:
	void *pReserved[4];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#endif
