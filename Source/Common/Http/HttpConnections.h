////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _HTTP_HTTPCONNECTIONS_H_
#define _HTTP_HTTPCONNECTIONS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    HttpConnections: the ones to web servers, for HttpClient. After an answer they can stay open for a while, so that the next request to the
        same server does not have to connect and agree on keys again. All threads of the process share them, one at a time uses each.

    A server may close one whenever it likes, also at the moment that it is used again. So if a connection with bUsedBefore ends
        before anything came, HttpClient asks again with a new one.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Tls/TlsConnection.h"
#include "Url.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

struct HTTPCONNECTION {
	TcpConnection *pStream;		//What to send to and receive from. It is pSecure if that is not NULL.
	TlsConnection *pSecure;		//Only of https.
	bool bUsedBefore;
	char sHost[URL_MAX_HOST];
	uint uPort;
	uint uKeptAt;				//When its last answer was complete.
	HTTPCONNECTION *pNext;
};

namespace HttpConnections {
	HTTPCONNECTION *TakeKept(const WEBADDRESS *pAddress);	//One that is open and not in use, or NULL.
	//A new one. uTimeout is for connecting, and for agreeing on the keys. NULL if it failed: sError says why.
	HTTPCONNECTION *Open(const WEBADDRESS *pAddress, uint uTimeout, char *sError, uint uErrorSize);
	void Keep(HTTPCONNECTION *pConnection);		//For the next one. Only when the whole answer was received, and nothing after it.
	void Close(HTTPCONNECTION *pConnection);	//In all other cases.
	void CloseOld(void);						//Those that nobody used for a while. Keep() and TakeKept() do that too.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
