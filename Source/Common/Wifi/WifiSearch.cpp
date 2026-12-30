////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _WIFISEARCH_CPP_
#define _WIFISEARCH_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See WifiStation.h. This file finds the networks: it goes from channel to channel and reads the beacons.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"

#include "WifiFrames.h"
#include "WifiStation.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ASK_TIME			60		//Milliseconds on a channel where it may ask.
#define LISTEN_TIME			115		//Beacons come every 102 ms.
#define HOME_TIME			150		//Between two trips, while there is a connection.
#define LEAVE_TIME			15
#define TRIP_CHANNELS		2
#define FORGET_TIME			60000

#define TICKS_PER_BEACON	100		//If it does not say it.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//On the other channels, radar or other countries come first: a station only speaks there after it was spoken to.
static bool MayAsk(uint uChannel)
{
	return uChannel <= 11 || (uChannel >= 36 && uChannel <= 48) || (uChannel >= 149 && uChannel <= 165);
}

static bool IsSelector(const byte *pSelector, byte uA, byte uB, byte uC, byte uType)
{
	return pSelector[0] == uA && pSelector[1] == uB && pSelector[2] == uC && pSelector[3] == uType;
}

//Looks if there is one of WPA2 in a list that starts with its length. Moves *ppAt behind the list, NULL if that is not in the element.
static bool HasSelector(const byte **ppAt, const byte *pEnd, byte uType)
{
	bool bFound = false;
	const byte *pAt = *ppAt;
	*ppAt = NULL;
	if(!pAt || pEnd - pAt < 2)
	{
		return false;
	}
	const uint uCount = pAt[0] | ((uint)pAt[1] << 8);
	pAt += 2;
	if((uint)(pEnd - pAt) / 4 < uCount)
	{
		return false;
	}
	for(uint uIndex = 0; uIndex < uCount; uIndex++, pAt += 4)
	{
		bFound = bFound || IsSelector(pAt, 0x00, 0x0F, 0xAC, uType);
	}
	*ppAt = pAt;
	return bFound;
}

//Can this system join a network with this RSN element? It needs AES for everything, a password, and no protection of the frames without data.
static bool IsUsable(const byte *pElement, uint uBytes)
{
	const byte *pEnd = pElement + uBytes;
	if(uBytes < 6 || pElement[0] != 1 || pElement[1] != 0 || !IsSelector(pElement + 2, 0x00, 0x0F, 0xAC, 4))
	{
		return false;
	}
	const byte *pAt = pElement + 6;
	const bool bAes = HasSelector(&pAt, pEnd, 4);
	const bool bPassword = HasSelector(&pAt, pEnd, 2);
	const bool bProtected = pAt && pEnd - pAt >= 2 && (pAt[0] & 0x40);
	return bAes && bPassword && !bProtected;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

WIFIFOUND *WifiStation::FindAccess(const byte *pAddress)
{
	for(uint uIndex = 0; uIndex < this->uFound; uIndex++)
	{
		if(memcmp(this->Found[uIndex].uAddress, pAddress, 6) == 0)
		{
			return &this->Found[uIndex];
		}
	}
	return NULL;
}

//A place for a new one. If there is none left, it is that of the one that was not heard for the longest time.
WIFIFOUND *WifiStation::AddAccess(const byte *pAddress)
{
	WIFIFOUND *pNew = &this->Found[0];
	if(this->uFound < WIFI_MAX_FOUND)
	{
		pNew = &this->Found[this->uFound++];
	}
	else{
		for(uint uIndex = 1; uIndex < this->uFound; uIndex++)
		{
			if(this->uNow - this->Found[uIndex].uSeen > this->uNow - pNew->uSeen)
			{
				pNew = &this->Found[uIndex];
			}
		}
	}
	memset(pNew, 0, sizeof(*pNew));
	memcpy(pNew->uAddress, pAddress, 6);
	return pNew;
}

static void AddFoundRates(WIFIFOUND *pFound, const byte *pRates, uint uBytes)
{
	for(uint uIndex = 0; uIndex < uBytes && pFound->uRateCount < WIFI_MAX_RATES; uIndex++)
	{
		pFound->uRates[pFound->uRateCount++] = pRates[uIndex];
	}
}

//An access point says who it is. Beacons and the answers to a probe have the same form.
void WifiStation::ReadBeacon(const byte *pFrame, uint uBytes, const WIFIRECEIVED *pReceived)
{
	const byte *pBody = pFrame + FRAME_HEADER;
	const byte *pEnd = pFrame + uBytes;
	if(uBytes < FRAME_HEADER + 12)
	{
		return;
	}
	const uint uAbilities = pBody[10] | ((uint)pBody[11] << 8);
	if(!(uAbilities & ABILITY_NETWORK) || (pFrame[16] & 1))
	{
		return;
	}
	WIFIFOUND *pKnown = this->FindAccess(pFrame + 16);
	WIFIFOUND New;
	memset(&New, 0, sizeof(New));
	memcpy(New.uAddress, pFrame + 16, 6);
	New.uBeaconTime = pBody[8] | ((uint)pBody[9] << 8);
	New.uBeaconTime = New.uBeaconTime ? New.uBeaconTime : TICKS_PER_BEACON;
	New.uAbilities = (ushort)uAbilities;
	New.uChannel = pReceived->uChannel ? pReceived->uChannel : this->uChannel;
	New.uSeen = this->uNow;
	New.iSignal = pReceived->iSignal ? pReceived->iSignal : -70;

	bool bWpa1 = false;
	bool bUsable = false;
	uint uStreams = 0;
	for(const byte *pAt = pBody + 12; pEnd - pAt >= 2 && pEnd - pAt - 2 >= pAt[1]; pAt += 2 + pAt[1])
	{
		const byte *pData = pAt + 2;
		const uint uLength = pAt[1];
		switch(pAt[0])
		{
			case ELEMENT_NAME:
				if(uLength <= WIFI_MAX_NAME && uLength && pData[0]) //One that hides sends zeros, or nothing.
				{
					memcpy(New.uName, pData, uLength);
					New.uNameBytes = uLength;
				}
				break;
			case ELEMENT_RATES:
			case ELEMENT_MORE_RATES:
				AddFoundRates(&New, pData, uLength);
				break;
			case ELEMENT_CHANNEL:
			case ELEMENT_HT:
				if(uLength && pData[0]) //A strong one is also heard on the channels next to its own.
				{
					New.uChannel = pData[0];
				}
				break;
			case ELEMENT_OLD_DEVICES:
				New.bProtect = uLength && (pData[0] & PROTECT_OLD_DEVICES);
				break;
			case ELEMENT_HT_ABILITIES:
				if(uLength >= HT_ABILITIES_BYTES)
				{
					uStreams = !pData[3] ? 0 : (pData[4] ? 2 : 1);	//Which numbers it can receive, 8 for each stream.
					New.bShortGi = (pData[0] & HT_SHORT_GI) != 0;
				}
				break;
			case ELEMENT_SECURITY:
				New.uSecurityBytes = 2 + uLength;
				memcpy(New.uSecurityText, pAt, (New.uSecurityBytes < sizeof(New.uSecurityText)) ? New.uSecurityBytes : sizeof(New.uSecurityText));
				bUsable = IsUsable(pData, uLength);
				break;
			case ELEMENT_VENDOR:
				bWpa1 = bWpa1 || (uLength >= 4 && IsSelector(pData, 0x00, 0x50, 0xF2, 1));
				New.bKinds = New.bKinds || (uLength >= 5 && IsSelector(pData, 0x00, 0x50, 0xF2, 2) && pData[4] <= 1);
				break;
		}
	}
	New.uStreams = uStreams;
	New.uSecurity = bUsable ? WIFISECURITY_WPA2 : (New.uSecurityBytes || bWpa1 || (uAbilities & ABILITY_PRIVATE)) ? WIFISECURITY_OTHER : WIFISECURITY_OPEN;

	if(!pKnown)
	{
		pKnown = this->AddAccess(New.uAddress);
	}
	else{
		New.uFailures = pKnown->uFailures;
		New.iSignal = (this->uNow - pKnown->uSeen < 5000) ? (pKnown->iSignal + New.iSignal) / 2 : New.iSignal;
		if(!New.uNameBytes)
		{
			memcpy(New.uName, pKnown->uName, sizeof(New.uName));
			New.uNameBytes = pKnown->uNameBytes;
		}
	}
	*pKnown = New;
	if((this->Link.bJoined || this->Link.bJoining) && memcmp(New.uAddress, this->Access.uAddress, 6) == 0)
	{
		this->uBeacon = this->uNow;
		if(New.bProtect != this->Link.bProtect)
		{
			this->Link.bProtect = New.bProtect;
			(void)this->ChangeLink();
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void WifiStation::Search(void)
{
	this->bSearchAgain = !this->bSearch; //If one is running, that is as good.
}

void WifiStation::StartSearch(void)
{
	this->bSearch = true;
	this->bSearchAgain = false;
	this->uSearchAt = 0;
	this->uSearchTime = this->uNow;
	this->uAwayCount = 0;
	this->bAway = false;
	this->bLeaving = false;
	this->Link.bScan = true;
	(void)this->ChangeLink();
}

//Back on the channel of the connection.
void WifiStation::ComeBack(void)
{
	if(this->bAway)
	{
		(void)this->GoToChannel(this->Link.uChannel);
		this->SendNull(false);
		this->uBeacon = this->uNow;
	}
	this->bAway = false;
	this->bLeaving = false;
	this->uAwayCount = 0;
}

uint WifiStation::WorkSearch(void)
{
	const int iLeft = (int)(this->uSearchTime - this->uNow);
	if(iLeft > 0)
	{
		return (uint)iLeft;
	}
	if(this->uSearchAt >= this->Radio.uChannels)
	{
		this->EndSearch();
		return 0;
	}
	if(this->Link.bJoined)
	{
		if(this->bAway && this->uAwayCount >= TRIP_CHANNELS)
		{
			this->ComeBack();
			this->uSearchTime = this->uNow + HOME_TIME;
			return HOME_TIME;
		}
		if(!this->bAway && !this->bLeaving)
		{
			this->SendNull(true);
			this->bLeaving = true;
			this->uSearchTime = this->uNow + LEAVE_TIME;
			return LEAVE_TIME;
		}
		this->bLeaving = false;
		this->bAway = true;
		this->uAwayCount++;
	}
	const uint uNext = this->Radio.pChannels[this->uSearchAt++];
	if(!this->GoToChannel(uNext))
	{
		return 0; //The next one can still work.
	}
	uint uTime = LISTEN_TIME;
	if(MayAsk(uNext))
	{
		uTime = ASK_TIME;
		this->SendProbe(NULL, 0);
		if(this->bWanted && this->uNameBytes)
		{
			this->SendProbe(this->uName, this->uNameBytes); //It may hide.
		}
	}
	this->uSearchTime = this->uNow + uTime;
	return uTime;
}

void WifiStation::EndSearch(void)
{
	this->bSearch = false;
	this->uSearchDone = this->uNow;
	this->ComeBack();
	this->Link.bScan = false;
	(void)this->ChangeLink();
	uint uKept = 0;
	for(uint uIndex = 0; uIndex < this->uFound; uIndex++)
	{
		if(this->uNow - this->Found[uIndex].uSeen < FORGET_TIME)
		{
			this->Found[uKept++] = this->Found[uIndex];
		}
	}
	this->uFound = uKept;
	this->Log("The search has found %u access points.", uKept);
	if(this->uState != WIFI_SEARCHING)
	{
		return;
	}
	const uint uBefore = this->uError;
	const WIFIFOUND *pBest = this->BestAccess();
	if(pBest)
	{
		this->uError = uBefore;
		this->Join(pBest);
		return;
	}
	char sName[WIFI_MAX_NAME + 1];
	this->NameText(sName, sizeof(sName), this->uName, this->uNameBytes);
	this->Log((this->uError == WIFIERROR_SECURITY) ? "\"%s\" has another kind of security." : "\"%s\" is not there.", sName);
	this->uAttempts++;
	this->uNextSearch = this->uNow + ((this->uAttempts < 5) ? 2000 : 20000);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool IsSameName(const WIFIFOUND *pOne, const WIFIFOUND *pOther)
{
	return pOne->uNameBytes == pOther->uNameBytes && memcmp(pOne->uName, pOther->uName, pOne->uNameBytes) == 0;
}

uint WifiStation::List(WIFINETWORK *pOut, uint uMaxCount, uint uNow) const
{
	uint uCount = 0;
	for(uint uIndex = 0; uIndex < this->uFound; uIndex++)
	{
		const WIFIFOUND *pFound = &this->Found[uIndex];
		bool bBest = pFound->uNameBytes != 0;
		for(uint uOther = 0; uOther < this->uFound && bBest; uOther++)
		{
			const WIFIFOUND *pOther = &this->Found[uOther];
			bBest = uOther == uIndex || !IsSameName(pFound, pOther) || pOther->iSignal < pFound->iSignal
				|| (pOther->iSignal == pFound->iSignal && uOther > uIndex);
		}
		if(!bBest)
		{
			continue;
		}
		uint uPlace = (uCount < uMaxCount) ? uCount : uMaxCount;
		while(uPlace > 0 && pOut[uPlace - 1].iSignal < pFound->iSignal)
		{
			if(uPlace < uMaxCount)
			{
				pOut[uPlace] = pOut[uPlace - 1];
			}
			uPlace--;
		}
		uCount++;
		if(uPlace < uMaxCount)
		{
			WIFINETWORK *pNetwork = &pOut[uPlace];
			memset(pNetwork, 0, sizeof(*pNetwork));
			this->NameText(pNetwork->sName, sizeof(pNetwork->sName), pFound->uName, pFound->uNameBytes);
			memcpy(pNetwork->uAddress, pFound->uAddress, 6);
			pNetwork->uChannel = pFound->uChannel;
			pNetwork->iSignal = pFound->iSignal;
			pNetwork->uSecurity = pFound->uSecurity;
			pNetwork->uAge = uNow - pFound->uSeen;
		}
	}
	return uCount;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
