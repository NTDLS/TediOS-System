////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _WIFIFAST_CPP_
#define _WIFIFAST_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The part of WifiStation that 802.11n needs, see WifiStation.h.

    Its speed comes mostly from groups: an access point sends many frames one after the other without a pause (A-MPDU), and the chip answers once, with which
        of them have arrived. Before that, the access point asks if this system takes part ("block ack"). Those that did not arrive are sent again, later. So the
        frames can come in the wrong order, and are kept here until the missing ones are there, or are given up. They are decrypted only then, so that their
        packet numbers still only go up.
    A chip can also get several frames of Ethernet in one of 802.11 (A-MSDU). Everybody with 802.11n must be able to receive that.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "WifiFrames.h"
#include "WifiStation.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define NUMBERS				4096	//Of the frames, after that they start again.
#define MISSING_TIME		100		//Milliseconds that the frames after a missing one wait for it.
#define KIND_OF_TRAFFIC		0x0F	//In the first byte of the two for it.
#define STATUS_REFUSED		37
#define BUNDLE_HEADER		14		//Destination, source and length in front of each frame in a bundle.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint WifiStation::RateSpeed(uint uRate, bool bShortGi)
{
	static const uint uSpeeds[8] = { 6500, 13000, 19500, 26000, 39000, 52000, 58500, 65000 };
	if(!(uRate & WIFI_RATE_MCS))
	{
		return uRate * 500;
	}
	const uint uSpeed = uSpeeds[uRate & 7] * (((uRate & 8) != 0) ? 2 : 1);
	return bShortGi ? uSpeed * 10 / 9 : uSpeed;
}

//The number of 802.11n that works with this signal. 0 if the connection has none, or the signal is too weak for them.
uint WifiStation::ChooseFastRate(void) const
{
	static const signed char iSignals[8] = { -85, -81, -78, -75, -71, -67, -64, -62 };
	if(!this->Link.uStreams)
	{
		return 0;
	}
	const int iSecond = (this->Link.uStreams > 1) ? 4 : 0;	//Two streams want a better signal.
	for(uint uNumber = 8; uNumber-- > 0;)
	{
		if(this->iSignal >= iSignals[uNumber] + iSecond)
		{
			return WIFI_RATE_MCS | (uNumber + ((this->Link.uStreams > 1) ? 8 : 0));
		}
	}
	return 0;
}

//What the association says about 802.11n, if the adapter and the access point can do it.
byte *WifiStation::AddFast(byte *pOut, const WIFIFOUND *pAccess) const
{
	if(!this->Radio.Ht.uStreams || !pAccess->uStreams || !pAccess->bKinds)
	{
		return pOut;
	}
	const uint uAbilities = HT_NO_POWER_SAVING | (this->Radio.Ht.bShortGi ? HT_SHORT_GI : 0);
	pOut[0] = ELEMENT_HT_ABILITIES;
	pOut[1] = HT_ABILITIES_BYTES;
	memset(pOut + 2, 0, HT_ABILITIES_BYTES);
	pOut[2] = (byte)uAbilities;
	pOut[3] = (byte)(uAbilities >> 8);
	pOut[4] = this->Radio.Ht.uAmpdu;
	pOut[5] = 0xFF;		//The numbers 0 to 7,
	pOut[6] = (this->Radio.Ht.uStreams > 1) ? 0xFF : 0;	//and 8 to 15.
	pOut += 2 + HT_ABILITIES_BYTES;

	static const byte uKinds[9] = { ELEMENT_VENDOR, 7, 0x00, 0x50, 0xF2, 2, 0, 1, 0 };	//WMM.
	memcpy(pOut, uKinds, sizeof(uKinds));
	return pOut + sizeof(uKinds);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void WifiStation::ForgetSessions(void)
{
	for(uint uIndex = 0; uIndex < WIFI_SESSIONS; uIndex++)
	{
		WIFISESSION *pSession = &this->Sessions[uIndex];
		pSession->bUsed = false;
		pSession->uStored = 0;
		memset(pSession->uBytes, 0, sizeof(pSession->uBytes));
	}
}

//NULL if the frames of this kind of traffic do not come in groups.
WIFISESSION *WifiStation::FindSession(uint uKind)
{
	for(uint uIndex = 0; uIndex < WIFI_SESSIONS; uIndex++)
	{
		if(this->Sessions[uIndex].bUsed && this->Sessions[uIndex].uKind == uKind)
		{
			return &this->Sessions[uIndex];
		}
	}
	return NULL;
}

//Gives on the frames that follow without a gap.
void WifiStation::ReleaseReady(WIFISESSION *pSession)
{
	while(pSession->uStored)
	{
		const uint uSlot = pSession->uStart % WIFI_WINDOW;
		const uint uBytes = pSession->uBytes[uSlot];
		if(!uBytes)
		{
			return;
		}
		pSession->uBytes[uSlot] = 0;
		pSession->uStored--;
		pSession->uStart = (pSession->uStart + 1) % NUMBERS;
		pSession->uSince = this->uNow;
		(void)this->ReceiveData(pSession->uFrames[uSlot], uBytes);
	}
}

//The window moves on: what is before uNewStart is given on, what is missing there is not waited for anymore.
void WifiStation::Release(WIFISESSION *pSession, uint uNewStart)
{
	while(pSession->uStart != uNewStart && pSession->uStored)
	{
		const uint uSlot = pSession->uStart % WIFI_WINDOW;
		const uint uBytes = pSession->uBytes[uSlot];
		pSession->uStart = (pSession->uStart + 1) % NUMBERS;
		if(uBytes)
		{
			pSession->uBytes[uSlot] = 0;
			pSession->uStored--;
			(void)this->ReceiveData(pSession->uFrames[uSlot], uBytes);
		}
	}
	pSession->uStart = uNewStart;
	pSession->uSince = this->uNow;
	this->ReleaseReady(pSession);
}

//A frame with data of a kind of traffic. It is given on, or kept until those before it are there.
void WifiStation::Order(byte *pFrame, uint uBytes, uint uKind)
{
	WIFISESSION *pSession = this->FindSession(uKind);
	if(!pSession)
	{
		(void)this->ReceiveData(pFrame, uBytes);
		return;
	}
	const uint uNumber = (pFrame[22] | ((uint)pFrame[23] << 8)) >> 4;
	uint uAhead = (uNumber + NUMBERS - pSession->uStart) % NUMBERS;
	if(uAhead >= NUMBERS / 2)
	{
		return; //It has been given on already.
	}
	if(uAhead >= pSession->uSize)
	{
		this->Release(pSession, (uNumber + NUMBERS - pSession->uSize + 1) % NUMBERS);
		uAhead = (uNumber + NUMBERS - pSession->uStart) % NUMBERS;
	}
	if(uAhead == 0)
	{
		pSession->uStart = (pSession->uStart + 1) % NUMBERS;
		pSession->uSince = this->uNow;
		(void)this->ReceiveData(pFrame, uBytes);
		this->ReleaseReady(pSession);
		return;
	}
	const uint uSlot = uNumber % WIFI_WINDOW;
	if(pSession->uBytes[uSlot])
	{
		return; //Sent again.
	}
	if(uBytes > WIFI_SLOT_BYTES)
	{
		this->Release(pSession, (uNumber + 1) % NUMBERS);	//It can not be kept, so what is before it is not waited for.
		(void)this->ReceiveData(pFrame, uBytes);
		return;
	}
	if(!pSession->uStored)
	{
		pSession->uSince = this->uNow;
	}
	memcpy(pSession->uFrames[uSlot], pFrame, uBytes);
	pSession->uBytes[uSlot] = (ushort)uBytes;
	pSession->uStored++;
}

//Does not wait for the frames that are missing at the start anymore.
void WifiStation::SkipMissing(WIFISESSION *pSession)
{
	while(pSession->uStored && !pSession->uBytes[pSession->uStart % WIFI_WINDOW])
	{
		pSession->uStart = (pSession->uStart + 1) % NUMBERS;
	}
	this->ReleaseReady(pSession);
}

//Gives up on frames that take too long. Returns in how many milliseconds it wants to be called again, at the latest.
uint WifiStation::WorkSessions(void)
{
	uint uNext = WIFI_NO_WORK;
	for(uint uIndex = 0; uIndex < WIFI_SESSIONS; uIndex++)
	{
		WIFISESSION *pSession = &this->Sessions[uIndex];
		if(pSession->bUsed && pSession->uStored && this->uNow - pSession->uSince >= MISSING_TIME)
		{
			this->SkipMissing(pSession);
			pSession->uSince = this->uNow;
		}
		if(pSession->bUsed && pSession->uStored)
		{
			const uint uLeft = MISSING_TIME - (this->uNow - pSession->uSince);
			uNext = (uLeft < uNext) ? uLeft : uNext;
		}
	}
	return uNext;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The access point starts or ends the groups for a kind of traffic.
void WifiStation::ReadAction(const byte *pFrame, uint uBytes)
{
	const byte *pBody = pFrame + FRAME_HEADER;
	if(!this->Link.bJoined || !this->Link.uStreams || uBytes < FRAME_HEADER + 6 || pBody[0] != ACTION_BLOCKS
		|| memcmp(pFrame + 10, this->Access.uAddress, 6) != 0 || memcmp(pFrame + 4, this->uAddress, 6) != 0)
	{
		return;
	}
	if(pBody[1] == BLOCKS_END)
	{
		const uint uKind = pBody[3] >> 4;
		WIFISESSION *pSession = (pBody[3] & 0x08) ? this->FindSession(uKind) : NULL;	//0x08: it is the sender of the frames that ends it.
		if(pSession)
		{
			while(pSession->uStored)
			{
				this->SkipMissing(pSession);
			}
			pSession->bUsed = false;
		}
		return;
	}
	if(pBody[1] != BLOCKS_ADD || uBytes < FRAME_HEADER + 9)
	{
		return;
	}
	const uint uParameters = pBody[3] | ((uint)pBody[4] << 8);
	const uint uKind = (uParameters >> 2) & KIND_OF_TRAFFIC;
	const uint uWanted = uParameters >> 6;
	const uint uSize = (uWanted && uWanted < WIFI_WINDOW) ? uWanted : WIFI_WINDOW;
	WIFISESSION *pSession = this->FindSession(uKind);
	for(uint uIndex = 0; !pSession && uIndex < WIFI_SESSIONS; uIndex++)
	{
		pSession = this->Sessions[uIndex].bUsed ? NULL : &this->Sessions[uIndex];
	}
	if(!(uParameters & BLOCKS_AT_ONCE))
	{
		pSession = NULL;
	}
	if(pSession)
	{
		pSession->bUsed = true;
		pSession->uKind = uKind;
		pSession->uSize = uSize;
		pSession->uStart = (pBody[7] | ((uint)pBody[8] << 8)) >> 4;
		pSession->uStored = 0;
		pSession->uSince = this->uNow;
		memset(pSession->uBytes, 0, sizeof(pSession->uBytes));
	}
	const uint uStatus = pSession ? 0 : STATUS_REFUSED;
	const uint uAnswer = BLOCKS_AT_ONCE | (uKind << 2) | (uSize << 6);
	byte *pOut = this->StartFrame(FRAME_ACTION, this->Access.uAddress, this->uAddress, this->Access.uAddress);
	pOut[0] = ACTION_BLOCKS;
	pOut[1] = BLOCKS_ADD_ANSWER;
	pOut[2] = pBody[2];		//Its number for this question.
	pOut[3] = (byte)uStatus;
	pOut[4] = (byte)(uStatus >> 8);
	pOut[5] = (byte)uAnswer;
	pOut[6] = (byte)(uAnswer >> 8);
	pOut[7] = pBody[5];		//For how long, as it wants.
	pOut[8] = pBody[6];
	(void)this->SendManagement(pOut + 9);
}

//The access point gives up on the frames before a number.
void WifiStation::ReadBlockRequest(const byte *pFrame, uint uBytes)
{
	//Receiver, sender, then 2 bytes for the kind and 2 for the number.
	if(!this->Link.bJoined || uBytes < 20 || memcmp(pFrame + 4, this->uAddress, 6) != 0 || memcmp(pFrame + 10, this->Access.uAddress, 6) != 0)
	{
		return;
	}
	WIFISESSION *pSession = this->FindSession(pFrame[17] >> 4);
	const uint uStart = (pFrame[18] | ((uint)pFrame[19] << 8)) >> 4;
	if(pSession && (uStart + NUMBERS - pSession->uStart) % NUMBERS < NUMBERS / 2)
	{
		this->Release(pSession, uStart);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Several frames of Ethernet in one: each with destination, source and length in front, and filled up to 4 bytes.
bool WifiStation::ReceiveBundle(const byte *pData, uint uBytes, bool bEncrypted)
{
	static const byte uLlcStart[6] = { 0xAA, 0xAA, 0x03, 0x00, 0x00, 0x00 };
	//An attacker can turn a normal frame into a bundle, the bit for that is not protected. Its data starts like this then.
	if(uBytes < BUNDLE_HEADER + LLC_BYTES || memcmp(pData, uLlcStart, sizeof(uLlcStart)) == 0)
	{
		return false;
	}
	bool bAny = false;
	for(uint uAt = 0; uAt + BUNDLE_HEADER <= uBytes;)
	{
		byte *pPart = (byte *)pData + uAt;
		const uint uLength = ((uint)pPart[12] << 8) | pPart[13];
		if(uLength < LLC_BYTES || uLength > uBytes - uAt - BUNDLE_HEADER)
		{
			break;
		}
		byte *pInner = pPart + BUNDLE_HEADER;
		const bool bForUs = (pPart[0] & 1) || memcmp(pPart, this->uAddress, 6) == 0;
		const bool bKeys = pInner[6] == (ETHERTYPE_KEYS >> 8) && pInner[7] == (ETHERTYPE_KEYS & 0xFF);	//Those never come like this.
		if(bForUs && !bKeys && (memcmp(pInner, uLlcStart, 6) == 0 || (memcmp(pInner, uLlcStart, 5) == 0 && pInner[5] == 0xF8)))
		{
			byte uTo[6];
			byte uFrom[6];
			memcpy(uTo, pPart, 6);
			memcpy(uFrom, pPart + 6, 6);
			bAny = this->DeliverData(uTo, uFrom, pInner, uLength, bEncrypted) || bAny;
		}
		uAt += (BUNDLE_HEADER + uLength + 3) & ~3u;
	}
	return bAny;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
