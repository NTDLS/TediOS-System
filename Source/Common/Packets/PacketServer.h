////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PACKETS_PACKETSERVER_H_
#define _PACKETS_PACKETSERVER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    PacketServer: listens on a port and gives each client a PacketSession of its own, on a thread of its own. An application
        makes a session class for what it serves, and a server class that makes them:

            class EchoSession : public PacketSession {
            protected:
                virtual bool OnPacket(Packet *pIn)
                {
                    return this->Connection.Send(pIn);	//False ends the session.
                }
            };

            class EchoServer : public PacketServer {
            protected:
                virtual PacketSession *NewSession(void) { return new EchoSession(); }
            };

            EchoServer Server;
            if(Server.Start(7, 8))	//The port, and the most clients at once.
            {
                Server.Run();		//Until Stop() or CTRL+C.
            }

    A client that comes when there are as many as Start() allows gets a PACKET_BUSY packet, and is closed. Sessions run
        at the same time, so what they share needs a Mutex.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "PacketConnection.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class PacketServer;

class PacketSession {
public:
	PacketSession(void);
	virtual ~PacketSession(void);

	PacketConnection Connection;
	uint Number(void) { return this->uNumber; }		//1 for the first client of the server, then 2...
	PacketServer *Server(void) { return this->pServer; }

protected:
	friend class PacketServer;

	virtual bool OnOpen(void) { return true; }		//It connected. False closes it.
	virtual bool OnPacket(Packet *pIn) = 0;			//False closes it.
	virtual bool OnIdle(void) { return true; }		//No packet came for IdleTime(). False closes it.
	virtual void OnClose(void) {}					//It ended, for whatever reason. Its connection may be closed.
	virtual uint IdleTime(void) { return WAIT_FOREVER; }

private:
	static int ThreadProc(void *pArgument);

	PacketServer *pServer;
	uint uNumber;
	uint uThread;
	volatile uint uFinished;

protected:
	//Room for new virtual functions, see Documentation\Kernel\Compatibility.md.
	virtual void ReservedPacketSession1(void);
	virtual void ReservedPacketSession2(void);
	virtual void ReservedPacketSession3(void);
	virtual void ReservedPacketSession4(void);

private:
	void *pReserved[4];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

class PacketServer {
public:
	PacketServer(void);
	virtual ~PacketServer(void);

	bool Start(uint uPort, uint uMaxClients);	//False if the port is taken, or there is no network.
	void Run(void);								//Accepts clients until Stop(), CTRL+C or an error.
	void Stop(void) { this->bStopping = true; }
	bool Stopping(void) { return this->bStopping; }
	uint ClientCount(void);
	uint Port(void) { return this->uPort; }

protected:
	virtual PacketSession *NewSession(void) = 0;
	virtual void OnRefused(PacketConnection *pClient) {}	//There were too many: it gets PACKET_BUSY.

private:
	void Reap(bool bWait);		//Frees the sessions that ended. With bWait, waits for all of them first.

	TcpListener Listener;
	PacketSession **pSessions;	//uMaxClients of them, NULL where there is none.
	uint uMaxClients;
	uint uPort;
	uint uNextNumber;
	volatile bool bStopping;

protected:
	//Room for new virtual functions, see Documentation\Kernel\Compatibility.md.
	virtual void ReservedPacketServer1(void);
	virtual void ReservedPacketServer2(void);
	virtual void ReservedPacketServer3(void);
	virtual void ReservedPacketServer4(void);

private:
	void *pReserved[4];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
