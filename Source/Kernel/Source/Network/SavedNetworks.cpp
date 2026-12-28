////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SAVEDNETWORKS_CPP_
#define _SAVEDNETWORKS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See SavedNetworks.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "SavedNetworks.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The value of a digit, or -1.
static int HexDigit(char cDigit)
{
	return (cDigit >= '0' && cDigit <= '9') ? cDigit - '0' : (cDigit >= 'a' && cDigit <= 'f') ? cDigit - 'a' + 10
		: (cDigit >= 'A' && cDigit <= 'F') ? cDigit - 'A' + 10 : -1;
}

//Two digits. -1 if they are something else.
static int HexByte(const char *sText)
{
	const int iHigh = HexDigit(sText[0]);
	const int iLow = (iHigh < 0) ? -1 : HexDigit(sText[1]);
	return (iLow < 0) ? -1 : iHigh * 16 + iLow;
}

static const char *SkipSpaces(const char *sText)
{
	while(*sText == ' ' || *sText == '\t')
	{
		sText++;
	}
	return sText;
}

//If the text starts with this word, returns what comes after it, else NULL.
static const char *After(const char *sText, const char *sWord)
{
	const uint uLength = strlen(sWord);
	return (strncmp(sText, sWord, uLength) == 0) ? SkipSpaces(sText + uLength) : NULL;
}

//The name between quotes.
static bool ReadName(const char *sText, SAVEDNETWORK *pOut)
{
	pOut->uNameBytes = 0;
	if(*sText++ != '"')
	{
		return false;
	}
	while(*sText != '"')
	{
		int iByte = (byte)*sText;
		if(iByte < ' ' || pOut->uNameBytes == WIFI_MAX_NAME)
		{
			return false; //The line ends, or it is too long.
		}
		sText++;
		if(iByte == '\\')
		{
			iByte = (byte)*sText++;
			if(iByte == 'x')
			{
				iByte = HexByte(sText);
				sText += 2;
			}
			else if(iByte != '"' && iByte != '\\')
			{
				return false;
			}
			if(iByte < 0)
			{
				return false;
			}
		}
		pOut->uName[pOut->uNameBytes++] = iByte;
	}
	return pOut->uNameBytes != 0;
}

bool SavedNetworks::ReadKey(const char *sDigits, byte *pOut)
{
	for(uint uByte = 0; uByte < 32; uByte++)
	{
		const int iByte = HexByte(sDigits + uByte * 2);
		if(iByte < 0)
		{
			return false;
		}
		pOut[uByte] = iByte;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void SavedNetworks::Clear(void)
{
	memset(this, 0, sizeof(*this));
}

const SAVEDNETWORK *SavedNetworks::Find(const byte *pName, uint uNameBytes) const
{
	for(uint uNetwork = 0; uNetwork < this->uCount; uNetwork++)
	{
		const SAVEDNETWORK *pNetwork = &this->Networks[uNetwork];
		if(pNetwork->uNameBytes == uNameBytes && memcmp(pNetwork->uName, pName, uNameBytes) == 0)
		{
			return pNetwork;
		}
	}
	return NULL;
}

bool SavedNetworks::Add(const SAVEDNETWORK *pNetwork)
{
	const SAVEDNETWORK New = *pNetwork; //It can be one of these here.
	const SAVEDNETWORK *pOld = this->Find(New.uName, New.uNameBytes);
	if(pOld == this->Networks && pOld->bKey == New.bKey && memcmp(pOld->uKey, New.uKey, sizeof(New.uKey)) == 0)
	{
		return false;
	}
	(void)this->Remove(New.uName, New.uNameBytes);
	this->uCount -= (this->uCount == WIFI_SAVED_NETWORKS) ? 1 : 0;
	memmove(&this->Networks[1], &this->Networks[0], this->uCount * sizeof(SAVEDNETWORK));
	this->Networks[0] = New;
	this->uCount++;
	return true;
}

bool SavedNetworks::Remove(const byte *pName, uint uNameBytes)
{
	const SAVEDNETWORK *pOld = this->Find(pName, uNameBytes);
	if(!pOld)
	{
		return false;
	}
	const uint uIndex = pOld - this->Networks;
	this->uCount--;
	memmove(&this->Networks[uIndex], &this->Networks[uIndex + 1], (this->uCount - uIndex) * sizeof(SAVEDNETWORK));
	memset(&this->Networks[this->uCount], 0, sizeof(SAVEDNETWORK));
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void SavedNetworks::Read(const char *sText)
{
	this->Clear();
	SAVEDNETWORK Network;
	bool bName = false;
	while(*sText)
	{
		const char *sLine = SkipSpaces(sText);
		const char *sName = After(sLine, "- name:");
		const char *sKey = After(sLine, "key:");
		if(sName)
		{
			memset(&Network, 0, sizeof(Network));
			bName = ReadName(sName, &Network) && !this->Find(Network.uName, Network.uNameBytes);
		}
		else if(sKey && bName)
		{
			Network.bKey = (After(sKey, "none") == NULL);
			if((!Network.bKey || ReadKey(sKey, Network.uKey)) && this->uCount < WIFI_SAVED_NETWORKS)
			{
				this->Networks[this->uCount++] = Network;
			}
			bName = false;
		}
		while(*sText && *sText != '\n')
		{
			sText++;
		}
		sText += *sText ? 1 : 0;
	}
}

uint SavedNetworks::Write(char *sOut, uint uBytes) const
{
	uint uLength = snprintf(sOut, uBytes, "#The Wi-Fi networks that the system joins by itself, the last used first. The keys are made of the passwords. See Documentation/Guide/Network.md.\r\n");
	for(uint uNetwork = 0; uNetwork < this->uCount && uLength + 256 < uBytes; uNetwork++)
	{
		const SAVEDNETWORK *pNetwork = &this->Networks[uNetwork];
		uLength += snprintf(sOut + uLength, uBytes - uLength, "- name: \"");
		for(uint uByte = 0; uByte < pNetwork->uNameBytes; uByte++)
		{
			const byte uLetter = pNetwork->uName[uByte];
			uLength += snprintf(sOut + uLength, uBytes - uLength, (uLetter == '"' || uLetter == '\\') ? "\\%c" : (uLetter < ' ' || uLetter >= 0x7F) ? "\\x%02x" : "%c", uLetter);
		}
		uLength += snprintf(sOut + uLength, uBytes - uLength, "\"\r\n  key: %s", pNetwork->bKey ? "" : "none");
		for(uint uByte = 0; uByte < sizeof(pNetwork->uKey) && pNetwork->bKey; uByte++)
		{
			uLength += snprintf(sOut + uLength, uBytes - uLength, "%02x", pNetwork->uKey[uByte]);
		}
		uLength += snprintf(sOut + uLength, uBytes - uLength, "\r\n");
	}
	return uLength;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
