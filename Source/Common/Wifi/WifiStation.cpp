////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _WIFISTATION_CPP_
#define _WIFISTATION_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See WifiStation.h. This file joins a network and keeps the connection, WifiSearch.cpp finds the networks, and WifiKeys.cpp has the keys and the data.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"

#include "WifiFrames.h"
#include "WifiStation.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ANSWER_TIME			200		//Milliseconds until a frame is sent again.
#define ANSWER_TRIES		5
#define KEYS_TIME			6000	//The access point tries for about 4 seconds.
#define KEY_FAILURES		2		//After this, the password is wrong.
#define RETRY_TIME			1000
#define RETRY_MAX			15000
#define BEACON_ASK			2500	//Nothing was heard for so long: asks if the access point is still there.
#define BEACON_LOST			7000
#define SILENT_TIME			30000	//The access point forgets who says nothing for some minutes.

#define REASON_LEAVING		3

static const byte gEverybody[6] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };

//All rates that this system knows. The first four are those of old devices, only at 2.4 GHz.
static const byte gRates[] = { 2, 4, 11, 22, 12, 18, 24, 36, 48, 72, 96, 108 };
#define RATES				((uint)sizeof(gRates))
#define OLD_RATES			4

//What this system wants, as the RSN element: WPA2 with AES for everything, and a password.
const byte gWifiSecurity[WIFI_SECURITY_BYTES] = { ELEMENT_SECURITY, 20, 1, 0, 0x00, 0x0F, 0xAC, 4, 1, 0, 0x00, 0x0F, 0xAC, 4, 1, 0, 0x00, 0x0F, 0xAC, 2, 0, 0 };

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void WifiStation::Initialize(const WIFIRADIO *pRadio, const byte *pAddress)
{
	memset(this, 0, sizeof(*this));
	this->Radio = *pRadio;
	memcpy(this->uAddress, pAddress, 6);
	WifiCrypto::Initialize();
}

void WifiStation::Log(const char *sFormat, ...)
{
	char sText[200];
	va_list Arguments;
	va_start(Arguments, sFormat);
	vsnprintf(sText, sizeof(sText), sFormat, Arguments);
	va_end(Arguments);
	this->Radio.Log(this->Radio.pContext, sText);
}

//The name of a network can have any bytes. This is for people.
void WifiStation::NameText(char *sOut, uint uBytes, const byte *pName, uint uNameBytes) const
{
	uint uAt = 0;
	for(; uAt < uNameBytes && uAt + 1 < uBytes; uAt++)
	{
		sOut[uAt] = (pName[uAt] < ' ' || pName[uAt] == 127) ? '?' : (char)pName[uAt];
	}
	sOut[uAt] = '\0';
}

bool WifiStation::ChangeLink(void)
{
	this->Link.iSignal = this->iSignal;
	return this->Radio.SetLink(this->Radio.pContext, &this->Link);
}

bool WifiStation::GoToChannel(uint uNewChannel)
{
	if(uNewChannel == this->uChannel)
	{
		return true;
	}
	this->uChannel = this->Radio.SetChannel(this->Radio.pContext, uNewChannel) ? uNewChannel : 0;
	return this->uChannel != 0;
}

uint WifiStation::RateBit(uint uRate)
{
	for(uint uIndex = 0; uIndex < RATES; uIndex++)
	{
		if(gRates[uIndex] == uRate)
		{
			return 1u << uIndex;
		}
	}
	return 0;
}

//For everything that must arrive, or is for everybody.
uint WifiStation::LowRate(void) const
{
	return (this->uChannel > 14) ? 12 : 2;
}

//The highest rate that works with this signal, with some distance: the adapter goes down by itself when it has to repeat a frame.
uint WifiStation::ChooseRate(void) const
{
	const uint uFast = this->ChooseFastRate();
	if(uFast)
	{
		return uFast;
	}
	static const struct { byte uRate; signed char iSignal; } Steps[] = {
		{ 108, -65 }, { 96, -67 }, { 72, -71 }, { 48, -75 }, { 36, -79 }, { 24, -82 }, { 12, -88 }, { 11, -91 }, { 2, -128 }
	};
	uint uLowest = 0;
	for(uint uStep = 0; uStep < sizeof(Steps) / sizeof(Steps[0]); uStep++)
	{
		for(uint uIndex = 0; uIndex < this->Access.uRateCount; uIndex++)
		{
			if((this->Access.uRates[uIndex] & 0x7F) == Steps[uStep].uRate)
			{
				uLowest = Steps[uStep].uRate;
				if(this->iSignal >= Steps[uStep].iSignal)
				{
					return uLowest;
				}
			}
		}
	}
	return uLowest ? uLowest : this->LowRate();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Frames without data. They are built in uOut, one after the other.

//Returns where the rest of the frame goes.
byte *WifiStation::StartFrame(byte uType, const byte *pTo, const byte *pFrom, const byte *pAccess)
{
	memset(this->uOut, 0, FRAME_HEADER);
	this->uOut[0] = uType;
	memcpy(this->uOut + 4, pTo, 6);
	memcpy(this->uOut + 10, pFrom, 6);
	memcpy(this->uOut + 16, pAccess, 6);
	this->uOut[22] = (byte)(this->uSequence << 4);
	this->uOut[23] = (byte)(this->uSequence >> 4);
	this->uSequence = (this->uSequence + 1) & 0xFFF;
	return this->uOut + FRAME_HEADER;
}

bool WifiStation::SendManagement(const byte *pEnd)
{
	return this->Radio.Send(this->Radio.pContext, this->uOut, (uint)(pEnd - this->uOut), this->LowRate());
}

static byte *AddElement(byte *pOut, byte uElement, const void *pData, uint uBytes)
{
	pOut[0] = uElement;
	pOut[1] = (byte)uBytes;
	memcpy(pOut + 2, pData, uBytes);
	return pOut + 2 + uBytes;
}

static byte *AddRates(byte *pOut, const byte *pRates, uint uCount)
{
	const uint uFirst = (uCount < 8) ? uCount : 8; //More do not fit there, by the standard.
	pOut = AddElement(pOut, ELEMENT_RATES, pRates, uFirst);
	return (uCount > uFirst) ? AddElement(pOut, ELEMENT_MORE_RATES, pRates + uFirst, uCount - uFirst) : pOut;
}

//Asks who is there. Without a name, all networks answer that do not hide.
void WifiStation::SendProbe(const byte *pName, uint uNameBytes)
{
	byte *pOut = this->StartFrame(FRAME_PROBE, gEverybody, this->uAddress, gEverybody);
	const uint uFirst = (this->uChannel > 14) ? OLD_RATES : 0;
	pOut = AddElement(pOut, ELEMENT_NAME, pName, uNameBytes);
	pOut = AddRates(pOut, gRates + uFirst, RATES - uFirst);
	(void)this->SendManagement(pOut);
}

void WifiStation::SendAuthentication(void)
{
	byte *pOut = this->StartFrame(FRAME_AUTHENTICATION, this->Access.uAddress, this->uAddress, this->Access.uAddress);
	const byte uBody[6] = { 0, 0, 1, 0, 0, 0 };	//Open, the first message, no error.
	memcpy(pOut, uBody, sizeof(uBody));
	(void)this->SendManagement(pOut + sizeof(uBody));
	this->uStepTime = this->uNow;
}

void WifiStation::SendAssociation(void)
{
	const WIFIFOUND *pAccess = &this->Access;
	byte *pOut = this->StartFrame(FRAME_ASSOCIATION, pAccess->uAddress, this->uAddress, pAccess->uAddress);
	const uint uAbilities = ABILITY_NETWORK | (this->bKey ? ABILITY_PRIVATE : 0)
		| (pAccess->uAbilities & (ABILITY_SHORT_SLOT | ((this->uChannel > 14) ? 0 : ABILITY_SHORT_PREAMBLE)));
	pOut[0] = (byte)uAbilities;
	pOut[1] = (byte)(uAbilities >> 8);
	pOut[2] = 5;	//How many beacons this system sleeps at most.
	pOut[3] = 0;
	pOut = AddElement(pOut + 4, ELEMENT_NAME, pAccess->uName, pAccess->uNameBytes);

	byte uRates[RATES];
	uint uCount = 0;
	for(uint uIndex = 0; uIndex < pAccess->uRateCount; uIndex++)
	{
		const byte uRate = pAccess->uRates[uIndex] & 0x7F;
		if(RateBit(uRate) && uCount < RATES)
		{
			uRates[uCount++] = uRate;
		}
	}
	pOut = AddRates(pOut, uRates, uCount);
	if(this->bKey)
	{
		memcpy(pOut, gWifiSecurity, WIFI_SECURITY_BYTES);
		pOut += WIFI_SECURITY_BYTES;
	}
	pOut = this->AddFast(pOut, pAccess);
	(void)this->SendManagement(pOut);
	this->uStepTime = this->uNow;
}

void WifiStation::SendGoodbye(const byte *pAccess, uint uReason)
{
	byte *pOut = this->StartFrame(FRAME_GOODBYE, pAccess, this->uAddress, pAccess);
	pOut[0] = (byte)uReason;
	pOut[1] = 0;
	(void)this->SendManagement(pOut + 2);
}

//The access point keeps the frames for a station that sleeps.
void WifiStation::SendNull(bool bSleep)
{
	byte *pOut = this->StartFrame(FRAME_NULL, this->Access.uAddress, this->uAddress, this->Access.uAddress);
	this->uOut[1] = FRAME_TO_ACCESS | (bSleep ? FRAME_SLEEP : 0);
	(void)this->SendManagement(pOut);
	this->uSent = this->uNow;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void WifiStation::Connect(const byte *pName, uint uNameBytes, const byte *pKey, uint uNow)
{
	this->Disconnect(uNow);
	this->bWanted = true;
	this->uNameBytes = (uNameBytes < WIFI_MAX_NAME) ? uNameBytes : WIFI_MAX_NAME;
	memcpy(this->uName, pName, this->uNameBytes);
	this->bKey = (pKey != NULL);
	if(pKey)
	{
		memcpy(this->uKey, pKey, WIFI_KEY_BYTES);
	}
	this->uState = WIFI_SEARCHING;
	this->uNextSearch = this->uNow;
	for(uint uIndex = 0; uIndex < this->uFound; uIndex++)
	{
		this->Found[uIndex].uFailures = 0;
	}
}

void WifiStation::Disconnect(uint uNow)
{
	this->uNow = uNow;
	if(this->Link.bJoined)
	{
		if(this->bSearch)
		{
			(void)this->GoToChannel(this->Link.uChannel);
			this->uSearchAt = 0; //It starts again.
			this->bAway = false;
		}
		this->SendGoodbye(this->Access.uAddress, REASON_LEAVING);
		this->Log("Disconnected.");
	}
	this->Drop();
	memset(this->uKey, 0, sizeof(this->uKey));
	this->bWanted = false;
	this->bKey = false;
	this->uNameBytes = 0;
	this->uState = WIFI_IDLE;
	this->uError = WIFIERROR_NONE;
	this->uAttempts = 0;
	this->uKeyFailures = 0;
}

//Forgets the access point.
void WifiStation::Drop(void)
{
	this->ForgetKeys();
	this->ForgetSessions();
	this->bAuthenticated = false;
	this->bLeaving = false;
	this->bAway = false;
	if(this->Link.bJoining || this->Link.bJoined)
	{
		const bool bScan = this->Link.bScan;
		memset(&this->Link, 0, sizeof(this->Link));
		this->Link.bScan = bScan;
		(void)this->ChangeLink();
	}
}

//It did not work, or the connection was lost. Tries again after a while, but not with a password that is wrong.
void WifiStation::Fail(uint uWhy, const char *sWhy)
{
	this->Log("%s", sWhy);
	WIFIFOUND *pFound = this->FindAccess(this->Access.uAddress);
	if(pFound && uWhy != WIFIERROR_LOST)
	{
		pFound->uFailures++;
	}
	this->Drop();
	this->uError = uWhy;
	this->uState = WIFI_SEARCHING;
	if(uWhy == WIFIERROR_KEY && ++this->uKeyFailures >= KEY_FAILURES)
	{
		this->bWanted = false;
		this->uState = WIFI_FAILED;
		return;
	}
	this->uAttempts++;
	const uint uWait = this->uAttempts * RETRY_TIME;
	this->uNextSearch = this->uNow + ((uWait < RETRY_MAX) ? uWait : RETRY_MAX);
}

//The access point of the wanted network that promises the most. NULL if there is none.
WIFIFOUND *WifiStation::BestAccess(void)
{
	WIFIFOUND *pBest = NULL;
	int iBest = 0;
	bool bOther = false;
	for(uint uIndex = 0; uIndex < this->uFound; uIndex++)
	{
		WIFIFOUND *pFound = &this->Found[uIndex];
		if(pFound->uNameBytes != this->uNameBytes || memcmp(pFound->uName, this->uName, this->uNameBytes) != 0 || this->uNow - pFound->uSeen > RETRY_MAX)
		{
			continue;
		}
		if(pFound->uSecurity != (uint)(this->bKey ? WIFISECURITY_WPA2 : WIFISECURITY_OPEN))
		{
			bOther = true;
			continue;
		}
		const int iWorth = pFound->iSignal + ((pFound->uChannel > 14 && pFound->iSignal > -72) ? 15 : 0) - (int)pFound->uFailures * 10; //5 GHz has more room.
		if(!pBest || iWorth > iBest)
		{
			pBest = pFound;
			iBest = iWorth;
		}
	}
	if(!pBest)
	{
		this->uError = bOther ? WIFIERROR_SECURITY : WIFIERROR_NOT_FOUND;
	}
	return pBest;
}

//Joins the best access point that is known, or looks for one.
void WifiStation::TryNext(void)
{
	const uint uBefore = this->uError;
	const WIFIFOUND *pBest = this->BestAccess();
	if(pBest)
	{
		this->uError = uBefore;
		this->Join(pBest);
		return;
	}
	this->uError = uBefore; //Not known yet.
	this->StartSearch();
}

void WifiStation::Join(const WIFIFOUND *pAccess)
{
	char sName[WIFI_MAX_NAME + 1];
	this->Access = *pAccess;
	this->NameText(sName, sizeof(sName), pAccess->uName, pAccess->uNameBytes);
	const byte *pMac = pAccess->uAddress;
	this->Log("Joining \"%s\" at %02x:%02x:%02x:%02x:%02x:%02x, channel %u, signal %d dBm.", sName, pMac[0], pMac[1], pMac[2], pMac[3], pMac[4], pMac[5],
		pAccess->uChannel, pAccess->iSignal);

	this->ForgetKeys();
	this->ForgetSessions();
	this->uState = WIFI_JOINING;
	this->bAuthenticated = false;
	this->uTries = 0;
	this->iSignal = pAccess->iSignal;
	this->uLastSequence = 0xFFFF;
	memset(&this->Link, 0, sizeof(this->Link));
	this->Link.bJoining = true;
	memcpy(this->Link.uAddress, pAccess->uAddress, 6);
	this->Link.uChannel = pAccess->uChannel;
	this->Link.uBeaconTime = pAccess->uBeaconTime;
	this->Link.bShortSlot = pAccess->uChannel > 14 || (pAccess->uAbilities & ABILITY_SHORT_SLOT);
	this->Link.bShortPreamble = pAccess->uChannel <= 14 && (pAccess->uAbilities & ABILITY_SHORT_PREAMBLE);
	this->Link.bProtect = pAccess->bProtect;
	for(uint uIndex = 0; uIndex < pAccess->uRateCount; uIndex++)
	{
		if(pAccess->uRates[uIndex] & 0x80)
		{
			this->Link.uBasicRates |= RateBit(pAccess->uRates[uIndex] & 0x7F);
		}
	}
	if(!this->GoToChannel(pAccess->uChannel) || !this->ChangeLink())
	{
		this->Fail(WIFIERROR_ADAPTER, "The adapter does not answer.");
		return;
	}
	this->SendAuthentication();
}

uint WifiStation::WorkJoin(void)
{
	if(this->uState == WIFI_SECURING)
	{
		const uint uPassed = this->uNow - this->uStepStart;
		if(uPassed < KEYS_TIME)
		{
			return KEYS_TIME - uPassed;
		}
		if(this->bDerived)
		{
			this->SendGoodbye(this->Access.uAddress, REASON_LEAVING);
			this->Fail(WIFIERROR_KEY, "The access point did not accept the password.");
		}
		else{
			this->Fail(WIFIERROR_NO_ANSWER, "The access point did not start with the keys.");
		}
		return 0;
	}
	const uint uPassed = this->uNow - this->uStepTime;
	if(uPassed < ANSWER_TIME)
	{
		return ANSWER_TIME - uPassed;
	}
	if(++this->uTries >= ANSWER_TRIES)
	{
		this->Fail(WIFIERROR_NO_ANSWER, this->bAuthenticated ? "The access point does not answer to the association." : "The access point does not answer to the authentication.");
		return 0;
	}
	if(this->bAuthenticated)
	{
		this->SendAssociation();
	}
	else{
		this->SendAuthentication();
	}
	return ANSWER_TIME;
}

void WifiStation::ReadAuthentication(const byte *pFrame, uint uBytes)
{
	if(this->uState != WIFI_JOINING || this->bAuthenticated || uBytes < FRAME_HEADER + 6 || memcmp(pFrame + 10, this->Access.uAddress, 6) != 0)
	{
		return;
	}
	const byte *pBody = pFrame + FRAME_HEADER;
	if((pBody[0] | pBody[1]) != 0 || pBody[2] != 2)
	{
		return;
	}
	const uint uStatus = pBody[4] | ((uint)pBody[5] << 8);
	if(uStatus)
	{
		char sWhy[80];
		snprintf(sWhy, sizeof(sWhy), "The access point refused the authentication, status %u.", uStatus);
		this->Fail(WIFIERROR_REFUSED, sWhy);
		return;
	}
	this->Log("Authenticated.");
	this->bAuthenticated = true;
	this->uTries = 0;
	this->SendAssociation();
}

void WifiStation::ReadAssociation(const byte *pFrame, uint uBytes)
{
	if(this->uState != WIFI_JOINING || !this->bAuthenticated || uBytes < FRAME_HEADER + 6 || memcmp(pFrame + 10, this->Access.uAddress, 6) != 0)
	{
		return;
	}
	const byte *pBody = pFrame + FRAME_HEADER;
	const uint uStatus = pBody[2] | ((uint)pBody[3] << 8);
	if(uStatus)
	{
		char sWhy[80];
		snprintf(sWhy, sizeof(sWhy), "The access point refused the association, status %u.", uStatus);
		this->Fail(WIFIERROR_REFUSED, sWhy);
		return;
	}
	this->Link.bJoined = true;
	this->Link.uNumber = (pBody[4] | ((uint)pBody[5] << 8)) & 0x3FFF;
	//802.11n only if both have said that they can.
	for(const byte *pAt = pBody + 6, *pEnd = pFrame + uBytes; this->Radio.Ht.uStreams && this->Access.uStreams && this->Access.bKinds
		&& pEnd - pAt >= 2 && pEnd - pAt - 2 >= pAt[1]; pAt += 2 + pAt[1])
	{
		if(pAt[0] == ELEMENT_HT_ABILITIES)
		{
			this->Link.uStreams = (this->Radio.Ht.uStreams < this->Access.uStreams) ? this->Radio.Ht.uStreams : this->Access.uStreams;
			this->Link.bShortGi = this->Radio.Ht.bShortGi && this->Access.bShortGi;
		}
	}
	this->Log("Associated, number %u.", this->Link.uNumber);
	if(!this->ChangeLink())
	{
		this->Fail(WIFIERROR_ADAPTER, "The adapter does not answer.");
		return;
	}
	this->uStepStart = this->uNow;
	this->uBeacon = this->uNow;
	this->uSent = this->uNow;
	this->uRate = this->ChooseRate();
	this->uState = WIFI_SECURING;
	if(!this->bKey)
	{
		this->Complete();
	}
}

//From now on, frames with data can be sent and received.
void WifiStation::Complete(void)
{
	if(this->uState != WIFI_SECURING)
	{
		return; //Only new keys.
	}
	WIFIFOUND *pFound = this->FindAccess(this->Access.uAddress);
	if(pFound)
	{
		pFound->uFailures = 0;
	}
	this->uState = WIFI_CONNECTED;
	this->uError = WIFIERROR_NONE;
	this->uAttempts = 0;
	this->uKeyFailures = 0;
	this->uBeacon = this->uNow;
	this->uAsked = this->uNow;
	this->Log("Connected with %u MBit/s%s.", RateSpeed(this->uRate, this->Link.bShortGi) / 1000, this->Link.uStreams ? " (802.11n)" : "");
}

//The access point does not want us anymore.
void WifiStation::ReadGoodbye(const byte *pFrame, uint uBytes)
{
	if((!this->Link.bJoining && !this->Link.bJoined) || uBytes < FRAME_HEADER + 2 || memcmp(pFrame + 10, this->Access.uAddress, 6) != 0)
	{
		return;
	}
	const uint uReason = pFrame[FRAME_HEADER] | ((uint)pFrame[FRAME_HEADER + 1] << 8);
	char sWhy[80];
	if(this->uState == WIFI_SECURING && this->bDerived && !this->bInstalled)
	{
		snprintf(sWhy, sizeof(sWhy), "The access point did not accept the password, reason %u.", uReason);
		this->Fail(WIFIERROR_KEY, sWhy);
		return;
	}
	snprintf(sWhy, sizeof(sWhy), "The access point ended the connection, reason %u.", uReason);
	this->Fail((this->uState == WIFI_CONNECTED) ? WIFIERROR_LOST : WIFIERROR_REFUSED, sWhy);
}

//Looks if the access point is still there.
uint WifiStation::WorkConnected(void)
{
	this->uRate = this->ChooseRate();
	const uint uSilent = this->uNow - this->uBeacon;
	if(uSilent >= BEACON_LOST)
	{
		this->Fail(WIFIERROR_LOST, "The access point is not heard anymore.");
		return 0;
	}
	if(uSilent >= BEACON_ASK && this->uNow - this->uAsked >= 500)
	{
		this->uAsked = this->uNow;
		this->SendProbe(this->Access.uName, this->Access.uNameBytes);
	}
	if(this->uNow - this->uSent >= SILENT_TIME)
	{
		this->SendNull(false);
	}
	return 500;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void WifiStation::Input(byte *pFrame, uint uBytes, const WIFIRECEIVED *pReceived, uint uNow)
{
	this->uNow = uNow;
	if(uBytes >= 2 && pFrame[0] == FRAME_BLOCK_REQUEST)
	{
		this->ReadBlockRequest(pFrame, uBytes);	//It is shorter than the others.
		return;
	}
	if(uBytes < FRAME_HEADER || uBytes > WIFI_MAX_FRAME || (pFrame[0] & 3) != 0)
	{
		return;
	}
	const bool bOurs = memcmp(pFrame + 10, this->Access.uAddress, 6) == 0 && this->uState >= WIFI_JOINING;
	if(bOurs && pReceived->iSignal)
	{
		this->iSignal = (this->iSignal * 7 + pReceived->iSignal) / 8;
	}
	if((pFrame[0] & FRAME_KIND) == KIND_DATA)
	{
		if(bOurs && this->Link.bJoined)
		{
			//With 802.11n, those for this system alone can come in the wrong order.
			if(this->Link.uStreams && (pFrame[0] & DATA_QOS) && !(pFrame[0] & DATA_EMPTY) && uBytes >= FRAME_HEADER + QOS_BYTES
				&& memcmp(pFrame + 4, this->uAddress, 6) == 0)
			{
				this->Order(pFrame, uBytes, pFrame[FRAME_HEADER] & 0x0F);
			}
			else{
				(void)this->ReceiveData(pFrame, uBytes);
			}
		}
		return;
	}
	if((pFrame[0] & FRAME_KIND) != KIND_MANAGEMENT || (pFrame[1] & FRAME_ENCRYPTED))
	{
		return;
	}
	const bool bBeacon = (pFrame[0] == FRAME_BEACON || pFrame[0] == FRAME_PROBE_ANSWER);
	if(!bBeacon && memcmp(pFrame + 4, this->uAddress, 6) != 0 && !(pFrame[4] & 1))
	{
		return;
	}
	switch(pFrame[0])
	{
		case FRAME_BEACON:
		case FRAME_PROBE_ANSWER: this->ReadBeacon(pFrame, uBytes, pReceived); break;
		case FRAME_AUTHENTICATION: this->ReadAuthentication(pFrame, uBytes); break;
		case FRAME_ASSOCIATED: this->ReadAssociation(pFrame, uBytes); break;
		case FRAME_ACTION: this->ReadAction(pFrame, uBytes); break;
		case FRAME_GOODBYE:
		case FRAME_LEAVE: this->ReadGoodbye(pFrame, uBytes); break;
	}
}

uint WifiStation::Work(uint uNow)
{
	this->uNow = uNow;
	if(this->bSearch)
	{
		return this->WorkSearch();
	}
	switch(this->uState)
	{
		case WIFI_JOINING:
		case WIFI_SECURING:
		{
			const uint uJoin = this->WorkJoin();
			const uint uSessions = this->WorkSessions();
			return (uSessions < uJoin) ? uSessions : uJoin;
		}
		case WIFI_SEARCHING:
			if((int)(this->uNow - this->uNextSearch) < 0 && !this->bSearchAgain)
			{
				return this->uNextSearch - this->uNow;
			}
			this->TryNext();
			return 0;
	}
	if(this->bSearchAgain)
	{
		this->StartSearch();
		return 0;
	}
	if(this->uState != WIFI_CONNECTED)
	{
		return WIFI_NO_WORK;
	}
	const uint uConnected = this->WorkConnected();
	const uint uSessions = this->WorkSessions();
	return (uSessions < uConnected) ? uSessions : uConnected;
}

void WifiStation::GetStatus(WIFISTATUS *pOut) const
{
	memset(pOut, 0, sizeof(*pOut));
	pOut->uState = this->uState;
	pOut->uError = this->uError;
	pOut->bSearch = this->bSearch || this->bSearchAgain;
	this->NameText(pOut->sName, sizeof(pOut->sName), this->uName, this->uNameBytes);
	if(this->uState == WIFI_JOINING || this->uState == WIFI_SECURING || this->uState == WIFI_CONNECTED)
	{
		memcpy(pOut->uAddress, this->Access.uAddress, 6);
		pOut->uChannel = this->Access.uChannel;
		pOut->iSignal = this->iSignal;
		pOut->uSpeed = (this->uState == WIFI_CONNECTED) ? RateSpeed(this->uRate, this->Link.bShortGi) : 0;
		pOut->uSecurity = this->Access.uSecurity;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
