////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Addresses as text, and the names of systems and services: arpa/inet.h and netdb.h. Only IPv4 addresses come from names.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Platform.h"
#include <ctype.h>
#include <stdio.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <sys/socket.h>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static const struct {
	const char *sName;
	int iPort;
} gServices[] = { { "http", 80 }, { "https", 443 }, { "ws", 80 }, { "wss", 443 }, { "ftp", 21 }, { "ssh", 22 }, { "telnet", 23 },
	{ "smtp", 25 }, { "domain", 53 }, { "pop3", 110 }, { "imap", 143 } };

//Up to four numbers, as inet_aton() takes them: the last one fills what is left. False if it is no address.
extern "C" int inet_aton(const char *sText, struct in_addr *pAddress)
{
	ui64 uParts[4];
	uint uCount = 0;
	const char *sNext = sText;
	for(;;)
	{
		char *sEnd;
		if(*sNext < '0' || *sNext > '9')
		{
			return 0;
		}
		uParts[uCount++] = strtoull(sNext, &sEnd, 0);
		sNext = sEnd;
		if(*sNext != '.' || uCount == 4)
		{
			break;
		}
		sNext++;
	}
	if(*sNext)
	{
		return 0;
	}
	uint uValue = 0;
	for(uint uPart = 0; uPart + 1 < uCount; uPart++)
	{
		if(uParts[uPart] > 255)
		{
			return 0;
		}
		uValue |= (uint)uParts[uPart] << (24 - 8 * uPart);
	}
	if(uParts[uCount - 1] > (0xFFFFFFFFull >> (8 * (uCount - 1))))
	{
		return 0;
	}
	if(pAddress)
	{
		pAddress->s_addr = htonl(uValue | (uint)uParts[uCount - 1]);
	}
	return 1;
}

extern "C" in_addr_t inet_addr(const char *sText)
{
	struct in_addr Address;
	return inet_aton(sText, &Address) ? Address.s_addr : INADDR_NONE;
}

extern "C" char *inet_ntoa(struct in_addr Address)
{
	static char sText[INET_ADDRSTRLEN];
	inet_ntop(AF_INET, &Address, sText, sizeof(sText));
	return sText;
}

//Four numbers from 0 to 255 without leading zeros: what inet_pton() takes for IPv4.
static bool ParseDotted(const char *sText, byte *pOut)
{
	for(uint uPart = 0; uPart < 4; uPart++)
	{
		uint uValue = 0, uDigits = 0;
		while(*sText >= '0' && *sText <= '9' && uDigits < 4)
		{
			uValue = uValue * 10 + (*sText++ - '0');
			uDigits++;
		}
		if(!uDigits || uValue > 255 || (uDigits > 1 && sText[-(int)uDigits] == '0') || *sText != (uPart < 3 ? '.' : '\0'))
		{
			return false;
		}
		pOut[uPart] = (byte)uValue;
		sText++;
	}
	return true;
}

//Groups of up to four hex digits, "::" once for those that are zero, and the last two can be an IPv4 address.
static bool ParseColons(const char *sText, byte *pOut)
{
	ushort uGroups[8];
	int iCount = 0, iGap = -1;
	if(sText[0] == ':' && sText[1] == ':')
	{
		iGap = 0;
		sText += 2;
	}
	while(*sText)
	{
		const char *sGroup = sText;
		uint uValue = 0, uDigits = 0;
		while(isxdigit((unsigned char)*sText) && uDigits < 5)
		{
			const char cDigit = *sText++;
			uValue = uValue * 16 + (cDigit <= '9' ? cDigit - '0' : (cDigit | 32) - 'a' + 10);
			uDigits++;
		}
		if(*sText == '.')
		{
			byte Last[4];
			if(iCount > 6 || !ParseDotted(sGroup, Last))
			{
				return false;
			}
			uGroups[iCount++] = (Last[0] << 8) | Last[1];
			uGroups[iCount++] = (Last[2] << 8) | Last[3];
			break;
		}
		if(!uDigits || uDigits > 4 || iCount >= 8)
		{
			return false;
		}
		uGroups[iCount++] = (ushort)uValue;
		if(!*sText)
		{
			break;
		}
		if(*sText++ != ':')
		{
			return false;
		}
		if(*sText == ':')
		{
			if(iGap >= 0)
			{
				return false;
			}
			iGap = iCount;
			sText++;
		}
		else if(!*sText)
		{
			return false;
		}
	}
	if((iGap < 0) ? iCount != 8 : iCount > 7)
	{
		return false;
	}
	memset(pOut, 0, 16);
	for(int iGroup = 0; iGroup < iCount; iGroup++)
	{
		const int iAt = (iGap >= 0 && iGroup >= iGap) ? iGroup + 8 - iCount : iGroup;
		pOut[2 * iAt] = (byte)(uGroups[iGroup] >> 8);
		pOut[2 * iAt + 1] = (byte)uGroups[iGroup];
	}
	return true;
}

extern "C" int inet_pton(int iFamily, const char *sText, void *pAddress)
{
	if(iFamily == AF_INET)
	{
		return ParseDotted(sText, (byte *)pAddress);
	}
	if(iFamily == AF_INET6)
	{
		return ParseColons(sText, (byte *)pAddress);
	}
	return Newlib::Fail(EAFNOSUPPORT);
}

extern "C" const char *inet_ntop(int iFamily, const void *pAddress, char *sOut, socklen_t uSize)
{
	const byte *pByte = (const byte *)pAddress;
	char sText[INET6_ADDRSTRLEN];
	if(iFamily == AF_INET)
	{
		snprintf(sText, sizeof(sText), "%u.%u.%u.%u", pByte[0], pByte[1], pByte[2], pByte[3]);
	}
	else if(iFamily == AF_INET6)
	{
		//The longest run of at least two zero groups becomes "::".
		uint uGroups[8];
		int iBest = -1, iBestLength = 1, iStart = -1;
		for(int iGroup = 0; iGroup < 8; iGroup++)
		{
			uGroups[iGroup] = (pByte[2 * iGroup] << 8) | pByte[2 * iGroup + 1];
			iStart = uGroups[iGroup] ? -1 : (iStart < 0 ? iGroup : iStart);
			if(iStart >= 0 && iGroup - iStart + 1 > iBestLength)
			{
				iBest = iStart;
				iBestLength = iGroup - iStart + 1;
			}
		}
		if(iBest == 0 && (iBestLength == 6 || (iBestLength == 5 && uGroups[5] == 0xFFFF))) //An IPv4 address in it.
		{
			snprintf(sText, sizeof(sText), "::%s%u.%u.%u.%u", iBestLength == 5 ? "ffff:" : "", pByte[12], pByte[13], pByte[14], pByte[15]);
		}
		else{
			size_t uAt = 0;
			for(int iGroup = 0; iGroup < 8; iGroup++)
			{
				if(iGroup == iBest)
				{
					uAt += snprintf(sText + uAt, sizeof(sText) - uAt, "::");
					iGroup += iBestLength - 1;
				}
				else{
					const bool bColon = iGroup && !(iBest >= 0 && iGroup == iBest + iBestLength);
					uAt += snprintf(sText + uAt, sizeof(sText) - uAt, "%s%x", bColon ? ":" : "", uGroups[iGroup]);
				}
			}
		}
	}
	else{
		errno = EAFNOSUPPORT;
		return NULL;
	}
	if(strlen(sText) >= uSize)
	{
		errno = ENOSPC;
		return NULL;
	}
	strcpy(sOut, sText);
	return sOut;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The IPv4 address of a name or of an address as text.
static bool Resolve(const char *sName, uint *pIp)
{
	struct in_addr Address;
	if(inet_aton(sName, &Address))
	{
		*pIp = Address.s_addr;
		return true;
	}
	if(strcasecmp(sName, "localhost") == 0)
	{
		*pIp = htonl(INADDR_LOOPBACK);
		return true;
	}
	return strlen(sName) <= 250 && SysCall(SYS_NET_RESOLVE, (uintptr_t)sName, (uintptr_t)pIp) != 0;
}

//The port of a number or a name, -1 if it is neither.
static int PortOf(const char *sService, bool bNumberOnly)
{
	char *sEnd;
	const long iPort = strtol(sService, &sEnd, 10);
	if(sEnd != sService && !*sEnd)
	{
		return (iPort >= 0 && iPort <= 65535) ? (int)iPort : -1;
	}
	for(size_t uService = 0; !bNumberOnly && uService < sizeof(gServices) / sizeof(gServices[0]); uService++)
	{
		if(strcasecmp(sService, gServices[uService].sName) == 0)
		{
			return gServices[uService].iPort;
		}
	}
	return -1;
}

extern "C" void freeaddrinfo(struct addrinfo *pList)
{
	while(pList)
	{
		struct addrinfo *pNext = pList->ai_next;
		free(pList); //The address and the name are in the same block.
		pList = pNext;
	}
}

extern "C" int getaddrinfo(const char *sNode, const char *sService, const struct addrinfo *pHints, struct addrinfo **ppResult)
{
	const int iFlags = pHints ? pHints->ai_flags : 0;
	const int iFamily = pHints ? pHints->ai_family : AF_UNSPEC;
	const int iType = pHints ? pHints->ai_socktype : 0;
	*ppResult = NULL;
	if(iFamily != AF_UNSPEC && iFamily != AF_INET)
	{
		return (iFamily == AF_INET6) ? EAI_NONAME : EAI_FAMILY;
	}
	if(iType != 0 && iType != SOCK_STREAM && iType != SOCK_DGRAM)
	{
		return EAI_SOCKTYPE;
	}
	if(!sNode && !sService)
	{
		return EAI_NONAME;
	}
	const int iPort = sService ? PortOf(sService, iFlags & AI_NUMERICSERV) : 0;
	if(iPort < 0)
	{
		return EAI_SERVICE;
	}
	uint uIp = htonl((iFlags & AI_PASSIVE) ? INADDR_ANY : INADDR_LOOPBACK);
	if(sNode)
	{
		struct in_addr Address;
		if((iFlags & AI_NUMERICHOST) && !inet_aton(sNode, &Address))
		{
			return EAI_NONAME;
		}
		if(!Resolve(sNode, &uIp))
		{
			return EAI_NONAME;
		}
	}
	//Without a type, one of each.
	for(int iKind = SOCK_DGRAM; iKind >= SOCK_STREAM; iKind--)
	{
		if(iType && iType != iKind)
		{
			continue;
		}
		const size_t uName = (sNode && (iFlags & AI_CANONNAME)) ? strlen(sNode) + 1 : 0;
		struct addrinfo *pNew = (struct addrinfo *)calloc(1, sizeof(struct addrinfo) + sizeof(struct sockaddr_in) + uName);
		if(!pNew)
		{
			freeaddrinfo(*ppResult);
			*ppResult = NULL;
			return EAI_MEMORY;
		}
		struct sockaddr_in *pAddress = (struct sockaddr_in *)(pNew + 1);
		pAddress->sin_family = AF_INET;
		pAddress->sin_port = htons(iPort);
		pAddress->sin_addr.s_addr = uIp;
		pNew->ai_family = AF_INET;
		pNew->ai_socktype = iKind;
		pNew->ai_protocol = (iKind == SOCK_STREAM) ? IPPROTO_TCP : IPPROTO_UDP;
		pNew->ai_addrlen = sizeof(struct sockaddr_in);
		pNew->ai_addr = (struct sockaddr *)pAddress;
		pNew->ai_canonname = uName ? strcpy((char *)(pAddress + 1), sNode) : NULL;
		pNew->ai_next = *ppResult; //So SOCK_STREAM, which is made last, is the first one.
		*ppResult = pNew;
	}
	return 0;
}

//Numbers only: there is no way from an address to a name.
extern "C" int getnameinfo(const struct sockaddr *pAddress, socklen_t uLength, char *sHost, socklen_t uHostSize, char *sService,
	socklen_t uServiceSize, int iFlags)
{
	const struct sockaddr_in *pIn = (const struct sockaddr_in *)pAddress;
	if(uLength < sizeof(*pIn) || pIn->sin_family != AF_INET)
	{
		return EAI_FAMILY;
	}
	if(sHost && uHostSize)
	{
		if(iFlags & NI_NAMEREQD)
		{
			return EAI_NONAME;
		}
		if(!inet_ntop(AF_INET, &pIn->sin_addr, sHost, uHostSize))
		{
			return EAI_OVERFLOW;
		}
	}
	if(sService && uServiceSize && (uint)snprintf(sService, uServiceSize, "%u", ntohs(pIn->sin_port)) >= uServiceSize)
	{
		return EAI_OVERFLOW;
	}
	return 0;
}

extern "C" const char *gai_strerror(int iError)
{
	switch(iError)
	{
		case 0:
			return "Success";
		case EAI_BADFLAGS:
			return "Invalid flags";
		case EAI_NONAME:
			return "Name or service not known";
		case EAI_AGAIN:
			return "Temporary failure in name resolution";
		case EAI_FAMILY:
			return "Address family not supported";
		case EAI_SOCKTYPE:
			return "Socket type not supported";
		case EAI_SERVICE:
			return "Unknown service";
		case EAI_MEMORY:
			return "Out of memory";
		case EAI_OVERFLOW:
			return "Buffer too small";
		default:
			return "Name resolution failed";
	}
}

extern "C" struct hostent *gethostbyname(const char *sName)
{
	static struct hostent Result;
	static struct in_addr Address;
	static char *sAddresses[2];
	static char *sNone[1];
	static char sFound[256];
	uint uIp;
	if(!Resolve(sName, &uIp))
	{
		h_errno = HOST_NOT_FOUND;
		return NULL;
	}
	Address.s_addr = uIp;
	sAddresses[0] = (char *)&Address;
	snprintf(sFound, sizeof(sFound), "%s", sName);
	Result.h_name = sFound;
	Result.h_aliases = sNone;
	Result.h_addrtype = AF_INET;
	Result.h_length = sizeof(Address);
	Result.h_addr_list = sAddresses;
	return &Result;
}

extern "C" struct servent *getservbyname(const char *sName, const char *)
{
	static struct servent Result;
	static char *sNone[1];
	static char sProtocol[] = "tcp";
	for(size_t uService = 0; uService < sizeof(gServices) / sizeof(gServices[0]); uService++)
	{
		if(strcasecmp(sName, gServices[uService].sName) == 0)
		{
			Result.s_name = (char *)gServices[uService].sName;
			Result.s_aliases = sNone;
			Result.s_port = htons(gServices[uService].iPort);
			Result.s_proto = sProtocol;
			return &Result;
		}
	}
	return NULL;
}
