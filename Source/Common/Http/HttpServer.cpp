////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _HTTP_HTTPSERVER_CPP_
#define _HTTP_HTTPSERVER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of HttpServer, see HttpServer.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"

#include "HttpServer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ACCEPT_WAIT		500		//Milliseconds: how soon sessions that ended are freed.

static const char gBusy[] = "HTTP/1.1 503 Service Unavailable\r\nContent-Length: 0\r\nRetry-After: 5\r\nConnection: close\r\n\r\n";

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

HttpServer::HttpServer(void)
{
	this->pSessions = NULL;
	this->uSessions = 0;
	this->uMaxClients = 0;
	this->uPort = 0;
	this->uNextNumber = 1;
	this->uIdleTime = HTTP_DEFAULT_IDLE;
	this->uAllowedIp = 0;
	this->uAllowedMask = 0;
	this->bStopping = false;
}

HttpServer::~HttpServer(void)
{
	this->bStopping = true;
	this->Listener.Close();
	this->Reap(true);
	free(this->pSessions);
}

//This system itself is always allowed, with 127.0.0.1: nobody else can have that address.
bool HttpServer::IsAllowed(uint uIp) const
{
	return (uIp & 0xFF) == 127 || (uIp & this->uAllowedMask) == this->uAllowedIp;
}

bool HttpServer::SetAllowed(const char *sAddress)
{
	char sIp[IP_TEXT_SIZE + 4];
	if(strlen(sAddress) >= sizeof(sIp))
	{
		return false;
	}
	strcpy(sIp, sAddress);
	uint uBits = 32;
	const int iSlash = IndexOf(sIp, '/');
	if(iSlash >= 0)
	{
		const char *sBits = sIp + iSlash + 1;
		if(!isdigit(sBits[0]) || (sBits[1] && (!isdigit(sBits[1]) || sBits[2])))
		{
			return false;
		}
		uBits = atoi(sBits);
		sIp[iSlash] = '\0';
	}
	uint uIp;
	if(uBits > 32 || !Network::ParseIp(sIp, &uIp))
	{
		return false;
	}
	if(!uIp)
	{
		uBits = 0; //Everyone.
	}
	//The first number of an address is its lowest byte.
	uint uMask = 0;
	for(uint uPart = 0; uPart < 4; uPart++)
	{
		const uint uCount = (uBits > uPart * 8) ? uBits - uPart * 8 : 0;
		uMask |= ((0xFF00u >> (uCount < 8 ? uCount : 8)) & 0xFF) << (uPart * 8);
	}
	this->uAllowedMask = uMask;
	this->uAllowedIp = uIp & uMask;
	return true;
}

bool HttpServer::Start(uint uNewPort, uint uClients)
{
	if(this->pSessions || uClients == 0)
	{
		return false;
	}
	this->pSessions = (HttpSession **)calloc(uClients, sizeof(HttpSession *));
	if(!this->pSessions || !this->Listener.Listen(uNewPort))
	{
		free(this->pSessions);
		this->pSessions = NULL;
		return false;
	}
	this->uMaxClients = uClients;
	this->uPort = uNewPort;
	this->bStopping = false;
	return true;
}

uint HttpServer::ClientCount(void)
{
	return this->uSessions;
}

void HttpServer::Reap(bool bWait)
{
	uint uLeft = 0;
	if(bWait)
	{
		//All of them first, so that they end at the same time.
		for(uint uSlot = 0; uSlot < this->uMaxClients; uSlot++)
		{
			if(this->pSessions[uSlot] && !this->pSessions[uSlot]->uFinished)
			{
				this->pSessions[uSlot]->Connection.Close();
			}
		}
	}
	for(uint uSlot = 0; uSlot < this->uMaxClients; uSlot++)
	{
		HttpSession *pSession = this->pSessions[uSlot];
		if(!pSession)
		{
			continue;
		}
		//Waiting frees the stack of the thread. It ended, or ends right after it set uFinished.
		int iExitCode;
		if((!bWait && !pSession->uFinished) || WaitThread(pSession->uThread, bWait ? WAIT_FOREVER : 1000, &iExitCode) == PROCESS_RUNNING)
		{
			uLeft++;
			continue;
		}
		delete pSession;
		this->pSessions[uSlot] = NULL;
	}
	this->uSessions = uLeft;
}

void HttpServer::Run(void)
{
	if(!this->pSessions)
	{
		return;
	}
	HttpSession *pNext = NULL;
	Keyboard::KillCommand(false);
	while(!this->bStopping && !Keyboard::KillCommand())
	{
		this->Reap(false);
		this->OnIdle();
		if(!pNext)
		{
			pNext = this->NewSession();
			if(!pNext)
			{
				Sleep(ACCEPT_WAIT); //There is no memory. Those that wait to be accepted do not get lost.
				continue;
			}
		}
		if(!this->Listener.Accept(&pNext->Connection, ACCEPT_WAIT))
		{
			if(!this->Listener.IsOpen())
			{
				break;
			}
			continue; //The time was up, or CTRL+C.
		}

		SYSNETPEER Peer;
		memset(&Peer, 0, sizeof(Peer));
		if(!pNext->Connection.GetPeer(&Peer) || !this->IsAllowed(Peer.uRemoteIp))
		{
			this->OnRefused(Peer.uRemoteIp);
			pNext->Connection.Close();
			continue;
		}
		Network::FormatIp(Peer.uRemoteIp, pNext->sPeer);

		this->Reap(false); //Some can have ended while it waited.
		uint uSlot = 0;
		while(uSlot < this->uMaxClients && this->pSessions[uSlot])
		{
			uSlot++;
		}
		if(uSlot == this->uMaxClients)
		{
			pNext->Connection.SendText(gBusy);
			this->OnRefused(Peer.uRemoteIp);
			pNext->Connection.Close();
			continue;
		}

		pNext->pServer = this;
		pNext->uNumber = this->uNextNumber;
		if(!CreateThread(&HttpSession::ThreadProc, pNext, &pNext->uThread))
		{
			pNext->Connection.Close();
			continue; //It is used for the next connection.
		}
		this->uNextNumber++;
		this->pSessions[uSlot] = pNext;
		this->uSessions++;
		pNext = NULL;
	}

	//CTRL+C also ends the waits of the sessions. It is cleared before the waits for their threads, or those end at once too.
	this->bStopping = true;
	this->Listener.Close();
	delete pNext;
	Keyboard::KillCommand(false);
	this->Reap(true);
	this->OnIdle();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Spare virtual functions, so that applications that derive from these classes keep running when one is added.
void HttpServer::ReservedHttpServer1(void) {}
void HttpServer::ReservedHttpServer2(void) {}
void HttpServer::ReservedHttpServer3(void) {}
void HttpServer::ReservedHttpServer4(void) {}
void HttpSession::ReservedHttpSession1(void) {}
void HttpSession::ReservedHttpSession2(void) {}
void HttpSession::ReservedHttpSession3(void) {}
void HttpSession::ReservedHttpSession4(void) {}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
