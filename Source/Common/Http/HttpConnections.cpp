////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _HTTP_HTTPCONNECTIONS_CPP_
#define _HTTP_HTTPCONNECTIONS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of HttpConnections.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"

#include "HttpConnections.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define KEEP_TIME			15000	//Many servers close them after 15 seconds or more.
#define MAX_KEPT			8

static Mutex gLock;					//The list. Never while something is sent or received.
static HTTPCONNECTION *gFirst;		//The newest first.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Takes the connections out of the list that are too old, or too many. The caller closes them.
static HTTPCONNECTION *TakeOld(void)
{
	MutexGuard Guard(&gLock);
	uint uCount = 0;
	HTTPCONNECTION **ppNext = &gFirst;
	while(*ppNext && uCount < MAX_KEPT && GetTickCount() - (*ppNext)->uKeptAt < KEEP_TIME)
	{
		ppNext = &(*ppNext)->pNext;
		uCount++;
	}
	HTTPCONNECTION *pOld = *ppNext; //All after it are older.
	*ppNext = NULL;
	return pOld;
}

void HttpConnections::CloseOld(void)
{
	HTTPCONNECTION *pOld = TakeOld();
	while(pOld)
	{
		HTTPCONNECTION *pNext = pOld->pNext;
		Close(pOld);
		pOld = pNext;
	}
}

//Takes one to this server out of the list, NULL if there is none.
static HTTPCONNECTION *TakeFromList(const WEBADDRESS *pAddress)
{
	MutexGuard Guard(&gLock);
	for(HTTPCONNECTION **ppNext = &gFirst; *ppNext; ppNext = &(*ppNext)->pNext)
	{
		HTTPCONNECTION *pConnection = *ppNext;
		if((pConnection->pSecure != NULL) == pAddress->bSecure && pConnection->uPort == pAddress->uPort
			&& strcmpi(pConnection->sHost, pAddress->sHost) == 0)
		{
			*ppNext = pConnection->pNext;
			return pConnection;
		}
	}
	return NULL;
}

HTTPCONNECTION *HttpConnections::TakeKept(const WEBADDRESS *pAddress)
{
	CloseOld();
	HTTPCONNECTION *pConnection;
	while((pConnection = TakeFromList(pAddress)) != NULL)
	{
		//Nothing was asked, so nothing should have come. If something did, it is the end, or an answer to nothing.
		char cUnexpected;
		if(pConnection->pStream->Receive(&cUnexpected, 1, 0) == NET_TIMEOUT)
		{
			pConnection->bUsedBefore = true;
			return pConnection;
		}
		Close(pConnection);
	}
	return NULL;
}

HTTPCONNECTION *HttpConnections::Open(const WEBADDRESS *pAddress, uint uTimeout, char *sError, uint uErrorSize)
{
	uint uIp;
	if(!Network::Resolve(pAddress->sHost, &uIp))
	{
		snprintf(sError, uErrorSize, "There is no server named %s, or the network is not connected.", pAddress->sHost);
		return NULL;
	}
	HTTPCONNECTION *pConnection = new HTTPCONNECTION;
	TlsConnection *pSecure = pAddress->bSecure ? new TlsConnection() : NULL;
	TcpConnection *pStream = pAddress->bSecure ? pSecure : new TcpConnection();
	if(!pConnection || !pStream)
	{
		delete pConnection;
		delete pStream;
		snprintf(sError, uErrorSize, "There is not enough memory for a connection.");
		return NULL;
	}
	pConnection->pStream = pStream;
	pConnection->pSecure = pSecure;
	pConnection->bUsedBefore = false;
	CopyText(pConnection->sHost, sizeof(pConnection->sHost), pAddress->sHost);
	pConnection->uPort = pAddress->uPort;
	pConnection->uKeptAt = 0;
	pConnection->pNext = NULL;

	if(pSecure && !pSecure->Connect(pAddress->sHost, uIp, pAddress->uPort, uTimeout))
	{
		CopyText(sError, uErrorSize, pSecure->ErrorText());
		Close(pConnection);
		return NULL;
	}
	if(!pSecure && !pStream->Connect(uIp, pAddress->uPort, uTimeout))
	{
		snprintf(sError, uErrorSize, "%s does not answer on port %u.", pAddress->sHost, pAddress->uPort);
		Close(pConnection);
		return NULL;
	}
	return pConnection;
}

void HttpConnections::Keep(HTTPCONNECTION *pConnection)
{
	{
		MutexGuard Guard(&gLock);
		pConnection->uKeptAt = GetTickCount();
		pConnection->pNext = gFirst;
		gFirst = pConnection;
	}
	CloseOld();
}

void HttpConnections::Close(HTTPCONNECTION *pConnection)
{
	delete pConnection->pStream;
	delete pConnection;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
