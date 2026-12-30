////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _WIFIKEYS_CPP_
#define _WIFIKEYS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See WifiStation.h. This file has the messages with the keys, and the frames with data.

    A key is never installed twice: the numbers of the packets would start again, and then the encryption can be broken. An access point that did not get an
        answer sends its message again, that only gets another answer.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"

#include "WifiFrames.h"
#include "WifiStation.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ETHERNET_HEADER		14
#define ETHERNET_MAX		1514
#define KEYS_HEADER			4
#define MAX_KEY_DATA		512
#define NO_TRAFFIC_KIND		16

//In front of every data of Ethernet, then the type follows. The second one is for some old protocols.
static const byte gLlc[6] = { 0xAA, 0xAA, 0x03, 0x00, 0x00, 0x00 };
static const byte gLlcTunnel[6] = { 0xAA, 0xAA, 0x03, 0x00, 0x00, 0xF8 };

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint Big16(const byte *pData)
{
	return ((uint)pData[0] << 8) | pData[1];
}

static void PutBig16(byte *pOut, uint uValue)
{
	pOut[0] = (byte)(uValue >> 8);
	pOut[1] = (byte)uValue;
}

static ui64 Big64(const byte *pData)
{
	ui64 uValue = 0;
	for(uint uByte = 0; uByte < 8; uByte++)
	{
		uValue = (uValue << 8) | pData[uByte];
	}
	return uValue;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void WifiStation::ForgetKeys(void)
{
	this->bPairKey = false;
	memset(&this->PairKey, 0, sizeof(this->PairKey));
	this->uPairSent = 0;
	memset(this->uPairReceived, 0, sizeof(this->uPairReceived));
	memset(this->bGroupKey, 0, sizeof(this->bGroupKey));
	memset(this->GroupKeys, 0, sizeof(this->GroupKeys));
	memset(this->uGroupBytes, 0, sizeof(this->uGroupBytes));
	memset(this->uGroupReceived, 0, sizeof(this->uGroupReceived));
	memset(this->uConfirmKey, 0, sizeof(this->uConfirmKey));
	memset(this->uWrapKey, 0, sizeof(this->uWrapKey));
	memset(this->uDataKey, 0, sizeof(this->uDataKey));
	this->bDerived = false;
	this->bInstalled = false;
	this->bReplayed = false;
	this->uReplay = 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Data.

bool WifiStation::SendData(const byte *pTo, const byte *pFrom, ushort uType, const byte *pData, uint uBytes, bool bEncrypt, uint uRate)
{
	//802.11n only has frames that say which kind of traffic they are: here it is always the normal one.
	const uint uHeader = FRAME_HEADER + (this->Link.uStreams ? QOS_BYTES : 0);
	byte *pOut = this->StartFrame(this->Link.uStreams ? (FRAME_DATA | DATA_QOS) : FRAME_DATA, this->Access.uAddress, pFrom, pTo);
	this->uOut[1] = FRAME_TO_ACCESS | (bEncrypt ? FRAME_ENCRYPTED : 0);
	if(this->Link.uStreams)
	{
		pOut[0] = 0;
		pOut[1] = 0;
		pOut += QOS_BYTES;
	}
	if(bEncrypt)
	{
		const ui64 uNumber = ++this->uPairSent;
		pOut[0] = (byte)uNumber;
		pOut[1] = (byte)(uNumber >> 8);
		pOut[2] = 0;
		pOut[3] = 0x20;		//The number has 6 bytes.
		pOut[4] = (byte)(uNumber >> 16);
		pOut[5] = (byte)(uNumber >> 24);
		pOut[6] = (byte)(uNumber >> 32);
		pOut[7] = (byte)(uNumber >> 40);
		pOut += CCMP_HEADER;
	}
	memcpy(pOut, gLlc, sizeof(gLlc));
	PutBig16(pOut + sizeof(gLlc), uType);
	memcpy(pOut + LLC_BYTES, pData, uBytes);
	uint uTotal = (uint)(pOut - this->uOut) + LLC_BYTES + uBytes;
	if(bEncrypt)
	{
		WifiCrypto::Seal(&this->PairKey, this->uOut, uHeader, LLC_BYTES + uBytes);
		uTotal += CCMP_MIC;
	}
	this->uSent = this->uNow;
	return this->Radio.Send(this->Radio.pContext, this->uOut, uTotal, uRate);
}

bool WifiStation::Send(const byte *pFrame, uint uBytes)
{
	if(this->uState != WIFI_CONNECTED || this->bAway || this->bLeaving || uBytes < ETHERNET_HEADER || uBytes > ETHERNET_MAX)
	{
		return false;
	}
	//For everybody: this goes to the access point, which sends it on. So it can have the fast rate too.
	return this->SendData(pFrame, pFrame + 6, (ushort)Big16(pFrame + 12), pFrame + ETHERNET_HEADER, uBytes - ETHERNET_HEADER, this->bKey, this->uRate);
}

//Decrypts a frame in place. *pBytes is what comes after the header, afterwards it is what comes after the CCMP header.
bool WifiStation::OpenFrame(byte *pFrame, uint uHeader, uint *pBytes, bool bGroup)
{
	if(*pBytes < CCMP_HEADER + CCMP_MIC)
	{
		return false;
	}
	const byte *pCcmp = pFrame + uHeader;
	const uint uKey = pCcmp[3] >> 6;
	const uint uKind = (pFrame[0] & DATA_QOS) ? (pFrame[FRAME_HEADER] & 0x0F) : NO_TRAFFIC_KIND;
	const ui64 uNumber = pCcmp[0] | ((ui64)pCcmp[1] << 8) | ((ui64)pCcmp[4] << 16) | ((ui64)pCcmp[5] << 24) | ((ui64)pCcmp[6] << 32) | ((ui64)pCcmp[7] << 40);
	if(!(pCcmp[3] & 0x20) || !(bGroup ? this->bGroupKey[uKey] : this->bPairKey))
	{
		return false;
	}
	ui64 *pLast = bGroup ? &this->uGroupReceived[uKey] : &this->uPairReceived[uKind];
	if(uNumber <= *pLast)
	{
		return false; //Someone sends an old one again.
	}
	const uint uData = *pBytes - CCMP_HEADER - CCMP_MIC;
	if(!WifiCrypto::Open(bGroup ? &this->GroupKeys[uKey] : &this->PairKey, pFrame, uHeader, uData))
	{
		return false;
	}
	*pLast = uNumber;
	*pBytes = uData;
	return true;
}

//A frame with data from the access point. False if it is dropped.
bool WifiStation::ReceiveData(byte *pFrame, uint uBytes)
{
	const bool bQos = (pFrame[0] & DATA_QOS) != 0;
	const uint uHeader = FRAME_HEADER + (bQos ? 2 : 0) + ((bQos && (pFrame[1] & FRAME_ORDER)) ? 4 : 0);
	const bool bGroup = (pFrame[4] & 1) != 0;
	const bool bPart = (pFrame[1] & FRAME_MORE_PARTS) || (pFrame[22] & 0x0F);
	const bool bBundle = bQos && uBytes >= uHeader && (pFrame[FRAME_HEADER] & QOS_BUNDLE);
	if((pFrame[0] & DATA_EMPTY) || (pFrame[1] & (FRAME_TO_ACCESS | FRAME_FROM_ACCESS)) != FRAME_FROM_ACCESS || uBytes < uHeader || bPart
		|| (bBundle && !this->Link.uStreams))
	{
		return false;
	}
	if((!bGroup && memcmp(pFrame + 4, this->uAddress, 6) != 0) || memcmp(pFrame + 16, this->uAddress, 6) == 0)
	{
		return false; //Not for us, or our own frame to everybody comes back.
	}
	const ushort uNumber = (ushort)(pFrame[22] | (pFrame[23] << 8));
	const bool bEncrypted = (pFrame[1] & FRAME_ENCRYPTED) != 0;
	uint uLeft = uBytes - uHeader;
	byte *pData = pFrame + uHeader;
	if(bEncrypted)
	{
		if(!this->OpenFrame(pFrame, uHeader, &uLeft, bGroup))
		{
			return false;
		}
		pData += CCMP_HEADER;
	}
	else if(!bGroup)
	{
		if((pFrame[1] & FRAME_AGAIN) && uNumber == this->uLastSequence)
		{
			return false; //The access point did not hear that it has arrived.
		}
		this->uLastSequence = uNumber;
	}
	if(bBundle)
	{
		return this->ReceiveBundle(pData, uLeft, bEncrypted);
	}
	if(uLeft < LLC_BYTES || (memcmp(pData, gLlc, sizeof(gLlc)) != 0 && memcmp(pData, gLlcTunnel, sizeof(gLlcTunnel)) != 0))
	{
		return false;
	}
	const uint uType = Big16(pData + sizeof(gLlc));
	if(uType == ETHERTYPE_KEYS)
	{
		if(!bGroup && this->bKey)
		{
			this->ReadKeyMessage(pData + LLC_BYTES, uLeft - LLC_BYTES, bEncrypted);
		}
		return true;
	}
	return this->DeliverData(pFrame + 4, pFrame + 16, pData, uLeft, bEncrypted);
}

//pData starts with the LLC header. The header of Ethernet ends where that one ends, so the data stays where it is.
bool WifiStation::DeliverData(const byte *pTo, const byte *pFrom, byte *pData, uint uBytes, bool bEncrypted)
{
	const uint uTotal = ETHERNET_HEADER + uBytes - LLC_BYTES;
	if(this->uState != WIFI_CONNECTED || bEncrypted != this->bKey || uTotal > ETHERNET_MAX)
	{
		return false;
	}
	byte uAddresses[12];
	memcpy(uAddresses, pTo, 6);
	memcpy(uAddresses + 6, pFrom, 6);
	byte *pEthernet = pData + LLC_BYTES - ETHERNET_HEADER;
	memcpy(pEthernet, uAddresses, sizeof(uAddresses));
	this->Radio.Deliver(this->Radio.pContext, pEthernet, uTotal);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Keys. pData is the message without its header of KEYS_HEADER bytes.

//Is it from someone who knows the password? uBytes is with the header, which the MIC is about too.
bool WifiStation::CheckMic(const byte *pData, uint uBytes) const
{
	byte uCopy[KEYS_HEADER + KEYS_DATA + MAX_KEY_DATA];
	byte uMic[SHA1_BYTES];
	if(!this->bDerived || uBytes > sizeof(uCopy))
	{
		return false;
	}
	memcpy(uCopy, pData - KEYS_HEADER, uBytes);
	memset(uCopy + KEYS_HEADER + KEYS_MIC, 0, 16);
	WifiCrypto::HmacSha1(this->uConfirmKey, sizeof(this->uConfirmKey), uCopy, uBytes, uMic);
	return memcmp(uMic, pData + KEYS_MIC, 16) == 0;
}

bool WifiStation::SendKeyMessage(const byte *pReplay, uint uInfo, const byte *pNonce, const byte *pKeyData, uint uKeyData, bool bEncrypt)
{
	byte uMessage[KEYS_HEADER + KEYS_DATA + 64];
	memset(uMessage, 0, sizeof(uMessage));
	uMessage[0] = 1;
	uMessage[1] = KEYS_TYPE;
	PutBig16(uMessage + 2, KEYS_DATA + uKeyData);
	byte *pBody = uMessage + KEYS_HEADER;
	pBody[KEYS_KIND] = KEYS_KIND_WPA2;
	PutBig16(pBody + KEYS_INFO, uInfo | METHOD_SHA1_AES | INFO_MIC);
	memcpy(pBody + KEYS_REPLAY, pReplay, 8);
	if(pNonce)
	{
		memcpy(pBody + KEYS_NONCE, pNonce, 32);
	}
	PutBig16(pBody + KEYS_DATA_BYTES, uKeyData);
	if(uKeyData)
	{
		memcpy(pBody + KEYS_DATA, pKeyData, uKeyData);
	}
	const uint uBytes = KEYS_HEADER + KEYS_DATA + uKeyData;
	byte uMic[SHA1_BYTES];
	WifiCrypto::HmacSha1(this->uConfirmKey, sizeof(this->uConfirmKey), uMessage, uBytes, uMic);
	memcpy(pBody + KEYS_MIC, uMic, 16);
	return this->SendData(this->Access.uAddress, this->uAddress, ETHERTYPE_KEYS, uMessage, uBytes, bEncrypt, this->LowRate());
}

void WifiStation::ReadKeyMessage(const byte *pMessage, uint uBytes, bool bEncrypted)
{
	if(uBytes < KEYS_HEADER + KEYS_DATA || pMessage[1] != KEYS_TYPE)
	{
		return;
	}
	const byte *pData = pMessage + KEYS_HEADER;
	const uint uTotal = KEYS_HEADER + Big16(pMessage + 2);
	const uint uKeyData = Big16(pData + KEYS_DATA_BYTES);
	const uint uInfo = Big16(pData + KEYS_INFO);
	if(uTotal > uBytes || uTotal < KEYS_HEADER + KEYS_DATA + uKeyData || uKeyData > MAX_KEY_DATA || pData[KEYS_KIND] != KEYS_KIND_WPA2
		|| !(uInfo & INFO_ANSWER) || (uInfo & (INFO_ERROR | INFO_REQUEST)) || (this->bPairKey && !bEncrypted && !(uInfo & INFO_MIC)))
	{
		return;
	}
	if((uInfo & INFO_METHOD) != METHOD_SHA1_AES)
	{
		this->Log("The access point sends its keys in a way that is not known, %u.", uInfo & INFO_METHOD);
		return;
	}
	const ui64 uNumber = Big64(pData + KEYS_REPLAY);
	if(this->bReplayed && uNumber <= this->uReplay)
	{
		return;
	}
	if(!(uInfo & INFO_MIC))
	{
		if(uInfo & INFO_PAIR)
		{
			this->ReadFirstKey(pData, bEncrypted);
		}
		return;
	}
	if(!this->CheckMic(pData, uTotal))
	{
		this->Log("A message with keys has a wrong MIC.");
		return;
	}
	this->bReplayed = true;
	this->uReplay = uNumber;
	if(!(uInfo & INFO_PACKED))
	{
		return;
	}
	if(uInfo & INFO_PAIR)
	{
		this->ReadThirdKey(pData, uKeyData, bEncrypted);
	}
	else{
		this->ReadGroupKey(pData, uKeyData, bEncrypted);
	}
}

//The access point starts. With its random number, our own, the addresses and the password, both sides can calculate the same keys.
void WifiStation::ReadFirstKey(const byte *pData, bool bEncrypted)
{
	const byte *pNonce = pData + KEYS_NONCE;
	if(!this->bDerived || memcmp(this->uOtherNonce, pNonce, sizeof(this->uOtherNonce)) != 0)
	{
		memcpy(this->uOtherNonce, pNonce, sizeof(this->uOtherNonce));
		this->Radio.Random(this->Radio.pContext, this->uOwnNonce, sizeof(this->uOwnNonce));
		byte uMix[76];
		const bool bFirst = memcmp(this->uAddress, this->Access.uAddress, 6) < 0;
		memcpy(uMix, bFirst ? this->uAddress : this->Access.uAddress, 6);
		memcpy(uMix + 6, bFirst ? this->Access.uAddress : this->uAddress, 6);
		const bool bOwnFirst = memcmp(this->uOwnNonce, this->uOtherNonce, 32) < 0;
		memcpy(uMix + 12, bOwnFirst ? this->uOwnNonce : this->uOtherNonce, 32);
		memcpy(uMix + 44, bOwnFirst ? this->uOtherNonce : this->uOwnNonce, 32);
		byte uKeys[48];
		WifiCrypto::Derive(this->uKey, sizeof(this->uKey), "Pairwise key expansion", uMix, sizeof(uMix), uKeys, sizeof(uKeys));
		memcpy(this->uConfirmKey, uKeys, 16);
		memcpy(this->uWrapKey, uKeys + 16, 16);
		memcpy(this->uDataKey, uKeys + 32, 16);
		memset(uKeys, 0, sizeof(uKeys));
		this->bDerived = true;
		this->bInstalled = false;
		this->Log("Keys: message 1 of 4 was received.");
	}
	//The RSN element is the same as in the association: nobody can have changed it on the way.
	(void)this->SendKeyMessage(pData + KEYS_REPLAY, INFO_PAIR, this->uOwnNonce, gWifiSecurity, WIFI_SECURITY_BYTES, bEncrypted);
}

//The access point has the same keys, so it knows the password. It also sends the key for the group.
void WifiStation::ReadThirdKey(const byte *pData, uint uKeyData, bool bEncrypted)
{
	if(memcmp(this->uOtherNonce, pData + KEYS_NONCE, sizeof(this->uOtherNonce)) != 0)
	{
		return;
	}
	if(!this->UseGroupKey(pData, uKeyData, true))
	{
		this->Fail(WIFIERROR_REFUSED, "The keys of the access point are not valid.");
		return;
	}
	(void)this->SendKeyMessage(pData + KEYS_REPLAY, INFO_PAIR | INFO_SECURE, NULL, NULL, 0, bEncrypted);
	if(!this->bInstalled)
	{
		WifiCrypto::SetKey(&this->PairKey, this->uDataKey);
		this->uPairSent = 0;
		memset(this->uPairReceived, 0, sizeof(this->uPairReceived));
		this->bPairKey = true;
		this->bInstalled = true;
		this->Log("Keys: message 3 of 4 was received, and the last one was sent.");
	}
	this->Complete();
}

//A new key for the group.
void WifiStation::ReadGroupKey(const byte *pData, uint uKeyData, bool bEncrypted)
{
	if(this->bInstalled && this->UseGroupKey(pData, uKeyData, false))
	{
		(void)this->SendKeyMessage(pData + KEYS_REPLAY, INFO_SECURE, NULL, NULL, 0, bEncrypted);
	}
}

//Unpacks the key for the group. bCheckSecurity: the RSN element of the access point must be there too, and the same as in its beacons.
bool WifiStation::UseGroupKey(const byte *pData, uint uKeyData, bool bCheckSecurity)
{
	byte uPlain[MAX_KEY_DATA];
	if(!WifiCrypto::Unwrap(this->uWrapKey, pData + KEYS_DATA, uKeyData, uPlain))
	{
		return false;
	}
	const uint uBytes = uKeyData - 8;
	bool bKeyFound = false;
	bool bSecurity = !bCheckSecurity;
	for(uint uAt = 0; uAt + 2 <= uBytes && uAt + 2 + uPlain[uAt + 1] <= uBytes; uAt += 2 + uPlain[uAt + 1])
	{
		const byte *pElement = uPlain + uAt;
		const uint uLength = pElement[1];
		if(pElement[0] == ELEMENT_SECURITY && !bSecurity)
		{
			const uint uKnown = this->Access.uSecurityBytes;
			const uint uCompared = (uKnown < sizeof(this->Access.uSecurityText)) ? uKnown : sizeof(this->Access.uSecurityText);
			bSecurity = uKnown == uLength + 2 && memcmp(pElement, this->Access.uSecurityText, uCompared) == 0;
		}
		else if(pElement[0] == ELEMENT_VENDOR && uLength == 6 + 16 && pElement[2] == 0x00 && pElement[3] == 0x0F && pElement[4] == 0xAC && pElement[5] == 1)
		{
			const uint uKey = pElement[6] & 3;
			bKeyFound = true;
			if(!this->bGroupKey[uKey] || memcmp(this->uGroupBytes[uKey], pElement + 8, 16) != 0)
			{
				const byte *pNumber = pData + KEYS_SEQUENCE;
				memcpy(this->uGroupBytes[uKey], pElement + 8, 16);
				WifiCrypto::SetKey(&this->GroupKeys[uKey], pElement + 8);
				this->uGroupReceived[uKey] = 0;
				for(uint uByte = 6; uByte-- > 0;)
				{
					this->uGroupReceived[uKey] = (this->uGroupReceived[uKey] << 8) | pNumber[uByte];
				}
				this->bGroupKey[uKey] = true;
				this->Log("Keys: the one for the group is number %u.", uKey);
			}
		}
	}
	memset(uPlain, 0, sizeof(uPlain));
	if(!bSecurity)
	{
		this->Log("Keys: the security of the access point is not what it said before.");
	}
	return bKeyFound && bSecurity;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
