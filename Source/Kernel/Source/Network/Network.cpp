////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _NETWORK_CPP_
#define _NETWORK_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The network stack, except TCP (TCP.cpp): the lanes, Ethernet, ARP, IPv4, ICMP (ping), UDP, DHCP and DNS. See Network.h.

    Simplifications: no IP fragments (they are dropped, and sent packets have "don't fragment"), no routing table (one
        gateway), and one ping and one DNS question at a time, which is all that one process can ask for.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"

#include "../../../Common/IpAddress.h"
#include "../../../Common/NetworkSettings.h"

#include "../Core/DriverLoader.h"
#include "../Core/IRQ.H"
#include "../Core/IoApic.h"
#include "../Core/Loader.H"
#include "../Core/Locks.h"
#include "../Core/MemoryManager.h"
#include "../Core/Scheduler.h"
#include "../Drivers/Keyboard.h"
#include "../Drivers/PCI.h"
#include "../Drivers/SerialPort.h"
#include "../Drivers/Timer.H"
#include "../FileSystems/FileManager.h"

#include "Network.h"
#include "Wifi.h"
#include "NetStack.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define NET_ADAPTERS		4

#define ARP_ENTRIES			16
#define ARP_LIFETIME		600000	//Forget addresses after 10 minutes, in case a system got a new card or address.

#define DHCP_SERVER_PORT	67
#define DHCP_CLIENT_PORT	68
#define DHCP_DISCOVER		1
#define DHCP_OFFER			2
#define DHCP_REQUEST		3
#define DHCP_ACK			5
#define DHCP_NAK			6
#define DHCP_MAGIC			0x63825363u
#define DHCP_RETRY			3000
#define DHCP_MAX_LEASE		604800	//Seconds. Longer leases are renewed after half a week anyway.

#define DNS_PORT			53
#define DNS_NO_SUCH_NAME	3

typedef struct _tag_Arp_Entry {
	uint uIp;
	byte uMac[6];
	uint uTime;
} ARPENTRY;

typedef struct _tag_DHCP_Packet {
	byte uOperation;
	byte uHardware;
	byte uHardwareSize;
	byte uHops;
	uint uTransaction;
	ushort uSeconds;
	ushort uFlags;
	uint uClientIp;
	uint uYourIp;
	uint uServerIp;
	uint uRelayIp;
	byte uClientMac[16];
	byte sServerName[64];
	byte sBootFile[128];
	uint uMagic;
	byte uOptions[64];
} PACKED DHCPPACKET;

typedef struct _tag_DNS_Header {
	ushort uId;
	ushort uFlags;
	ushort uQuestions;
	ushort uAnswers;
	ushort uAuthorities;
	ushort uAdditional;
} PACKED DNSHEADER;

enum {
	DHCPSTATE_OFF,			//Static address.
	DHCPSTATE_DISCOVER,		//Looking for a server.
	DHCPSTATE_REQUEST,		//Asked for the offered address.
	DHCPSTATE_BOUND
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint NetStack::uIp;
uint NetStack::uMask;
uint NetStack::uGateway;
uint NetStack::uDns[NET_DNS_SERVERS];

MUTEX gNetworkLock;
MUTEX gNetQuestionLock;
static MUTEX gAdaptersLock;			//For the three arrays below, and while another device becomes the one that is used.

static NETDEVICE gCard;				//The one that was there when the kernel started. Without one, it sends nothing and receives nothing.
static bool gHaveCard;
static NETDEVICE gAdapters[NET_ADAPTERS];	//Those that can come and go, on USB, and all for Wi-Fi.
static bool gAdapterUsed[NET_ADAPTERS];		//Someone has it, from NewAdapter() on.
static bool gAdapterWorks[NET_ADAPTERS];	//Its driver has started, from AddAdapter() on.
static NETDEVICE *volatile gpDevice = &gCard;	//The one of them that is used. It changes in UseDevice(), and only when nobody uses it: whoever has a lock of
									//	the network, or NETLANE::DeviceLock, can rely on it.
static MUTEX gDeviceLock;			//For the functions of the device, if they are not for several CPUs. See DeviceGuard.
static SYSNETINFO gSettings;		//For whatever device is used.
static WAITQUEUE gEvent;			//For the system calls: a thread handled something that is not TCP.
static WAITQUEUE gPollQueue;		//SYS_NET_POLL waits here, for any handle.
static volatile uint gPollers;		//How many: without any, nothing is woken.
static bool gPolling;				//The device has no interrupt, or it never came.
static bool gCardPolling;			//The same for gCard, while another one is used.
static volatile uint gFramesIn;
static volatile uint gFramesOut;
static volatile uint gIpId;

static byte gTxFrame[ETH_MAX_FRAME + 2];
static ARPENTRY gArp[ARP_ENTRIES];
static KLOCK gArpLock;

uint NetStack::uLanes = 1;
NETLANE NetStack::Lanes[NET_MAX_LANES];
static uint gFlowTable[12][256];	//The part of the hash for each value of each byte.

//Any key would do. This one is an example of Microsoft that has known results to compare with.
const byte gFlowKey[NET_KEY_BYTES] = {
	0x6D, 0x5A, 0x56, 0xDA, 0x25, 0x5B, 0x0E, 0xC2, 0x41, 0x67, 0x25, 0x3D, 0x43, 0xA3, 0x8F, 0xB0, 0xD0, 0xCA, 0x2B, 0xCB,
	0xAE, 0x7B, 0x30, 0xB4, 0x77, 0xCB, 0x2D, 0xA3, 0x80, 0x30, 0xF2, 0x0C, 0x6A, 0x42, 0xB7, 0x3B, 0xBE, 0xAC, 0x01, 0xFA
};

static uint gDhcpState;
static uint gDhcpTransaction;
static uint gDhcpTime;
static uint gDhcpOffer;
static uint gDhcpServer;
static uint gDhcpLease;
static bool gOwnDns;				//uDns was set, DHCP does not change it.
static char gSettingsError[160];

static ushort gPingSequence;
static bool gPingReplied;
static uint gPingTime;

static ushort gDnsId;
static ushort gDnsPort;
static bool gDnsDone;
static bool gDnsFailed;				//The server could not find it out, another one may.
static uint gDnsServer;				//Who was asked.
static uint gDnsResult;

static const byte gBroadcastMac[6] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };

#define PING_ID		0x7ED1

using namespace NetStack;

//Is there anything but this system itself?
static bool HaveDevice(void)
{
	return gHaveCard || gpDevice != &gCard;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint NetStack::Now(void)
{
	return GetTickCount();
}

byte *NetStack::TxFrame(void)
{
	return gTxFrame;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint NetStack::ChecksumAdd(uint uSum, const void *pData, uint uBytes)
{
	const byte *pByte = (const byte *)pData;
	for(; uBytes > 1; uBytes -= 2, pByte += 2)
	{
		uSum += ((uint)pByte[0] << 8) | pByte[1];
	}
	if(uBytes)
	{
		uSum += (uint)pByte[0] << 8;
	}
	return uSum;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Returns it in the order of a packet.
ushort NetStack::ChecksumEnd(uint uSum)
{
	while(uSum >> 16)
	{
		uSum = (uSum & 0xFFFF) + (uSum >> 16);
	}
	return Swap16((ushort)~uSum);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void FormatIp(char *sOut, uint uAddress)
{
	snprintf(sOut, 16, "%u.%u.%u.%u", uAddress & 0xFF, (uAddress >> 8) & 0xFF, (uAddress >> 16) & 0xFF, uAddress >> 24);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Keeps the other CPUs out of the driver, if it needs that.
class DeviceGuard {
public:
	DeviceGuard()
	{
		if(!gpDevice->bParallel)
		{
			Scheduler::Lock(&gDeviceLock);
		}
	}
	~DeviceGuard()
	{
		if(!gpDevice->bParallel)
		{
			Scheduler::Unlock(&gDeviceLock);
		}
	}
};

static void SendFrame(byte *pFrame, const byte *pTo, ushort uType, uint uBytes, uint uLane)
{
	ETHHEADER *pEth = (ETHHEADER *)pFrame;
	memcpy(pEth->uTo, pTo, 6);
	memcpy(pEth->uFrom, gpDevice->uMac, 6);
	pEth->uType = Swap16(uType);
	DeviceGuard Guard;
	if(gpDevice->Send(pFrame, uBytes, uLane))
	{
		(void)AtomicAdd(&gFramesOut, 1);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The hash of a connection, the one that network cards use ("Toeplitz"): for each bit that is 1 in the addresses and ports, the 32 bits of the
//	key that start at the number of that bit are combined with XOR. The table has the result for each value of each of the 12 bytes.

static void MakeFlowTable(void)
{
	for(uint uByte = 0; uByte < 12; uByte++)
	{
		for(uint uValue = 0; uValue < 256; uValue++)
		{
			uint uHash = 0;
			for(uint uBit = 0; uBit < 8; uBit++)
			{
				if(uValue & (0x80 >> uBit))
				{
					ui64 uWindow = 0;
					for(uint uKey = 0; uKey < 5; uKey++)
					{
						uWindow = (uWindow << 8) | gFlowKey[uByte + uKey];
					}
					uHash ^= (uint)(uWindow >> (8 - uBit));
				}
			}
			gFlowTable[uByte][uValue] = uHash;
		}
	}
}

uint NetStack::FlowLane(uint uRemoteIp, uint uLocalIp, ushort uRemotePort, ushort uLocalPort)
{
	uint uHash = 0;
	for(uint uByte = 0; uByte < 4; uByte++)
	{
		uHash ^= gFlowTable[uByte][(uRemoteIp >> (uByte * 8)) & 0xFF] ^ gFlowTable[4 + uByte][(uLocalIp >> (uByte * 8)) & 0xFF];
	}
	uHash ^= gFlowTable[8][uRemotePort & 0xFF] ^ gFlowTable[9][uRemotePort >> 8];
	uHash ^= gFlowTable[10][uLocalPort & 0xFF] ^ gFlowTable[11][uLocalPort >> 8];
	return (uHash % NET_FLOWS) % uLanes;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//ARP: which MAC address belongs to an IP address in the local network.

//Returns false if it is not known. pMac can be NULL.
static bool FindArp(uint uAddress, byte *pMac)
{
	bool bFound = false;
	const uint uFlags = KLock_Acquire(&gArpLock);
	for(uint uEntry = 0; uEntry < ARP_ENTRIES && !bFound && uAddress; uEntry++)
	{
		if(gArp[uEntry].uIp == uAddress && Now() - gArp[uEntry].uTime < ARP_LIFETIME)
		{
			bFound = true;
			if(pMac)
			{
				memcpy(pMac, gArp[uEntry].uMac, 6);
			}
		}
	}
	KLock_Release(&gArpLock, uFlags);
	return bFound;
}

//The entry for an address that is not in the table: a free one, or else the oldest. With gArpLock.
static ARPENTRY *ReplaceArp(void)
{
	ARPENTRY *pOldest = &gArp[0];
	for(uint uEntry = 0; uEntry < ARP_ENTRIES; uEntry++)
	{
		if(!gArp[uEntry].uIp)
		{
			return &gArp[uEntry];
		}
		if(Now() - gArp[uEntry].uTime > Now() - pOldest->uTime)
		{
			pOldest = &gArp[uEntry];
		}
	}
	return pOldest;
}

//With bOnlyKnown, an address that is not in the table is not entered.
static void LearnArp(uint uAddress, const byte *pMac, bool bOnlyKnown)
{
	if(!uAddress || uAddress == IP_BROADCAST || (pMac[0] & 1))
	{
		return;
	}

	const uint uFlags = KLock_Acquire(&gArpLock);
	ARPENTRY *pEntry = NULL;
	for(uint uEntry = 0; uEntry < ARP_ENTRIES && !pEntry; uEntry++)
	{
		if(gArp[uEntry].uIp == uAddress)
		{
			pEntry = &gArp[uEntry];
		}
	}
	if(!pEntry && !bOnlyKnown)
	{
		pEntry = ReplaceArp();
	}
	if(pEntry)
	{
		pEntry->uIp = uAddress;
		memcpy(pEntry->uMac, pMac, 6);
		pEntry->uTime = Now();
	}
	KLock_Release(&gArpLock, uFlags);
}

static void SendArp(ushort uOperation, const byte *pToMac, uint uToIp)
{
	byte Frame[ETH_MIN_FRAME];
	memset(Frame, 0, sizeof(Frame));
	ARPPACKET *pArp = (ARPPACKET *)(Frame + sizeof(ETHHEADER));
	pArp->uHardware = Swap16(1);
	pArp->uProtocol = Swap16(ETHERTYPE_IP);
	pArp->uHardwareSize = 6;
	pArp->uProtocolSize = 4;
	pArp->uOperation = Swap16(uOperation);
	memcpy(pArp->uSenderMac, gpDevice->uMac, 6);
	pArp->uSenderIp = uIp;
	memcpy(pArp->uTargetMac, (uOperation == 1) ? (const byte *)"\0\0\0\0\0\0" : pToMac, 6);
	pArp->uTargetIp = uToIp;
	SendFrame(Frame, pToMac, ETHERTYPE_ARP, ETH_MIN_FRAME, 0);
}

static void ReceiveArp(const byte *pData, uint uBytes)
{
	const ARPPACKET *pArp = (const ARPPACKET *)pData;
	if(uBytes < sizeof(ARPPACKET) || pArp->uHardware != Swap16(1) || pArp->uProtocol != Swap16(ETHERTYPE_IP)
		|| pArp->uHardwareSize != 6 || pArp->uProtocolSize != 4)
	{
		return;
	}

	const ushort uOperation = Swap16(pArp->uOperation);
	if(uOperation == 1 && uIp && pArp->uTargetIp == uIp)
	{
		LearnArp(pArp->uSenderIp, pArp->uSenderMac, false); //It will talk to us, so we will answer it.
		SendArp(2, pArp->uSenderMac, pArp->uSenderIp);
	}
	else{
		LearnArp(pArp->uSenderIp, pArp->uSenderMac, uOperation != 2);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool IsBroadcast(uint uAddress)
{
	return uAddress == IP_BROADCAST || (uMask && uAddress == (uIp | ~uMask));
}

static bool IsLocal(uint uAddress)
{
	return uMask && !((uAddress ^ uIp) & uMask);
}

//The system that gets the packet: the destination in the local network, else the gateway. 0 if there is none.
static uint NextHop(uint uAddress)
{
	return IsLocal(uAddress) ? uAddress : uGateway;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Puts a frame for this system itself in the queue of the lane that it belongs to.
static bool SendToSelf(const byte *pFrame, uint uBytes, uint uLane)
{
	NETLANE *pLane = &Lanes[uLane];
	byte *pNew = pLane->pLoopFrames ? NULL : (byte *)malloc(LOOP_FRAMES * ETH_MAX_FRAME);
	const uint uFlags = Irq_Save();
	Spin_Acquire(&pLane->LoopLock);
	if(!pLane->pLoopFrames)
	{
		pLane->pLoopFrames = pNew;
		pNew = NULL;
	}
	const bool bFits = pLane->pLoopFrames && pLane->uLoopCount < LOOP_FRAMES && uBytes <= ETH_MAX_FRAME;
	if(bFits)
	{
		const uint uFrame = (pLane->uLoopFirst + pLane->uLoopCount) % LOOP_FRAMES;
		memcpy(pLane->pLoopFrames + uFrame * ETH_MAX_FRAME, pFrame, uBytes);
		pLane->uLoopBytes[uFrame] = uBytes;
		pLane->uLoopCount++;
	}
	Spin_Release(&pLane->LoopLock);
	Irq_Restore(uFlags);
	if(pNew) //Another CPU was quicker.
	{
		free(pNew);
	}
	if(bFits)
	{
		Scheduler::WakeAll(&pLane->Wake);
	}
	return bFits;
}

//The next frame of the queue. 0 if there is none.
static uint ReceiveFromSelf(NETLANE *pLane, byte *pOut)
{
	if(!*(volatile uint *)&pLane->uLoopCount)
	{
		return 0;
	}
	const uint uFlags = Irq_Save();
	Spin_Acquire(&pLane->LoopLock);
	const uint uBytes = pLane->uLoopBytes[pLane->uLoopFirst]; //Only this thread takes frames, so it is still there.
	memcpy(pOut, pLane->pLoopFrames + pLane->uLoopFirst * ETH_MAX_FRAME, uBytes);
	pLane->uLoopFirst = (pLane->uLoopFirst + 1) % LOOP_FRAMES;
	pLane->uLoopCount--;
	Spin_Release(&pLane->LoopLock);
	Irq_Restore(uFlags);
	return uBytes;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The lane that handles a packet of TCP to this system. The other protocols have none, their packets come to the first thread.
static uint LaneOfPacket(const IPHEADER *pIp)
{
	const TCPHEADER *pTcp = (const TCPHEADER *)((const byte *)pIp + (pIp->uVersionLength & 0x0F) * 4);
	return (pIp->uProtocol == IPPROTO_TCP) ? FlowLane(pIp->uFrom, pIp->uTo, pTcp->uFromPort, pTcp->uToPort) : 0;
}

bool NetStack::SendIp(byte *pFrame, uint uFrom, uint uTo, byte uProtocol, uint uDataBytes, uint uLane)
{
	byte uMac[6];
	memcpy(uMac, gBroadcastMac, 6);
	const bool bToSelf = IsSelf(uTo);
	if(!bToSelf && !IsBroadcast(uTo))
	{
		const uint uHop = NextHop(uTo);
		if(!FindArp(uHop, uMac))
		{
			if(uHop)
			{
				SendArp(1, gBroadcastMac, uHop);
			}
			return false;
		}
	}

	IPHEADER *pIp = (IPHEADER *)(pFrame + sizeof(ETHHEADER));
	pIp->uVersionLength = 0x45;
	pIp->uService = 0;
	pIp->uTotalLength = Swap16(sizeof(IPHEADER) + uDataBytes);
	pIp->uId = Swap16((ushort)AtomicAdd(&gIpId, 1));
	pIp->uFragment = Swap16(0x4000); //Don't fragment.
	pIp->uTtl = 64;
	pIp->uProtocol = uProtocol;
	pIp->uChecksum = 0;
	pIp->uFrom = uFrom;
	pIp->uTo = uTo;
	pIp->uChecksum = ChecksumEnd(ChecksumAdd(0, pIp, sizeof(IPHEADER)));

	if(bToSelf)
	{
		ETHHEADER *pEth = (ETHHEADER *)pFrame;
		memcpy(pEth->uTo, gpDevice->uMac, 6);
		memcpy(pEth->uFrom, gpDevice->uMac, 6);
		pEth->uType = Swap16(ETHERTYPE_IP);
		return SendToSelf(pFrame, IP_DATA_OFFSET + uDataBytes, LaneOfPacket(pIp));
	}
	SendFrame(pFrame, uMac, ETHERTYPE_IP, IP_DATA_OFFSET + uDataBytes, uLane);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool NetStack::Resolve(uint uAddress, uint uTimeout)
{
	if(IsBroadcast(uAddress) || IsSelf(uAddress))
	{
		return true;
	}
	const uint uHop = NextHop(uAddress);
	if(!uHop)
	{
		return false;
	}

	const uint uStart = Now();
	uint uAsked = 0;
	for(uint uTry = 0; ; uTry++)
	{
		if(FindArp(uHop, NULL))
		{
			return true;
		}
		if(uTry == 0 || Now() - uAsked >= 1000)
		{
			SendArp(1, gBroadcastMac, uHop);
			uAsked = Now();
		}
		if(!WaitPoll(uStart, uTimeout))
		{
			return false;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//ICMP: answers pings, and receives the answers to ours.

static void ReceiveIcmp(const IPHEADER *pIp, const byte *pData, uint uBytes)
{
	if(uBytes < sizeof(ICMPHEADER) || ChecksumEnd(ChecksumAdd(0, pData, uBytes)) != 0)
	{
		return;
	}
	const ICMPHEADER *pIcmp = (const ICMPHEADER *)pData;

	if(pIcmp->uType == 8 && pIcmp->uCode == 0 && IsSelf(pIp->uTo) && uBytes <= IP_MAX_DATA)
	{
		byte *pReply = gTxFrame + IP_DATA_OFFSET;
		memcpy(pReply, pData, uBytes);
		ICMPHEADER *pHeader = (ICMPHEADER *)pReply;
		pHeader->uType = 0;
		pHeader->uChecksum = 0;
		pHeader->uChecksum = ChecksumEnd(ChecksumAdd(0, pReply, uBytes));
		SendIp(gTxFrame, pIp->uTo, pIp->uFrom, IPPROTO_ICMP, uBytes, 0);
	}
	else if(pIcmp->uType == 0 && pIcmp->uId == Swap16(PING_ID) && pIcmp->uSequence == Swap16(gPingSequence) && !gPingReplied)
	{
		gPingReplied = true;
		gPingTime = GetTickCount();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool NetStack::SendUdp(uint uFrom, uint uTo, ushort uFromPort, ushort uToPort, uint uBytes)
{
	UDPHEADER *pUdp = (UDPHEADER *)(gTxFrame + IP_DATA_OFFSET);
	const uint uLength = sizeof(UDPHEADER) + uBytes;
	pUdp->uFromPort = Swap16(uFromPort);
	pUdp->uToPort = Swap16(uToPort);
	pUdp->uLength = Swap16(uLength);
	pUdp->uChecksum = 0;

	uint uSum = ChecksumAdd(0, &uFrom, 4);
	uSum = ChecksumAdd(uSum, &uTo, 4);
	uSum += IPPROTO_UDP + uLength;
	const ushort uChecksum = ChecksumEnd(ChecksumAdd(uSum, pUdp, uLength));
	pUdp->uChecksum = uChecksum ? uChecksum : 0xFFFF; //0 means "no checksum".

	return SendIp(gTxFrame, uFrom, uTo, IPPROTO_UDP, uLength, 0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//DHCP: gets an address, the mask, the gateway and the DNS server.

static void SendDhcp(byte uType)
{
	DHCPPACKET *pDhcp = (DHCPPACKET *)(gTxFrame + IP_DATA_OFFSET + sizeof(UDPHEADER));
	memset(pDhcp, 0, sizeof(DHCPPACKET));
	pDhcp->uOperation = 1;
	pDhcp->uHardware = 1;
	pDhcp->uHardwareSize = 6;
	pDhcp->uTransaction = gDhcpTransaction;
	pDhcp->uFlags = Swap16(0x8000); //Answer with broadcasts, we can not receive anything else without an address.
	memcpy(pDhcp->uClientMac, gpDevice->uMac, 6);
	pDhcp->uMagic = Swap32(DHCP_MAGIC);

	byte *pOption = pDhcp->uOptions;
	*pOption++ = 53; *pOption++ = 1; *pOption++ = uType;
	if(uType == DHCP_REQUEST)
	{
		*pOption++ = 50; *pOption++ = 4; memcpy(pOption, &gDhcpOffer, 4); pOption += 4;
		if(gDhcpServer)
		{
			*pOption++ = 54; *pOption++ = 4; memcpy(pOption, &gDhcpServer, 4); pOption += 4;
		}
	}
	*pOption++ = 55; *pOption++ = 3; *pOption++ = 1; *pOption++ = 3; *pOption++ = 6; //Mask, gateway and DNS.
	*pOption++ = 12; *pOption++ = 7; memcpy(pOption, "TightOS", 7); pOption += 7; //Our name.
	*pOption++ = 255;

	//DHCP always comes from 0.0.0.0, also when it renews.
	SendUdp(0, IP_BROADCAST, DHCP_CLIENT_PORT, DHCP_SERVER_PORT, sizeof(DHCPPACKET));
	gDhcpTime = Now();
}

static void StartDhcp(void)
{
	gDhcpTransaction = (GetTickCount() * 2654435761u) ^ ((uint)gpDevice->uMac[5] << 24);
	gDhcpState = DHCPSTATE_DISCOVER;
	gDhcpServer = 0;
	SendDhcp(DHCP_DISCOVER);
}

static void ReceiveDhcp(const byte *pData, uint uBytes)
{
	const DHCPPACKET *pDhcp = (const DHCPPACKET *)pData;
	const uint uFixed = sizeof(DHCPPACKET) - sizeof(pDhcp->uOptions);
	if(uBytes < uFixed || pDhcp->uOperation != 2 || pDhcp->uTransaction != gDhcpTransaction
		|| pDhcp->uMagic != Swap32(DHCP_MAGIC) || memcmp((void *)pDhcp->uClientMac, gpDevice->uMac, 6))
	{
		return;
	}

	byte uType = 0;
	uint uNewMask = 0, uRouter = 0, uServer = 0, uLease = 0;
	uint uNameServers[NET_DNS_SERVERS];
	memset(uNameServers, 0, sizeof(uNameServers));
	const byte *pOption = pData + uFixed;
	const byte *pEnd = pData + uBytes;
	while(pOption < pEnd && *pOption != 255)
	{
		if(*pOption == 0)
		{
			pOption++;
			continue;
		}
		if(pOption + 2 > pEnd || pOption + 2 + pOption[1] > pEnd)
		{
			break;
		}
		const byte uLength = pOption[1];
		const byte *pValue = pOption + 2;
		switch(pOption[0])
		{
			case 53: if(uLength >= 1) uType = pValue[0]; break;
			case 1:  if(uLength >= 4) memcpy(&uNewMask, pValue, 4); break;
			case 3:  if(uLength >= 4) memcpy(&uRouter, pValue, 4); break;
			case 6:  memcpy(uNameServers, pValue, (uLength < sizeof(uNameServers)) ? uLength & ~3u : sizeof(uNameServers)); break;
			case 54: if(uLength >= 4) memcpy(&uServer, pValue, 4); break;
			case 51: if(uLength >= 4) { memcpy(&uLease, pValue, 4); uLease = Swap32(uLease); } break;
		}
		pOption += 2 + uLength;
	}

	if(uType == DHCP_OFFER && gDhcpState == DHCPSTATE_DISCOVER)
	{
		gDhcpOffer = pDhcp->uYourIp;
		gDhcpServer = uServer;
		gDhcpState = DHCPSTATE_REQUEST;
		SendDhcp(DHCP_REQUEST);
	}
	else if(uType == DHCP_ACK && gDhcpState == DHCPSTATE_REQUEST)
	{
		const bool bChanged = (uIp != pDhcp->uYourIp);
		uIp = pDhcp->uYourIp;
		uMask = uNewMask ? uNewMask : 0x00FFFFFFu;
		uGateway = uRouter;
		if(!gOwnDns)
		{
			memcpy(uDns, uNameServers, sizeof(uNameServers));
		}
		gDhcpLease = (uLease && uLease < DHCP_MAX_LEASE) ? uLease : DHCP_MAX_LEASE;
		gDhcpState = DHCPSTATE_BOUND;
		gDhcpTime = Now();
		if(bChanged)
		{
			char sIp[16], sGateway[16];
			FormatIp(sIp, uIp);
			FormatIp(sGateway, uGateway);
			Serial->Log("Network: DHCP gave %s, gateway %s", sIp, sGateway);
		}
	}
	else if(uType == DHCP_NAK && gDhcpState == DHCPSTATE_REQUEST)
	{
		uIp = 0;
		StartDhcp();
	}
}

static void DhcpTimers(void)
{
	if((gDhcpState == DHCPSTATE_DISCOVER || gDhcpState == DHCPSTATE_REQUEST) && Now() - gDhcpTime >= DHCP_RETRY)
	{
		if(uIp && gDhcpState == DHCPSTATE_REQUEST && Now() - gDhcpTime < 30000)
		{
			SendDhcp(DHCP_REQUEST); //Renewing, the address works meanwhile.
		}
		else{
			StartDhcp();
		}
	}
	else if(gDhcpState == DHCPSTATE_BOUND && (Now() - gDhcpTime) / 1000 >= gDhcpLease / 2)
	{
		gDhcpOffer = uIp;
		gDhcpState = DHCPSTATE_REQUEST;
		SendDhcp(DHCP_REQUEST);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//DNS: the address of a name.

static const byte *SkipName(const byte *pName, const byte *pEnd)
{
	while(pName < pEnd)
	{
		if(*pName == 0)
		{
			return pName + 1;
		}
		if((*pName & 0xC0) == 0xC0)
		{
			return pName + 2; //A pointer to the rest of the name, elsewhere in the packet.
		}
		pName += *pName + 1;
	}
	return NULL;
}

static void ReceiveDns(const byte *pData, uint uBytes)
{
	const DNSHEADER *pDns = (const DNSHEADER *)pData;
	if(uBytes < sizeof(DNSHEADER) || gDnsDone || pDns->uId != Swap16(gDnsId) || !(Swap16(pDns->uFlags) & 0x8000))
	{
		return;
	}
	gDnsDone = true; //Also when it has no address: the name does not exist.
	const uint uError = Swap16(pDns->uFlags) & 0x000F;
	if(uError)
	{
		gDnsFailed = (uError != DNS_NO_SUCH_NAME);
		return;
	}

	const byte *pEnd = pData + uBytes;
	const byte *pRecord = pData + sizeof(DNSHEADER);
	for(uint uQuestion = Swap16(pDns->uQuestions); uQuestion > 0 && pRecord; uQuestion--)
	{
		pRecord = SkipName(pRecord, pEnd);
		pRecord = pRecord ? pRecord + 4 : NULL;
	}
	for(uint uAnswer = Swap16(pDns->uAnswers); uAnswer > 0 && pRecord; uAnswer--)
	{
		pRecord = SkipName(pRecord, pEnd);
		if(!pRecord || pRecord + 10 > pEnd)
		{
			return;
		}
		const uint uType = (pRecord[0] << 8) | pRecord[1];
		const uint uClass = (pRecord[2] << 8) | pRecord[3];
		const uint uLength = (pRecord[8] << 8) | pRecord[9];
		pRecord += 10;
		if(pRecord + uLength > pEnd)
		{
			return;
		}
		if(uType == 1 && uClass == 1 && uLength == 4) //An IPv4 address. Other answers, like aliases, come before it.
		{
			memcpy(&gDnsResult, pRecord, 4);
			return;
		}
		pRecord += uLength;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void ReceiveUdp(const IPHEADER *pIp, const byte *pData, uint uBytes)
{
	const UDPHEADER *pUdp = (const UDPHEADER *)pData;
	if(uBytes < sizeof(UDPHEADER) || Swap16(pUdp->uLength) > uBytes || Swap16(pUdp->uLength) < sizeof(UDPHEADER))
	{
		return;
	}
	const ushort uToPort = Swap16(pUdp->uToPort);
	const ushort uFromPort = Swap16(pUdp->uFromPort);
	pData += sizeof(UDPHEADER);
	uBytes = Swap16(pUdp->uLength) - sizeof(UDPHEADER);

	if(uToPort == DHCP_CLIENT_PORT && uFromPort == DHCP_SERVER_PORT)
	{
		ReceiveDhcp(pData, uBytes);
	}
	else if(uToPort == gDnsPort && uFromPort == DNS_PORT && pIp->uFrom == gDnsServer)
	{
		ReceiveDns(pData, uBytes);
	}
	else{
		ReceiveUdpSocket(pIp->uFrom, uFromPort, uToPort, pData, uBytes);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Which lock the thread of a lane has while it takes frames. It keeps the lock for the next frame, which mostly needs the same one.
typedef struct _tag_Held {
	MUTEX *pLock;				//NULL if it has none.
	NETLANE *pLane;				//NULL for gNetworkLock.
	bool bOther;				//Something that is not TCP was handled.
} HELD;

static void Release(HELD *pHeld)
{
	if(pHeld->pLane)
	{
		WakeTouched(pHeld->pLane);
	}
	if(pHeld->pLock)
	{
		Scheduler::Unlock(pHeld->pLock);
	}
	pHeld->pLock = NULL;
	pHeld->pLane = NULL;
}

//Gives back the lock that it has and takes the one of pLane, or gNetworkLock for NULL. If it is another one.
static void Hold(HELD *pHeld, NETLANE *pLane)
{
	MUTEX *pLock = pLane ? &pLane->Lock : &gNetworkLock;
	pHeld->bOther = pHeld->bOther || !pLane;
	if(pHeld->pLock != pLock)
	{
		Release(pHeld);
		Scheduler::Lock(pLock);
		pHeld->pLock = pLock;
		pHeld->pLane = pLane;
	}
}

//bSelf: this system has sent it to itself.
static void ReceiveIp(NETLANE *pLane, HELD *pHeld, const byte *pFrame, const byte *pData, uint uBytes, bool bSelf)
{
	const IPHEADER *pIp = (const IPHEADER *)pData;
	if(uBytes < sizeof(IPHEADER) || (pIp->uVersionLength >> 4) != 4)
	{
		return;
	}
	const uint uHeader = (pIp->uVersionLength & 0x0F) * 4;
	const uint uTotal = Swap16(pIp->uTotalLength);
	if(uHeader < sizeof(IPHEADER) || uTotal < uHeader || uTotal > uBytes
		|| ChecksumEnd(ChecksumAdd(0, pIp, uHeader)) != 0
		|| (Swap16(pIp->uFragment) & 0x3FFF)) //A fragment.
	{
		return;
	}
	const uint uOwn = uIp;
	const bool bLoopback = IsLoopback(pIp->uTo) || IsLoopback(pIp->uFrom);
	if(bLoopback && !bSelf)
	{
		return; //Somebody wants to look like this system.
	}
	//Without an address, everything could be the answer of DHCP.
	if(!bLoopback && uOwn && pIp->uTo != uOwn && !IsBroadcast(pIp->uTo))
	{
		return;
	}

	if(IsLocal(pIp->uFrom) && (pIp->uFrom != pLane->uFreshIp || Now() - pLane->uFreshTime >= 1000))
	{
		LearnArp(pIp->uFrom, ((const ETHHEADER *)pFrame)->uFrom, true); //Keeps it fresh.
		pLane->uFreshIp = pIp->uFrom;
		pLane->uFreshTime = Now();
	}

	if(pIp->uProtocol == IPPROTO_TCP)
	{
		if(IsSelf(pIp->uTo) && uTotal - uHeader >= sizeof(TCPHEADER))
		{
			NETLANE *pOwner = &Lanes[LaneOfPacket(pIp)];
			pLane->uForeign += (pOwner != pLane) ? 1 : 0;
			Hold(pHeld, pOwner);
			ReceiveTcp(pOwner, pIp, pData + uHeader, uTotal - uHeader);
		}
		return;
	}
	Hold(pHeld, NULL);
	switch(pIp->uProtocol)
	{
		case IPPROTO_ICMP: ReceiveIcmp(pIp, pData + uHeader, uTotal - uHeader); break;
		case IPPROTO_UDP:  ReceiveUdp(pIp, pData + uHeader, uTotal - uHeader); break;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void Timers(NETLANE *pLane)
{
	if(Now() - pLane->uLastTimers >= 10) //The timers count in seconds, more often is not needed.
	{
		pLane->uLastTimers = Now();
		if(pLane->uIndex == 0)
		{
			MutexGuard Guard(&gNetworkLock);
			DhcpTimers();
		}
		LaneGuard Guard(pLane);
		TcpTimers(pLane);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool HasQueue(const NETLANE *pLane)
{
	return pLane->uIndex == 0 || pLane->uIndex < gpDevice->uQueues;
}

//Handles one received frame. Returns false if there was none.
static bool Poll(NETLANE *pLane, HELD *pHeld)
{
	uint uBytes = ReceiveFromSelf(pLane, pLane->RxFrame);
	const bool bSelf = uBytes != 0;
	if(!bSelf)
	{
		if(HasQueue(pLane))
		{
			DeviceGuard Guard;
			uBytes = gpDevice->Receive(pLane->RxFrame, pLane->uIndex);
		}
		if(uBytes < sizeof(ETHHEADER))
		{
			return false;
		}
		(void)AtomicAdd(&gFramesIn, 1);
		pLane->uFrames++;
	}

	const ETHHEADER *pEth = (const ETHHEADER *)pLane->RxFrame;
	const ushort uType = Swap16(pEth->uType);
	if(uType == ETHERTYPE_ARP)
	{
		Hold(pHeld, NULL);
		ReceiveArp(pLane->RxFrame + sizeof(ETHHEADER), uBytes - sizeof(ETHHEADER));
	}
	else if(uType == ETHERTYPE_IP)
	{
		ReceiveIp(pLane, pHeld, pLane->RxFrame, pLane->RxFrame + sizeof(ETHHEADER), uBytes - sizeof(ETHHEADER), bSelf);
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool MustEnd(void)
{
	return KBD->KillCommand() || CurrentProcess()->bKilled;
}

bool NetStack::WaitSeen(WAITQUEUE *pQueue, uint uSeen, uint uStart, uint uTimeout)
{
	const uint uPassed = Now() - uStart;
	if(MustEnd() || uPassed >= uTimeout)
	{
		return false;
	}
	(void)Scheduler::Wait(pQueue, uSeen, uTimeout - uPassed, true);
	return !MustEnd() && Now() - uStart < uTimeout;
}

void NetStack::WakePollers(void)
{
	if(gPollers)
	{
		Scheduler::WakeAll(&gPollQueue);
	}
}

uint Network::Poll(NETPOLL *pItems, uint uCount, uint uTimeout, uint uProcess)
{
	(void)AtomicAdd(&gPollers, 1); //Before the first look, so that nothing that changes after it is missed.
	const uint uStart = Now();
	uint uReady = 0;
	for(;;)
	{
		const uint uSeen = gPollQueue.uGeneration;
		for(uint uItem = 0; uItem < uCount; uItem++)
		{
			uint uEvents;
			if(pItems[uItem].uHandle >= UDP_HANDLE_BASE)
			{
				MutexGuard Guard(&gNetworkLock);
				uEvents = UdpEvents(pItems[uItem].uHandle, uProcess);
			}
			else{
				uEvents = NetStack::TcpEvents(pItems[uItem].uHandle, uProcess);
			}
			pItems[uItem].uReady = (ushort)(uEvents & (pItems[uItem].uWanted | NETPOLL_ERROR | NETPOLL_HANGUP | NETPOLL_INVALID));
			uReady += pItems[uItem].uReady ? 1 : 0;
		}
		if(uReady || !NetStack::WaitSeen(&gPollQueue, uSeen, uStart, uTimeout))
		{
			break;
		}
	}
	(void)AtomicAdd(&gPollers, (uint)-1);
	return uReady;
}

bool NetStack::WaitPoll(uint uStart, uint uTimeout)
{
	//The caller has had the lock since it checked what it waits for, and the threads need the lock to change it. So reading
	//	the generation before the lock is given back can not miss its wake.
	const uint uSeen = gEvent.uGeneration;
	Scheduler::Unlock(&gNetworkLock);
	const bool bResult = WaitSeen(&gEvent, uSeen, uStart, uTimeout);
	Scheduler::Lock(&gNetworkLock);
	return bResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static volatile bool gLineMasked; //The line of gCard, by IRQ_Mask().

//The interrupt of the card only wakes the thread of the lane, which takes the frames. The card may not interrupt again until the thread has
//	taken everything. It is told that itself, and its line is not masked: when the input of the I/O APIC is masked at the end of a level
//	triggered interrupt, Hyper-V does not see that end, and never delivers another one. It runs on any CPU and without the kernel lock: the card
//	is silent before the wake, so the thread always turns it on again after that.
void Network::Interrupt(const NETDEVICE *pDevice, uint uQueue)
{
	if(pDevice->DisableInterrupts)
	{
		pDevice->DisableInterrupts(uQueue);
	}
	else if(!pDevice->bOwnInterrupts)
	{
		gLineMasked = true;
		IRQ_Mask(pDevice->uIrq, true);
	}
	if(pDevice == gpDevice)
	{
		Lanes[uQueue].uInterrupts++;
		Scheduler::WakeAll(&Lanes[uQueue].Wake);
	}
}

static void NetworkIrq(struct regs *r)
{
	Network::Interrupt(&gCard, 0);
}

//On a line that others may use. Only the driver of a card could say if that has interrupted, but there were frames after the last time if it was.
static bool NetworkShared(void)
{
	static uint uLastFrames;
	const uint uFrames = gFramesIn;
	const bool bFrames = (uFrames != uLastFrames);
	uLastFrames = uFrames;
	Network::Interrupt(&gCard, 0);
	return bFrames;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define NET_WAIT_INTERRUPT	100		//Milliseconds between looks without an interrupt, for the timers and lost interrupts.
#define NET_WAIT_POLLING	5		//For a card without interrupts.
#define NET_MAX_SILENT		10		//Times in a row that frames were there without an interrupt.
#define NET_BATCH			64		//Frames that a thread handles before it lets others have the lock and the CPU.

//From now on, the card is asked every NET_WAIT_POLLING milliseconds.
static void StartPolling(void)
{
	gPolling = true;
	gCardPolling = gCardPolling || gpDevice == &gCard;
	if(!gpDevice->bOwnInterrupts && gpDevice->DisableInterrupts)
	{
		gpDevice->DisableInterrupts(0); //Not the line, others may use it.
	}
	else if(!gpDevice->bOwnInterrupts)
	{
		IRQ_Mask(gpDevice->uIrq, true);
	}
}

//Looks if the interrupts still come. uFrames is how many frames of the card were there.
static void CheckInterrupts(NETLANE *pLane, uint uFrames)
{
	const uint uNow = pLane->uInterrupts;
	const bool bSame = (uNow == pLane->uLastInterrupts);

	//Everything still works when the interrupts stop, only much slower. Some may have come from another device on the same line.
	pLane->uSilent = (uFrames > 0 && uNow > 0 && bSame) ? pLane->uSilent + 1 : !bSame ? 0 : pLane->uSilent;
	pLane->uLastInterrupts = uNow;
	if(pLane->uSilent == NET_MAX_SILENT && !gPolling)
	{
		Serial->Log("Network: the interrupts do not arrive anymore, polling instead.");
		StartPolling();
	}

	if(gPolling || uFrames == 0 || uNow > 0 || ++pLane->uMissed < 3)
	{
		return;
	}
	if(!gpDevice->bOwnInterrupts && IoApic::IsRouted(gpDevice->uIrq))
	{
		//Not from the I/O APIC: it may be wired to another input than the IRQ says. The PIC gets its turn.
		Serial->Log("Network: IRQ %d never came from the I/O APIC, the PIC takes it.", gpDevice->uIrq);
		Bkl::Enter();
		IoApic::Unroute(gpDevice->uIrq);
		Bkl::Leave();
		pLane->uMissed = 0;
	}
	else{
		Serial->Log("Network: the interrupt never came, polling instead.");
		StartPolling();
	}
}

static void AllowInterrupts(const NETLANE *pLane)
{
	if(gLineMasked && pLane->uIndex == 0 && gpDevice == &gCard)
	{
		gLineMasked = false;
		IRQ_Mask(gpDevice->uIrq, false);
	}
	if(gpDevice->EnableInterrupts)
	{
		DeviceGuard Guard;
		gpDevice->EnableInterrupts(pLane->uIndex);
	}
}

static void LaneThread(void *pArgument)
{
	NETLANE *pLane = (NETLANE *)pArgument;
	(void)Bkl::ReleaseAll(); //The locks of the network are enough.
	for(;;)
	{
		const uint uSeen = pLane->Wake.uGeneration;
		Scheduler::Lock(&pLane->DeviceLock);
		if(gpDevice->Acknowledge && pLane->uIndex == 0)
		{
			DeviceGuard Guard;
			gpDevice->Acknowledge(); //Before taking the frames: a frame that comes after this interrupts again.
		}

		HELD Held = { NULL, NULL, false };
		const uint uBefore = pLane->uFrames;
		uint uHandled = 0;
		while(uHandled < NET_BATCH && Poll(pLane, &Held))
		{
			uHandled++;
		}
		Release(&Held);
		if(Held.bOther)
		{
			Scheduler::WakeAll(&gEvent);
		}
		Timers(pLane);
		if(uHandled == NET_BATCH) //There can be more, and the interrupt is still off.
		{
			Scheduler::Unlock(&pLane->DeviceLock);
			Scheduler::GiveWay();
			continue;
		}

		if(HasQueue(pLane))
		{
			if(!gPolling)
			{
				AllowInterrupts(pLane);
			}
			CheckInterrupts(pLane, pLane->uFrames - uBefore); //Of the card.
		}
		Scheduler::Unlock(&pLane->DeviceLock);
		(void)Scheduler::Wait(&pLane->Wake, uSeen, (gPolling && HasQueue(pLane)) ? NET_WAIT_POLLING : NET_WAIT_INTERRUPT, false);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Network::LockAll(void)
{
	Scheduler::Lock(&gNetworkLock);
	for(uint uLane = 0; uLane < uLanes; uLane++)
	{
		Scheduler::Lock(&Lanes[uLane].Lock);
	}
}

void Network::UnlockAll(void)
{
	for(uint uLane = uLanes; uLane-- > 0;)
	{
		Scheduler::Unlock(&Lanes[uLane].Lock);
	}
	Scheduler::Unlock(&gNetworkLock);
}

void Network::DumpStats(void)
{
	for(uint uLane = 0; uLane < uLanes && HaveDevice(); uLane++)
	{
		const NETLANE *pLane = &Lanes[uLane];
		Serial->Log("Network lane %u: %u frames, %u of them for another lane, %u interrupts. Threads waited %u times for its lock, %llu us together.",
			uLane, pLane->uFrames, pLane->uForeign, pLane->uInterrupts, pLane->Lock.uWaits, pLane->Lock.uWaited);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The rest of the kernel.

//Uses a fixed address, or starts DHCP when uIp is 0. Does not wait.
static void SetAddress(const SYSNETINFO *pIn)
{
	const uint uFlags = KLock_Acquire(&gArpLock);
	memset(gArp, 0, sizeof(gArp));
	KLock_Release(&gArpLock, uFlags);
	memcpy(uDns, pIn->uDns, sizeof(uDns));
	gOwnDns = (uDns[0] != 0);
	uIp = pIn->uIp;
	uGateway = uIp ? pIn->uGateway : 0;
	if(uIp)
	{
		gDhcpState = DHCPSTATE_OFF;
		uMask = pIn->uMask ? pIn->uMask : 0x00FFFFFFu;
		char sIp[16], sGateway[16];
		FormatIp(sIp, uIp);
		FormatIp(sGateway, uGateway);
		Serial->Log("Network: fixed address %s, gateway %s", sIp, sGateway);
	}
	else{
		uMask = 0;
		StartDhcp();
	}
}

//Reads System\Network.yaml. Without it, or when something in it is wrong, pOut is for DHCP.
static void ReadSettings(SYSNETINFO *pOut)
{
	memset(pOut, 0, sizeof(SYSNETINFO));
	MutexGuard Guard(&gStorageLock);
	SYSFILEINFO File;
	if(!Files->GetFileInfo(NETWORK_SETTINGS_FILE, &File))
	{
		return;
	}
	NETWORKSETTINGS Settings;
	memset(&Settings, 0, sizeof(Settings));
	Settings.sError = "the file could not be read";
	char *sText = (File.uSize <= NETWORK_SETTINGS_SIZE) ? (char *)calloc(File.uSize + 4, 1) : NULL;
	const uint uHandle = sText ? Files->OpenFile(NETWORK_SETTINGS_FILE, FILE_READ) : 0;
	if(uHandle)
	{
		if(Files->ReadFile(uHandle, sText, (uint)File.uSize) == File.uSize)
		{
			(void)ParseNetworkSettings(sText, &Settings);
		}
		Files->CloseFile(uHandle);
	}
	free(sText);
	if(Settings.sError)
	{
		snprintf(gSettingsError, sizeof(gSettingsError), "%s, line %u: %s. DHCP is used.", NETWORK_SETTINGS_FILE,
			Settings.uErrorLine, Settings.sError);
		Serial->Log("Network: %s", gSettingsError);
	}
	*pOut = Settings.Info;
}

const char *Network::SettingsError(void)
{
	return gSettingsError;
}

//The connections, and the threads that handle their packets. They do not run yet.
static bool MakeThreads(BootStatusMsg bootStatusMsg)
{
	bool bThreads = InitializeTcp();
	for(uint uLane = 0; uLane < uLanes && bThreads; uLane++)
	{
		Lanes[uLane].pThread = Scheduler::CreateThread("Network", LaneThread, &Lanes[uLane], 32768, NULL, NULL, false);
		bThreads = (Lanes[uLane].pThread != NULL);
	}
	if(!bThreads)
	{
		bootStatusMsg(BMS_FAIL, "Could not start the network threads.");
		Serial->Log("Network: could not start the network threads.");
	}
	return bThreads;
}

static void StartThreads(void)
{
	for(uint uLane = 0; uLane < uLanes; uLane++)
	{
		Scheduler::StartThread(Lanes[uLane].pThread);
	}
}

//The card of a system without one: nothing comes, and nothing can be sent.
static bool NoCardSend(const byte *pFrame, uint uLength, uint uQueue)
{
	return false;
}

static uint NoCardReceive(byte *pOut, uint uQueue)
{
	return 0;
}

//Processes can still connect to 127.0.0.1, which is this system. See AddAdapter() for what can come later.
static bool StartWithoutCard(BootStatusMsg bootStatusMsg)
{
	memset(&gCard, 0, sizeof(gCard)); //A driver that found nothing can have left something there.
	gCard.sName = "None";
	gCard.uIrq = NO_IRQ;
	gCard.uQueues = 1;
	gCard.Send = NoCardSend;
	gCard.Receive = NoCardReceive;
	InitializeUdp();
	gIpId = GetTickCount();
	ReadSettings(&gSettings); //An adapter can come later.
	if(!MakeThreads(bootStatusMsg))
	{
		return false;
	}
	StartThreads();
	return true;
}

//The network with the card that has a cable, or without one.
static bool StartCard(BootStatusMsg bootStatusMsg)
{
    char sText[255];

	DRIVERSTART Start;
	memset(&Start, 0, sizeof(Start));
	memset(&gCard, 0, sizeof(gCard));
	Start.pNetwork = &gCard;
	uLanes = (Scheduler::CpuCount() < NET_MAX_LANES) ? Scheduler::CpuCount() : NET_MAX_LANES;
	for(uint uLane = 0; uLane < uLanes; uLane++)
	{
		Lanes[uLane].uIndex = uLane;
	}
	KLock_Init(&gArpLock, "network addresses", LOCK_RANK_NETWORK);
	MakeFlowTable();
	gHaveCard = DriverLoader::Start(DRIVERKIND_NETWORK, &Start);
	if(!gHaveCard)
	{
		PCIDEVICE Card;
		if(PCI::FindClass(0x02, 0x00, &Card)) //Ethernet.
		{
			snprintf(sText, sizeof(sText), "Network: no driver works with the card %04x:%04x.", Card.uVendor, Card.uDeviceId);
			bootStatusMsg(BMS_VERBOSE, sText);
			Serial->Log("%s", sText);
		}
		else{
			Serial->Log("Network: no network card was found.");
		}
		return StartWithoutCard(bootStatusMsg); //This is NOT an error.
	}

	const byte *pMac = gCard.uMac;

	char sPort[24] = "";
	if(gCard.uIOBase)
	{
		snprintf(sPort, sizeof(sPort), " at port 0x%x", gCard.uIOBase);
	}
	snprintf(sText, sizeof(sText), "Network: %s%s, MAC %02x:%02x:%02x:%02x:%02x:%02x",
	    gCard.sName, sPort, pMac[0], pMac[1], pMac[2], pMac[3], pMac[4], pMac[5]);

    bootStatusMsg(BMS_VERBOSE, sText);
	Serial->Log("%s", sText);

	InitializeUdp();
	gIpId = GetTickCount();
	ReadSettings(&gSettings);

	if(*Network::SettingsError())
	{
        bootStatusMsg(BMS_FAIL, Network::SettingsError());
	}

	gCardPolling = !gCard.bOwnInterrupts && (gCard.uIrq == NO_IRQ || gCard.uIrq < 3 || gCard.uIrq > 15 || IRQ_InUse(gCard.uIrq));
	gPolling = gCardPolling;
	if(!MakeThreads(bootStatusMsg))
	{
		gHaveCard = false;
		return false;
	}
	if(gPolling)
	{
	    snprintf(sText, sizeof(sText), "Network: no usable interrupt, polling every %d ms.", NET_WAIT_POLLING);
        bootStatusMsg(BMS_FAIL, sText);
        Serial->Log("Network: no usable interrupt, polling every %d ms.", NET_WAIT_POLLING);
	}
	else if(!gCard.bOwnInterrupts) //The others are allowed by the threads.
	{
        snprintf(sText, sizeof(sText), "IRQ %d.", gCard.uIrq);
        bootStatusMsg(BMS_VERBOSE, sText);

		Serial->Log("Network: IRQ %d.", gCard.uIrq);
		gLineMasked = true; //Until the thread runs.
		IRQ_Mask(gCard.uIrq, true);
		if(!gCard.DisableInterrupts || !IRQ_InstallPci(bootStatusMsg, gCard.uIrq, "Network", NetworkShared))
		{
			//This card can only be silent when its whole line is, so nothing else can use that.
			IRQ_Install_Handler(gCard.uIrq, "Network", NetworkIrq, false);
			(void)IoApic::Route(bootStatusMsg, gCard.uIrq, false, true); //PCI: level, active low. The PIC if that fails.
		}
		if(gCard.EnableInterrupts)
		{
			if(gCard.Acknowledge)
			{
				gCard.Acknowledge(); //What came before.
			}
			gCard.EnableInterrupts(0);
		}
	}

	SetAddress(&gSettings); //The answers of DHCP come while the system starts.
	StartThreads();
	return true;
}

bool Network::Initialize(BootStatusMsg bootStatusMsg)
{
	Wifi::Initialize();
	if(!StartCard(bootStatusMsg))
	{
		return false;
	}
	DriverLoader::StartWifi(bootStatusMsg);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Makes a device silent that is not used anymore. AllowInterrupts() makes the next one speak.
static void SilenceCard(void)
{
	if(!gHaveCard || gCardPolling)
	{
		return;
	}
	for(uint uQueue = 0; uQueue < uLanes && (uQueue == 0 || uQueue < gCard.uQueues); uQueue++)
	{
		if(gCard.DisableInterrupts)
		{
			gCard.DisableInterrupts(uQueue);
		}
		else if(!gCard.bOwnInterrupts && uQueue == 0)
		{
			gLineMasked = true;
			IRQ_Mask(gCard.uIrq, true);
		}
	}
}

//What the card has received while another device was used. Those who sent that have given up by now.
static void DropOldFrames(void)
{
	DeviceGuard Guard;
	if(gCard.Acknowledge)
	{
		gCard.Acknowledge();
	}
	for(uint uQueue = 0; uQueue < uLanes && (uQueue == 0 || uQueue < gCard.uQueues); uQueue++)
	{
		for(uint uFrame = 0; uFrame < 4096 && gCard.Receive(Lanes[0].RxFrame, uQueue); uFrame++)
		{
		}
	}
}

//From now on, the network is this device. Waits until nobody uses the one before anymore.
static void UseDevice(NETDEVICE *pNew)
{
	for(uint uLane = 0; uLane < uLanes; uLane++)
	{
		Scheduler::Lock(&Lanes[uLane].DeviceLock);
	}
	Network::LockAll();
	if(gpDevice == &gCard)
	{
		SilenceCard();
	}
	gpDevice = pNew;
	gPolling = (pNew == &gCard) && gCardPolling;
	if(pNew == &gCard)
	{
		DropOldFrames();
	}
	for(uint uLane = 0; uLane < uLanes; uLane++)
	{
		Lanes[uLane].uInterrupts = 0;
		Lanes[uLane].uLastInterrupts = 0;
		Lanes[uLane].uMissed = 0;
		Lanes[uLane].uSilent = 0;
	}
	Network::UnlockAll();
	for(uint uLane = uLanes; uLane-- > 0;)
	{
		Scheduler::Unlock(&Lanes[uLane].DeviceLock);
		Scheduler::WakeAll(&Lanes[uLane].Wake);
	}
}

//The device that should be used: an adapter with a cable, as someone has plugged it in to use it. Then a wireless one with a connection, then the card, whose
//	driver does not say whether it has a cable, and then an adapter without one.
static NETDEVICE *BestDevice(void)
{
	NETDEVICE *pLinked = NULL;
	NETDEVICE *pOther = NULL;
	for(uint uAdapter = 0; uAdapter < NET_ADAPTERS; uAdapter++)
	{
		NETDEVICE *pAdapter = &gAdapters[uAdapter];
		if(!gAdapterWorks[uAdapter])
		{
			continue;
		}
		NETDEVICE **ppPlace = pAdapter->bNoLink ? &pOther : &pLinked;
		const bool bBetter = *ppPlace && (*ppPlace)->bWireless && !pAdapter->bWireless;
		const bool bWorse = *ppPlace && !(*ppPlace)->bWireless && pAdapter->bWireless;
		if(!*ppPlace || bBetter || (pAdapter == gpDevice && !bWorse)) //No change without a reason.
		{
			*ppPlace = pAdapter;
		}
	}
	return pLinked ? pLinked : (gHaveCard || !pOther) ? &gCard : pOther;
}

//Something has changed: uses the best device, and gives it an address. bNewLink: the one that is used got a cable, perhaps to another network.
static void ChooseDevice(bool bNewLink)
{
	NETDEVICE *pBest = BestDevice();
	const bool bOther = (pBest != gpDevice);
	if(bOther)
	{
		UseDevice(pBest);
		if(HaveDevice())
		{
			Serial->Log("Network: %s is used now.", pBest->sName);
		}
		else{
			Serial->Log("Network: there is no card anymore.");
		}
	}
	if(!bOther && !bNewLink)
	{
		return;
	}
	MutexGuard Guard(&gNetworkLock);
	if(HaveDevice())
	{
		SetAddress(&gSettings);
		return;
	}
	gDhcpState = DHCPSTATE_OFF;
	uIp = 0;
	uMask = 0;
	uGateway = 0;
}

NETDEVICE *Network::NewAdapter(void)
{
	MutexGuard Guard(&gAdaptersLock);
	for(uint uAdapter = 0; uAdapter < NET_ADAPTERS; uAdapter++)
	{
		if(!gAdapterUsed[uAdapter])
		{
			gAdapterUsed[uAdapter] = true;
			memset(&gAdapters[uAdapter], 0, sizeof(gAdapters[uAdapter]));
			return &gAdapters[uAdapter];
		}
	}
	return NULL;
}

void Network::AddAdapter(NETDEVICE *pDevice)
{
	MutexGuard Guard(&gAdaptersLock);
	const byte *pMac = pDevice->uMac;
	Serial->Log("Network: %s, MAC %02x:%02x:%02x:%02x:%02x:%02x", pDevice->sName, pMac[0], pMac[1], pMac[2], pMac[3], pMac[4], pMac[5]);
	gAdapterWorks[pDevice - gAdapters] = true;
	ChooseDevice(false);
}

void Network::RemoveAdapter(NETDEVICE *pDevice)
{
	MutexGuard Guard(&gAdaptersLock);
	if(gAdapterWorks[pDevice - gAdapters])
	{
		gAdapterWorks[pDevice - gAdapters] = false;
		Serial->Log("Network: %s is gone.", pDevice->sName);
		ChooseDevice(false);
	}
	gAdapterUsed[pDevice - gAdapters] = false;
}

void Network::SetLink(NETDEVICE *pDevice, bool bLink)
{
	MutexGuard Guard(&gAdaptersLock);
	if(pDevice->bNoLink == !bLink)
	{
		return;
	}
	pDevice->bNoLink = !bLink;
	if(gAdapterWorks[pDevice - gAdapters])
	{
		ChooseDevice(bLink && pDevice == gpDevice);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Network::GetInfo(SYSNETINFO *pOut)
{
	memset(pOut, 0, sizeof(SYSNETINFO));
	if(!HaveDevice())
	{
		return false;
	}
	strncpy(pOut->sCard, gpDevice->sName, sizeof(pOut->sCard) - 1);
	memcpy(pOut->uMac, gpDevice->uMac, 6);
	uint uSpeed = gpDevice->uSpeed;
	const bool bCable = !gpDevice->ReadLink || gpDevice->ReadLink(&uSpeed);
	pOut->bNoLink = gpDevice->bNoLink || !bCable;
	pOut->bWired = gHaveCard && !gCard.bWireless;
	for(uint uAdapter = 0; uAdapter < NET_ADAPTERS; uAdapter++)
	{
		pOut->bWired = pOut->bWired || (gAdapterWorks[uAdapter] && !gAdapters[uAdapter].bWireless);
	}
	pOut->uSpeed = pOut->bNoLink ? 0 : uSpeed;
	pOut->bDhcp = (gDhcpState != DHCPSTATE_OFF);
	pOut->bConfigured = (uIp != 0);
	pOut->uIp = uIp;
	pOut->uMask = uMask;
	pOut->uGateway = uGateway;
	memcpy(pOut->uDns, uDns, sizeof(uDns));
	pOut->bOwnDns = gOwnDns;
	pOut->uFramesIn = gFramesIn;
	pOut->uFramesOut = gFramesOut;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Network::Configure(const SYSNETINFO *pIn)
{
	if(!HaveDevice())
	{
		return false;
	}
	gSettings = *pIn;
	SetAddress(pIn);
	if(uIp)
	{
		return true;
	}
	const uint uStart = Now();
	while(gDhcpState != DHCPSTATE_BOUND)
	{
		if(!WaitPoll(uStart, 10000))
		{
			return false; //It goes on trying.
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Network::Ping(uint uAddress, uint uTimeout, uint uSequence)
{
	if(IsSelf(uAddress))
	{
		return 0;
	}
	if(!HaveDevice() || !uIp)
	{
		return NET_ERROR;
	}

	const uint uStart = Now();
	if(!NetStack::Resolve(uAddress, uTimeout))
	{
		return NET_TIMEOUT;
	}

	static const char sPayload[] = "TightOS ping, 32 bytes of data!!";
	byte *pData = gTxFrame + IP_DATA_OFFSET;
	ICMPHEADER *pIcmp = (ICMPHEADER *)pData;
	pIcmp->uType = 8;
	pIcmp->uCode = 0;
	pIcmp->uChecksum = 0;
	pIcmp->uId = Swap16(PING_ID);
	pIcmp->uSequence = Swap16((ushort)uSequence);
	memcpy(pData + sizeof(ICMPHEADER), sPayload, 32);
	pIcmp->uChecksum = ChecksumEnd(ChecksumAdd(0, pData, sizeof(ICMPHEADER) + 32));

	gPingSequence = (ushort)uSequence;
	gPingReplied = false;
	const uint uSent = GetTickCount();
	SendIp(gTxFrame, uIp, uAddress, IPPROTO_ICMP, sizeof(ICMPHEADER) + 32, 0);

	while(WaitPoll(uStart, uTimeout))
	{
		if(gPingReplied)
		{
			return gPingTime - uSent;
		}
	}
	return gPingReplied ? gPingTime - uSent : NET_TIMEOUT;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Network::Resolve(const char *sName, uint *pIp)
{
	if(ParseIpAddress(sName, pIp))
	{
		return true;
	}
	const uint uNameLength = strlen(sName);
	if(!HaveDevice() || !uIp || !uDns[0] || uNameLength == 0 || uNameLength > 250)
	{
		return false;
	}

	//Each server in turn, all of them twice. A single one is asked three times.
	uint uServers = 1;
	while(uServers < NET_DNS_SERVERS && uDns[uServers])
	{
		uServers++;
	}
	const uint uTries = (uServers == 1) ? 3 : uServers * 2;
	for(uint uTry = 0; uTry < uTries; uTry++)
	{
		if(KBD->KillCommand() || CurrentProcess()->bKilled)
		{
			return false;
		}
		gDnsServer = uDns[uTry % uServers];
		if(!NetStack::Resolve(gDnsServer, 1000))
		{
			continue; //It is off, or there is no gateway to it.
		}

		//The question: the name as labels with their length in front, then type A and class IN.
		byte *pData = gTxFrame + IP_DATA_OFFSET + sizeof(UDPHEADER);
		DNSHEADER *pDns = (DNSHEADER *)pData;
		gDnsId = (ushort)(GetTickCount() * 7 + uTry);
		gDnsPort = 49152 + (gDnsId & 0x3FFF);
		memset(pDns, 0, sizeof(DNSHEADER));
		pDns->uId = Swap16(gDnsId);
		pDns->uFlags = Swap16(0x0100); //Recursion desired.
		pDns->uQuestions = Swap16(1);

		byte *pOut = pData + sizeof(DNSHEADER);
		const char *sLabel = sName;
		while(*sLabel)
		{
			const char *sDot = sLabel;
			while(*sDot && *sDot != '.')
			{
				sDot++;
			}
			const uint uLength = sDot - sLabel;
			if(uLength == 0 || uLength > 63)
			{
				return false;
			}
			*pOut++ = (byte)uLength;
			memcpy(pOut, sLabel, uLength);
			pOut += uLength;
			sLabel = *sDot ? sDot + 1 : sDot;
		}
		*pOut++ = 0;
		*pOut++ = 0; *pOut++ = 1;
		*pOut++ = 0; *pOut++ = 1;

		gDnsDone = false;
		gDnsFailed = false;
		gDnsResult = 0;
		SendUdp(uIp, gDnsServer, gDnsPort, DNS_PORT, pOut - pData);

		const uint uStart = Now();
		while(!gDnsDone && WaitPoll(uStart, 2000));
		if(gDnsDone && !gDnsFailed)
		{
			*pIp = gDnsResult;
			return gDnsResult != 0;
		}
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
