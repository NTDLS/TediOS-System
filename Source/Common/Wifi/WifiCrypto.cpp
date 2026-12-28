////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _WIFICRYPTO_CPP_
#define _WIFICRYPTO_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See WifiCrypto.h.

    AES is done with a table for a whole round ("T table"), which is the usual way without special instructions. The kernel does not use SSE registers for
        itself, so the AES instructions of the processor are not an option.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../SHA1/SHA1.h"

#include "WifiCrypto.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SHA1_BLOCK			64
#define PASSWORD_ROUNDS		4096
#define AES_ROUNDS			10

static byte gSBox[256];
static byte gInverse[256];
static uint gRound[256];		//The substitution and the mixing of one byte. The other three places are the same, turned by 8 bits each.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Times x in the field that AES calculates in.
static byte Double(byte uValue)
{
	return (byte)((uValue << 1) ^ ((uValue & 0x80) ? 0x1B : 0));
}

static uint Turn(uint uValue, uint uBits)
{
	return (uValue << uBits) | (uValue >> (32 - uBits));
}

//Calculates the tables. The S box is the inverse of each number, and then a fixed mix of its bits.
void WifiCrypto::Initialize(void)
{
	byte uPower = 1;	//All numbers except 0, as powers of 3.
	byte uInverse = 1;	//The same backwards: always the inverse of uPower.
	do
	{
		uPower ^= Double(uPower);
		uInverse ^= uInverse << 1;
		uInverse ^= uInverse << 2;
		uInverse ^= uInverse << 4;
		uInverse ^= (uInverse & 0x80) ? 0x09 : 0;
		byte uMixed = uInverse;
		for(uint uBit = 1; uBit <= 4; uBit++)
		{
			uMixed ^= (byte)((uInverse << uBit) | (uInverse >> (8 - uBit)));
		}
		gSBox[uPower] = uMixed ^ 0x63;
	} while(uPower != 1);
	gSBox[0] = 0x63;
	for(uint uValue = 0; uValue < 256; uValue++)
	{
		const byte uSub = gSBox[uValue];
		const byte uTwice = Double(uSub);
		gInverse[uSub] = (byte)uValue;
		gRound[uValue] = uTwice | ((uint)uSub << 8) | ((uint)uSub << 16) | ((uint)(byte)(uTwice ^ uSub) << 24);
	}
}

void WifiCrypto::SetKey(AESKEY *pKey, const byte *pBytes)
{
	memcpy(pKey->uRounds, pBytes, AES_BLOCK);
	byte uRound = 1;
	for(uint uWord = 4; uWord < 44; uWord++)
	{
		uint uValue = pKey->uRounds[uWord - 1];
		if(uWord % 4 == 0)
		{
			uValue = Turn(uValue, 24);
			uValue = gSBox[uValue & 0xFF] | ((uint)gSBox[(uValue >> 8) & 0xFF] << 8) | ((uint)gSBox[(uValue >> 16) & 0xFF] << 16)
				| ((uint)gSBox[uValue >> 24] << 24);
			uValue ^= uRound;
			uRound = Double(uRound);
		}
		pKey->uRounds[uWord] = pKey->uRounds[uWord - 4] ^ uValue;
	}
}

void WifiCrypto::Encrypt(const AESKEY *pKey, const byte *pIn, byte *pOut)
{
	uint uState[4];
	uint uNext[4];
	memcpy(uState, pIn, AES_BLOCK);
	const uint *pRound = pKey->uRounds;
	for(uint uWord = 0; uWord < 4; uWord++)
	{
		uState[uWord] ^= pRound[uWord];
	}
	for(uint uRound = 1; uRound < AES_ROUNDS; uRound++)
	{
		pRound += 4;
		for(uint uWord = 0; uWord < 4; uWord++)
		{
			uNext[uWord] = gRound[uState[uWord] & 0xFF] ^ Turn(gRound[(uState[(uWord + 1) & 3] >> 8) & 0xFF], 8)
				^ Turn(gRound[(uState[(uWord + 2) & 3] >> 16) & 0xFF], 16) ^ Turn(gRound[uState[(uWord + 3) & 3] >> 24], 24) ^ pRound[uWord];
		}
		memcpy(uState, uNext, AES_BLOCK);
	}
	pRound += 4;
	for(uint uWord = 0; uWord < 4; uWord++)
	{
		uNext[uWord] = (gSBox[uState[uWord] & 0xFF] | ((uint)gSBox[(uState[(uWord + 1) & 3] >> 8) & 0xFF] << 8)
			| ((uint)gSBox[(uState[(uWord + 2) & 3] >> 16) & 0xFF] << 16) | ((uint)gSBox[uState[(uWord + 3) & 3] >> 24] << 24)) ^ pRound[uWord];
	}
	memcpy(pOut, uNext, AES_BLOCK);
}

//Only for Unwrap(), so it is short instead of fast.
void WifiCrypto::Decrypt(const AESKEY *pKey, const byte *pIn, byte *pOut)
{
	byte uState[AES_BLOCK];
	byte uMoved[AES_BLOCK];
	const byte *pRounds = (const byte *)pKey->uRounds;
	memcpy(uState, pIn, AES_BLOCK);
	for(uint uRound = AES_ROUNDS; ; uRound--)
	{
		for(uint uByte = 0; uByte < AES_BLOCK; uByte++)
		{
			uState[uByte] ^= pRounds[uRound * AES_BLOCK + uByte];
		}
		if(uRound == 0)
		{
			break;
		}
		for(uint uColumn = 0; uColumn < 4 && uRound < AES_ROUNDS; uColumn++)
		{
			byte *pColumn = uState + uColumn * 4;
			byte uTimes[4][4];	//Each byte times 1, 2, 4 and 8.
			for(uint uByte = 0; uByte < 4; uByte++)
			{
				uTimes[uByte][0] = pColumn[uByte];
				for(uint uPower = 1; uPower < 4; uPower++)
				{
					uTimes[uByte][uPower] = Double(uTimes[uByte][uPower - 1]);
				}
			}
			for(uint uByte = 0; uByte < 4; uByte++)
			{
				const byte *p0 = uTimes[uByte], *p1 = uTimes[(uByte + 1) & 3], *p2 = uTimes[(uByte + 2) & 3], *p3 = uTimes[(uByte + 3) & 3];
				pColumn[uByte] = p0[1] ^ p0[2] ^ p0[3] ^ p1[0] ^ p1[1] ^ p1[3] ^ p2[0] ^ p2[2] ^ p2[3] ^ p3[0] ^ p3[3]; //14, 11, 13 and 9.
			}
		}
		for(uint uByte = 0; uByte < AES_BLOCK; uByte++)
		{
			uMoved[(uByte + 4 * (uByte & 3)) & 15] = gInverse[uState[uByte]];
		}
		memcpy(uState, uMoved, AES_BLOCK);
	}
	memcpy(pOut, uState, AES_BLOCK);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A HMAC with a key: what SHA1 has calculated after the key, for the inner and the outer hash. For the many rounds of a password.
typedef struct _tag_Hmac_Key {
	SHA1_CTX Inner;
	SHA1_CTX Outer;
} HMACKEY;

static void PrepareHmac(HMACKEY *pHmac, const byte *pKey, uint uKeyBytes)
{
	byte uPad[SHA1_BLOCK];
	memset(uPad, 0, sizeof(uPad));
	if(uKeyBytes > SHA1_BLOCK)
	{
		SHA1_CTX Context;
		SHA1Init(&Context);
		SHA1Update(&Context, pKey, uKeyBytes);
		SHA1Final(uPad, &Context);
	}
	else{
		memcpy(uPad, pKey, uKeyBytes);
	}
	for(uint uByte = 0; uByte < SHA1_BLOCK; uByte++)
	{
		uPad[uByte] ^= 0x36;
	}
	SHA1Init(&pHmac->Inner);
	SHA1Update(&pHmac->Inner, uPad, SHA1_BLOCK);
	for(uint uByte = 0; uByte < SHA1_BLOCK; uByte++)
	{
		uPad[uByte] ^= 0x36 ^ 0x5C;
	}
	SHA1Init(&pHmac->Outer);
	SHA1Update(&pHmac->Outer, uPad, SHA1_BLOCK);
}

static void FinishHmac(const HMACKEY *pHmac, SHA1_CTX *pInner, byte *pOut)
{
	byte uDigest[SHA1_BYTES];
	SHA1Final(uDigest, pInner);
	SHA1_CTX Outer = pHmac->Outer;
	SHA1Update(&Outer, uDigest, SHA1_BYTES);
	SHA1Final(pOut, &Outer);
}

static void Hmac(const HMACKEY *pHmac, const byte *pData, uint uBytes, byte *pOut)
{
	SHA1_CTX Inner = pHmac->Inner;
	SHA1Update(&Inner, pData, uBytes);
	FinishHmac(pHmac, &Inner, pOut);
}

void WifiCrypto::HmacSha1(const byte *pKey, uint uKeyBytes, const void *pData, uint uBytes, byte *pOut)
{
	HMACKEY Key;
	PrepareHmac(&Key, pKey, uKeyBytes);
	Hmac(&Key, (const byte *)pData, uBytes, pOut);
}

void WifiCrypto::KeyFromPassword(const char *sPassword, const byte *pName, uint uNameBytes, byte *pOut)
{
	HMACKEY Key;
	PrepareHmac(&Key, (const byte *)sPassword, strlen(sPassword));
	for(uint uBlock = 0; uBlock * SHA1_BYTES < WIFI_KEY_BYTES; uBlock++)
	{
		const byte uNumber[4] = { 0, 0, 0, (byte)(uBlock + 1) };
		byte uRound[SHA1_BYTES];
		byte uSum[SHA1_BYTES];
		SHA1_CTX Inner = Key.Inner;
		SHA1Update(&Inner, pName, uNameBytes);
		SHA1Update(&Inner, uNumber, sizeof(uNumber));
		FinishHmac(&Key, &Inner, uRound);
		memcpy(uSum, uRound, SHA1_BYTES);
		for(uint uTurn = 1; uTurn < PASSWORD_ROUNDS; uTurn++)
		{
			Hmac(&Key, uRound, SHA1_BYTES, uRound);
			for(uint uByte = 0; uByte < SHA1_BYTES; uByte++)
			{
				uSum[uByte] ^= uRound[uByte];
			}
		}
		const uint uAt = uBlock * SHA1_BYTES;
		memcpy(pOut + uAt, uSum, (WIFI_KEY_BYTES - uAt < SHA1_BYTES) ? WIFI_KEY_BYTES - uAt : SHA1_BYTES);
	}
}

void WifiCrypto::Derive(const byte *pKey, uint uKeyBytes, const char *sText, const byte *pData, uint uBytes, byte *pOut, uint uOutBytes)
{
	HMACKEY Key;
	PrepareHmac(&Key, pKey, uKeyBytes);
	byte uCounter = 0;
	for(uint uAt = 0; uAt < uOutBytes; uAt += SHA1_BYTES, uCounter++)
	{
		byte uDigest[SHA1_BYTES];
		SHA1_CTX Inner = Key.Inner;
		SHA1Update(&Inner, (const byte *)sText, strlen(sText) + 1); //With its 0.
		SHA1Update(&Inner, pData, uBytes);
		SHA1Update(&Inner, &uCounter, 1);
		FinishHmac(&Key, &Inner, uDigest);
		memcpy(pOut + uAt, uDigest, (uOutBytes - uAt < SHA1_BYTES) ? uOutBytes - uAt : SHA1_BYTES);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool WifiCrypto::Unwrap(const byte *pKey, const byte *pIn, uint uBytes, byte *pOut)
{
	if(uBytes < 24 || uBytes % 8)
	{
		return false;
	}
	AESKEY Key;
	SetKey(&Key, pKey);
	const uint uParts = uBytes / 8 - 1;
	byte uBlock[AES_BLOCK];
	memcpy(uBlock, pIn, 8);
	memmove(pOut, pIn + 8, uParts * 8);
	for(uint uRound = 6; uRound-- > 0;)
	{
		for(uint uPart = uParts; uPart > 0; uPart--)
		{
			uint uCount = uParts * uRound + uPart;
			for(uint uByte = 8; uCount; uCount >>= 8)
			{
				uBlock[--uByte] ^= (byte)uCount;
			}
			memcpy(uBlock + 8, pOut + (uPart - 1) * 8, 8);
			Decrypt(&Key, uBlock, uBlock);
			memcpy(pOut + (uPart - 1) * 8, uBlock + 8, 8);
		}
	}
	for(uint uByte = 0; uByte < 8; uByte++)
	{
		if(uBlock[uByte] != 0xA6)
		{
			return false;
		}
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void XorBlock(byte *pBlock, const byte *pOther, uint uBytes)
{
	for(uint uByte = 0; uByte < uBytes; uByte++)
	{
		pBlock[uByte] ^= pOther[uByte];
	}
}

//Starts the checksum of a frame with its header, except what can change on the way. pCounter gets the block that is counted up for each block of data.
static void StartCcmp(const AESKEY *pKey, const byte *pFrame, uint uHeader, uint uData, byte *pSum, byte *pCounter)
{
	const bool bQos = (pFrame[0] & 0x80) != 0;
	const bool bFour = (pFrame[1] & 3) == 3;		//A frame between two access points has another address.
	const byte *pQos = pFrame + (bFour ? 30 : 24);
	const byte *pCcmp = pFrame + uHeader;

	byte uFirst[AES_BLOCK];
	uFirst[0] = 0x59;
	uFirst[1] = bQos ? (pQos[0] & 0x0F) : 0;
	memcpy(uFirst + 2, pFrame + 10, 6);
	uFirst[8] = pCcmp[7];			//The number of the packet, the highest byte first.
	uFirst[9] = pCcmp[6];
	uFirst[10] = pCcmp[5];
	uFirst[11] = pCcmp[4];
	uFirst[12] = pCcmp[1];
	uFirst[13] = pCcmp[0];
	uFirst[14] = (byte)(uData >> 8);
	uFirst[15] = (byte)uData;
	WifiCrypto::Encrypt(pKey, uFirst, pSum);

	byte uExtra[AES_BLOCK * 2];
	memset(uExtra, 0, sizeof(uExtra));
	uint uLength = 24;
	uExtra[2] = pFrame[0] & 0x8F;
	uExtra[3] = (pFrame[1] & (bQos ? 0x47 : 0xC7)) | 0x40;
	memcpy(uExtra + 4, pFrame + 4, 18);
	uExtra[22] = pFrame[22] & 0x0F;
	if(bFour)
	{
		memcpy(uExtra + uLength, pFrame + 24, 6);
		uLength += 6;
	}
	if(bQos)
	{
		uExtra[uLength] = pQos[0] & 0x0F;
		uLength += 2;
	}
	uExtra[1] = (byte)(uLength - 2);
	XorBlock(pSum, uExtra, AES_BLOCK);
	WifiCrypto::Encrypt(pKey, pSum, pSum);
	XorBlock(pSum, uExtra + AES_BLOCK, AES_BLOCK);
	WifiCrypto::Encrypt(pKey, pSum, pSum);

	memcpy(pCounter, uFirst, AES_BLOCK);
	pCounter[0] = 0x01;
	pCounter[14] = 0;
	pCounter[15] = 0;
}

//Encrypts or decrypts the data and calculates its checksum, always that of what can be read. pMic gets the checksum as it is in the frame.
static void RunCcmp(const AESKEY *pKey, byte *pData, uint uData, byte *pSum, byte *pCounter, bool bSeal, byte *pMic)
{
	byte uStream[AES_BLOCK];
	byte uFirstStream[AES_BLOCK];
	WifiCrypto::Encrypt(pKey, pCounter, uFirstStream);
	uint uBlock = 1;
	for(uint uAt = 0; uAt < uData; uAt += AES_BLOCK, uBlock++)
	{
		const uint uBytes = (uData - uAt < AES_BLOCK) ? uData - uAt : AES_BLOCK;
		pCounter[14] = (byte)(uBlock >> 8);
		pCounter[15] = (byte)uBlock;
		WifiCrypto::Encrypt(pKey, pCounter, uStream);
		if(bSeal)
		{
			XorBlock(pSum, pData + uAt, uBytes);
		}
		XorBlock(pData + uAt, uStream, uBytes);
		if(!bSeal)
		{
			XorBlock(pSum, pData + uAt, uBytes);
		}
		WifiCrypto::Encrypt(pKey, pSum, pSum);
	}
	memcpy(pMic, pSum, CCMP_MIC);
	XorBlock(pMic, uFirstStream, CCMP_MIC);
}

void WifiCrypto::Seal(const AESKEY *pKey, byte *pFrame, uint uHeader, uint uData)
{
	byte uSum[AES_BLOCK];
	byte uCounter[AES_BLOCK];
	byte *pData = pFrame + uHeader + CCMP_HEADER;
	StartCcmp(pKey, pFrame, uHeader, uData, uSum, uCounter);
	RunCcmp(pKey, pData, uData, uSum, uCounter, true, pData + uData);
}

bool WifiCrypto::Open(const AESKEY *pKey, byte *pFrame, uint uHeader, uint uData)
{
	byte uSum[AES_BLOCK];
	byte uCounter[AES_BLOCK];
	byte uMic[CCMP_MIC];
	byte *pData = pFrame + uHeader + CCMP_HEADER;
	StartCcmp(pKey, pFrame, uHeader, uData, uSum, uCounter);
	RunCcmp(pKey, pData, uData, uSum, uCounter, false, uMic);
	byte uDifferent = 0;
	for(uint uByte = 0; uByte < CCMP_MIC; uByte++)
	{
		uDifferent |= uMic[uByte] ^ pData[uData + uByte];
	}
	return uDifferent == 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
