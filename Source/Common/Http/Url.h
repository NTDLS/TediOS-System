////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _HTTP_URL_H_
#define _HTTP_URL_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Addresses. A complete one is "http://name[:port]/path?query#part", "file:///C:/Folder/Page.html" for a file on a
        disk, or "about:history" for a page that an application makes itself. WEBADDRESS is one of http or https in its parts.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Text/TextBuffer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define URL_MAX			2048	//Including the null, for a complete address.
#define URL_MAX_HOST	256
#define URL_MAX_USER	256

struct WEBADDRESS {
	bool bSecure;					//https.
	char sHost[URL_MAX_HOST];
	uint uPort;
	char sPath[URL_MAX];			//Starts with "/", and has the query, but not the #.
	char sUser[URL_MAX_USER];		//Of "https://user:password@name/", "" if there is none in it. HttpClient does not send them.
	char sPassword[URL_MAX_USER];
};

namespace Url {
	//The complete address of a link on the page sBase: "../a.html", "/a", "//name/a", "?q=1", "#part" or a complete one.
	//	Spaces and characters that are not allowed become %XX. sOut needs URL_MAX. False if it is too long.
	bool Resolve(const char *sBase, const char *sLink, char *sOut);
	//What the user typed: an address without "http://", the path of a file, or words to search for. sSearch is the address
	//	of a search with %s where the words go, "" for none.
	bool FromTyped(const char *sText, const char *sSearch, char *sOut);
	bool FromPath(const char *sPath, char *sOut);	//"C:\Folder\Page.html" to "file:///C:/Folder/Page.html".
	bool ToPath(const char *sUrl, char *sOut);		//Back, without ? and #. sOut needs APPLICATION_MAX_PATH.

	bool Is(const char *sUrl, const char *sScheme);	//Is(sUrl, "http").
	bool IsWeb(const char *sUrl);					//http or https.
	uint DefaultPort(const char *sUrl);				//443 for https, 80 for http.
	bool Parse(const char *sUrl, WEBADDRESS *pOut);	//Of http and https. False if it is not valid.
	void Format(const WEBADDRESS *pAddress, char *sOut, uint uSize);	//Back, without the user and the password.
	bool SameServer(const WEBADDRESS *pFirst, const WEBADDRESS *pSecond);	//Also the same port, and both or none with encryption.
	const char *Fragment(const char *sUrl);			//After the #, NULL if there is none.
	bool SamePage(const char *sUrl, const char *sOther);	//The same without the #.
	void FileName(const char *sUrl, char *sOut, uint uSize);	//The last name of the path, that a file can have. "page.html" if there is none.
	void Encode(TextBuffer *pOut, const char *sText);	//For a form: UTF-8 with %XX, and + for a space.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
