////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _IMAGING_JPG_CPP_
#define _IMAGING_JPG_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of JPG.h.

    A JPEG file is a row of segments, each after a marker (0xFF and a byte). The picture is in one to three or four components,
        usually brightness and two of color, and the color ones often have half the pixels. Each component is in blocks of 8 x 8,
        which are stored as the coefficients of a cosine transform, divided by a table of the file and compressed with Huffman
        codes. A scan has the codes of some components; a progressive picture has many scans, which give the coefficients bit by
        bit. So the coefficients of the whole picture are collected first, and turned into pixels when the last scan is read.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "JPG.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_COMPONENTS	4
#define MAX_SCANS		256		//A picture with more is not a picture: each one takes as long as the whole.
#define FAST_BITS		9		//Codes up to this long are found in one step.

//Where the k-th coefficient of the file is in a block.
static const byte gZigZag[64] = {
	 0,  1,  8, 16,  9,  2,  3, 10, 17, 24, 32, 25, 18, 11,  4,  5, 12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13,  6,  7, 14, 21, 28,
	35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63
};

typedef struct _tag_Jpg_Huffman {
	bool bThere;
	ushort uFast[1 << FAST_BITS];	//The length << 8 and the symbol, 0 for a longer code.
	int iEnd[17];					//The first value that is no code of this length.
	int iDelta[17];					//Added to a code of this length: its place in uSymbols.
	byte uSymbols[256];
} JPGHUFFMAN;

typedef struct _tag_Jpg_Component {
	byte uId;
	int iH, iV;				//Blocks of it in a unit of the picture, 1 to 4.
	int iTable;				//Of the divisors.
	int iWidth, iHeight;	//In pixels of its own.
	int iOwnX, iOwnY;		//Blocks that have pixels.
	int iBlocksX, iBlocksY;	//With those that fill up the last unit.
	short *pCoefficients;	//64 for each block.
	byte *pPlane;			//The pixels, iBlocksX * 8 in a row.
	ushort uDivisors[64];	//As they were at the first scan of it.
	bool bScanned;
	int iPrevious;			//The DC value of the block before.
	int iDC, iAC;			//The Huffman tables of the scan.
} JPGCOMPONENT;

typedef struct _tag_Jpg {
	const byte *pAt;
	const byte *pEnd;

	//The bits of a scan.
	uint uBits;				//From the top.
	int iBits;
	bool bMarker;			//pAt is at a marker, only zeros come after it.

	ushort uDivisors[4][64];
	bool bDivisors[4];
	JPGHUFFMAN DC[4];
	JPGHUFFMAN AC[4];
	JPGCOMPONENT Components[MAX_COMPONENTS];
	int iComponents;
	int iWidth, iHeight;
	int iMaxH, iMaxV;
	int iUnitsX, iUnitsY;
	bool bProgressive;
	uint uRestart;			//Units between restart markers, 0 for none.
	uint uEndOfBand;		//Blocks whose band is all zero.
	int iAdobe;				//The transform of Adobe, -1 without that segment.
	uint uOrientation;		//1 to 8, as in Exif.
} JPG;

////////////////////////////////////////////////////////////////////////////////////////////////////////

bool IsJPG(const byte *pData, uint uSize)
{
	return uSize >= 3 && pData[0] == 0xFF && pData[1] == 0xD8 && pData[2] == 0xFF;
}

static void FillBits(JPG *p)
{
	while(p->iBits <= 24)
	{
		uint uByte = 0;
		if(!p->bMarker && p->pAt < p->pEnd)
		{
			uByte = *p->pAt;
			if(uByte != 0xFF)
			{
				p->pAt++;
			}
			else if(p->pAt + 1 < p->pEnd && p->pAt[1] == 0)
			{
				p->pAt += 2;	//0xFF 0x00 is the byte 0xFF.
			}
			else{
				p->bMarker = true;
				uByte = 0;
			}
		}
		p->uBits |= uByte << (24 - p->iBits);
		p->iBits += 8;
	}
}

//The next iCount bits, 0 to 16.
static uint TakeBits(JPG *p, int iCount)
{
	if(iCount == 0)
	{
		return 0;
	}
	if(p->iBits < iCount)
	{
		FillBits(p);
	}
	const uint uValue = p->uBits >> (32 - iCount);
	p->uBits <<= iCount;
	p->iBits -= iCount;
	return uValue;
}

//-1 for bits that are no code.
static int TakeSymbol(JPG *p, const JPGHUFFMAN *pTable)
{
	if(p->iBits < 16)
	{
		FillBits(p);
	}
	const uint uFast = pTable->uFast[p->uBits >> (32 - FAST_BITS)];
	if(uFast)
	{
		p->uBits <<= uFast >> 8;
		p->iBits -= uFast >> 8;
		return uFast & 0xFF;
	}
	for(int iLength = FAST_BITS + 1; iLength <= 16; iLength++)
	{
		const int iCode = (int)(p->uBits >> (32 - iLength));
		if(iCode < pTable->iEnd[iLength])
		{
			p->uBits <<= iLength;
			p->iBits -= iLength;
			const int iPlace = iCode + pTable->iDelta[iLength];
			return (iPlace >= 0 && iPlace < 256) ? pTable->uSymbols[iPlace] : -1;
		}
	}
	return -1;
}

//A value of iSize bits: those that start with 0 are negative.
static int TakeValue(JPG *p, int iSize)
{
	const int iValue = (int)TakeBits(p, iSize);
	return (iSize && iValue < (1 << (iSize - 1))) ? iValue - (1 << iSize) + 1 : iValue;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool ReadHuffman(JPG *p, const byte *pData, uint uSize)
{
	while(uSize >= 17)
	{
		const uint uClass = pData[0] >> 4;
		const uint uNumber = pData[0] & 15;
		if(uClass > 1 || uNumber > 3)
		{
			return false;
		}
		uint uCount = 0;
		for(int iLength = 1; iLength <= 16; iLength++)
		{
			uCount += pData[iLength];
		}
		if(uCount > 256 || uSize < 17 + uCount)
		{
			return false;
		}
		JPGHUFFMAN *pTable = uClass ? &p->AC[uNumber] : &p->DC[uNumber];
		memset(pTable, 0, sizeof(JPGHUFFMAN));
		memcpy(pTable->uSymbols, pData + 17, uCount);

		//The codes are given out in order, and get one bit longer from one length to the next.
		int iCode = 0;
		int iPlace = 0;
		for(int iLength = 1; iLength <= 16; iLength++)
		{
			const int iOfThis = pData[iLength];
			if(iCode + iOfThis > (1 << iLength))
			{
				return false;
			}
			pTable->iDelta[iLength] = iPlace - iCode;
			for(int iOne = 0; iOne < iOfThis; iOne++, iCode++, iPlace++)
			{
				if(iLength <= FAST_BITS)
				{
					const int iFirst = iCode << (FAST_BITS - iLength);
					for(int iFill = 0; iFill < (1 << (FAST_BITS - iLength)); iFill++)
					{
						pTable->uFast[iFirst + iFill] = (ushort)((iLength << 8) | pTable->uSymbols[iPlace]);
					}
				}
			}
			pTable->iEnd[iLength] = iCode;
			iCode <<= 1;
		}
		pTable->bThere = true;
		pData += 17 + uCount;
		uSize -= 17 + uCount;
	}
	return uSize == 0;
}

static bool ReadDivisors(JPG *p, const byte *pData, uint uSize)
{
	while(uSize >= 65)
	{
		const uint uWide = pData[0] >> 4;
		const uint uNumber = pData[0] & 15;
		const uint uBytes = 1 + 64 * (uWide + 1);
		if(uWide > 1 || uNumber > 3 || uSize < uBytes)
		{
			return false;
		}
		for(int k = 0; k < 64; k++)
		{
			p->uDivisors[uNumber][gZigZag[k]] = uWide ? (ushort)((pData[1 + 2 * k] << 8) | pData[2 + 2 * k]) : pData[1 + k];
		}
		p->bDivisors[uNumber] = true;
		pData += uBytes;
		uSize -= uBytes;
	}
	return uSize == 0;
}

static uint ReadFrame(JPG *p, const byte *pData, uint uSize)
{
	if(uSize < 6 || p->iComponents)
	{
		return IMAGE_ERROR_DAMAGED;
	}
	if(pData[0] != 8)
	{
		return IMAGE_ERROR_UNSUPPORTED;
	}
	p->iHeight = (pData[1] << 8) | pData[2];
	p->iWidth = (pData[3] << 8) | pData[4];
	const int iComponents = pData[5];
	if(!p->iHeight)
	{
		return IMAGE_ERROR_UNSUPPORTED;		//The height comes after the first scan.
	}
	if(!p->iWidth || uSize < 6 + 3u * iComponents || !iComponents)
	{
		return IMAGE_ERROR_DAMAGED;
	}
	if(iComponents != 1 && iComponents != 3 && iComponents != 4)
	{
		return IMAGE_ERROR_UNSUPPORTED;
	}
	if(p->iWidth > IMAGE_MAX_SIZE || p->iHeight > IMAGE_MAX_SIZE || (uint)p->iWidth * (uint)p->iHeight > IMAGE_MAX_PIXELS)
	{
		return IMAGE_ERROR_SIZE;
	}
	for(int i = 0; i < iComponents; i++)
	{
		JPGCOMPONENT *pOne = &p->Components[i];
		pOne->uId = pData[6 + 3 * i];
		pOne->iH = pData[7 + 3 * i] >> 4;
		pOne->iV = pData[7 + 3 * i] & 15;
		pOne->iTable = pData[8 + 3 * i];
		if(pOne->iH < 1 || pOne->iH > 4 || pOne->iV < 1 || pOne->iV > 4 || pOne->iTable > 3)
		{
			return IMAGE_ERROR_DAMAGED;
		}
		p->iMaxH = (pOne->iH > p->iMaxH) ? pOne->iH : p->iMaxH;
		p->iMaxV = (pOne->iV > p->iMaxV) ? pOne->iV : p->iMaxV;
	}
	p->iComponents = iComponents;
	p->iUnitsX = (p->iWidth + 8 * p->iMaxH - 1) / (8 * p->iMaxH);
	p->iUnitsY = (p->iHeight + 8 * p->iMaxV - 1) / (8 * p->iMaxV);
	for(int i = 0; i < iComponents; i++)
	{
		JPGCOMPONENT *pOne = &p->Components[i];
		pOne->iWidth = (p->iWidth * pOne->iH + p->iMaxH - 1) / p->iMaxH;
		pOne->iHeight = (p->iHeight * pOne->iV + p->iMaxV - 1) / p->iMaxV;
		pOne->iOwnX = (pOne->iWidth + 7) / 8;
		pOne->iOwnY = (pOne->iHeight + 7) / 8;
		pOne->iBlocksX = p->iUnitsX * pOne->iH;
		pOne->iBlocksY = p->iUnitsY * pOne->iV;
		pOne->pCoefficients = (short *)malloc((uint)pOne->iBlocksX * pOne->iBlocksY * 64 * sizeof(short));
		if(!pOne->pCoefficients)
		{
			return IMAGE_ERROR_MEMORY;
		}
		memset(pOne->pCoefficients, 0, (uint)pOne->iBlocksX * pOne->iBlocksY * 64 * sizeof(short));
	}
	return IMAGE_OK;
}

//The orientation from the Exif segment that cameras write. 1 if it has none.
static uint ReadOrientation(const byte *pData, uint uSize)
{
	if(uSize < 14 || memcmp(pData, "Exif\0\0", 6) != 0)
	{
		return 1;
	}
	const byte *pTiff = pData + 6;
	const uint uTiff = uSize - 6;
	const bool bBig = pTiff[0] == 'M';
#define TIFF16(uAt)	(bBig ? (uint)((pTiff[uAt] << 8) | pTiff[(uAt) + 1]) : (uint)((pTiff[(uAt) + 1] << 8) | pTiff[uAt]))
#define TIFF32(uAt)	(bBig ? ((TIFF16(uAt) << 16) | TIFF16((uAt) + 2)) : ((TIFF16((uAt) + 2) << 16) | TIFF16(uAt)))
	const uint uFirst = TIFF32(4);
	if(uFirst > uTiff - 2)
	{
		return 1;
	}
	const uint uEntries = TIFF16(uFirst);
	for(uint uEntry = 0; uEntry < uEntries && uFirst + 2 + 12 * (uEntry + 1) <= uTiff; uEntry++)
	{
		const uint uAt = uFirst + 2 + 12 * uEntry;
		if(TIFF16(uAt) == 0x0112)
		{
			const uint uValue = TIFF16(uAt + 8);
			return (uValue >= 1 && uValue <= 8) ? uValue : 1;
		}
	}
#undef TIFF16
#undef TIFF32
	return 1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////

//One block of a scan that has all of each block.
static bool ReadBlock(JPG *p, JPGCOMPONENT *pOne, short *pBlock)
{
	const int iSize = TakeSymbol(p, &p->DC[pOne->iDC]);
	if(iSize < 0 || iSize > 15)
	{
		return false;
	}
	pOne->iPrevious = (short)(pOne->iPrevious + TakeValue(p, iSize));
	pBlock[0] = (short)pOne->iPrevious;
	for(int k = 1; k < 64; k++)
	{
		const int iSymbol = TakeSymbol(p, &p->AC[pOne->iAC]);
		if(iSymbol < 0)
		{
			return false;
		}
		const int iZeros = iSymbol >> 4;
		const int iBits = iSymbol & 15;
		if(!iBits)
		{
			if(iZeros != 15)
			{
				break;		//The rest is zero.
			}
			k += 15;
			continue;
		}
		k += iZeros;
		if(k > 63)
		{
			return false;
		}
		pBlock[gZigZag[k]] = (short)TakeValue(p, iBits);
	}
	return true;
}

//The first scan of a band of coefficients of a progressive picture: their bits from uLow up.
static bool ReadBandFirst(JPG *p, const JPGHUFFMAN *pTable, short *pBlock, int iFirst, int iLast, uint uLow)
{
	if(p->uEndOfBand)
	{
		p->uEndOfBand--;
		return true;
	}
	for(int k = iFirst; k <= iLast; k++)
	{
		const int iSymbol = TakeSymbol(p, pTable);
		if(iSymbol < 0)
		{
			return false;
		}
		const int iZeros = iSymbol >> 4;
		const int iBits = iSymbol & 15;
		if(!iBits)
		{
			if(iZeros < 15)
			{
				p->uEndOfBand = (1u << iZeros) + TakeBits(p, iZeros) - 1;	//This block is one of them.
				break;
			}
			k += 15;
			continue;
		}
		k += iZeros;
		if(k > iLast)
		{
			return false;
		}
		pBlock[gZigZag[k]] = (short)(TakeValue(p, iBits) * (1 << uLow));
	}
	return true;
}

//A coefficient that is not zero gets one more bit.
static void Refine(JPG *p, short *pValue, int iBit)
{
	if(TakeBits(p, 1) && !(*pValue & iBit))
	{
		*pValue = (short)(*pValue + ((*pValue > 0) ? iBit : -iBit));
	}
}

//A later scan of a band: the next bit of the coefficients that are there, and those that are new with this bit.
static bool ReadBandRefine(JPG *p, const JPGHUFFMAN *pTable, short *pBlock, int iFirst, int iLast, uint uLow)
{
	const int iBit = 1 << uLow;
	int k = iFirst;
	if(!p->uEndOfBand)
	{
		for(; k <= iLast; k++)
		{
			const int iSymbol = TakeSymbol(p, pTable);
			if(iSymbol < 0)
			{
				return false;
			}
			int iZeros = iSymbol >> 4;
			int iNew = 0;
			if(iSymbol & 15)
			{
				iNew = TakeBits(p, 1) ? iBit : -iBit;
			}
			else if(iZeros < 15)
			{
				p->uEndOfBand = (1u << iZeros) + TakeBits(p, iZeros);
				break;
			}
			//Past iZeros coefficients that are zero, those between them get their bit.
			for(; k <= iLast; k++)
			{
				short *pValue = &pBlock[gZigZag[k]];
				if(*pValue)
				{
					Refine(p, pValue, iBit);
				}
				else if(--iZeros < 0)
				{
					break;
				}
			}
			if(iNew && k <= iLast)
			{
				pBlock[gZigZag[k]] = (short)iNew;
			}
		}
	}
	if(p->uEndOfBand)
	{
		for(; k <= iLast; k++)
		{
			if(pBlock[gZigZag[k]])
			{
				Refine(p, &pBlock[gZigZag[k]], iBit);
			}
		}
		p->uEndOfBand--;
	}
	return true;
}

static void StartBits(JPG *p)
{
	p->uBits = 0;
	p->iBits = 0;
	p->bMarker = false;
	p->uEndOfBand = 0;
	for(int i = 0; i < p->iComponents; i++)
	{
		p->Components[i].iPrevious = 0;
	}
}

//pData is the header of the scan, p->pAt the codes after it.
static uint ReadScan(JPG *p, const byte *pData, uint uSize)
{
	const int iCount = uSize ? pData[0] : 0;
	if(!p->iComponents || iCount < 1 || iCount > p->iComponents || uSize < 4 + 2u * iCount)
	{
		return IMAGE_ERROR_DAMAGED;
	}
	const int iFirst = pData[1 + 2 * iCount];
	const int iLast = pData[2 + 2 * iCount];
	const uint uHigh = pData[3 + 2 * iCount] >> 4;
	const uint uLow = pData[3 + 2 * iCount] & 15;
	if(p->bProgressive && (iFirst > iLast || iLast > 63 || uHigh > 13 || uLow > 13 || (iFirst == 0) != (iLast == 0)
		|| (iFirst && iCount != 1)))
	{
		return IMAGE_ERROR_DAMAGED;
	}

	JPGCOMPONENT *pScan[MAX_COMPONENTS];
	for(int i = 0; i < iCount; i++)
	{
		pScan[i] = NULL;
		for(int iOne = 0; iOne < p->iComponents; iOne++)
		{
			if(p->Components[iOne].uId == pData[1 + 2 * i])
			{
				pScan[i] = &p->Components[iOne];
			}
		}
		if(!pScan[i])
		{
			return IMAGE_ERROR_DAMAGED;
		}
		pScan[i]->iDC = pData[2 + 2 * i] >> 4;
		pScan[i]->iAC = pData[2 + 2 * i] & 15;
		const bool bNeedsDC = !p->bProgressive || (!iFirst && !uHigh);
		const bool bNeedsAC = !p->bProgressive || iFirst;
		if(pScan[i]->iDC > 3 || pScan[i]->iAC > 3 || (bNeedsDC && !p->DC[pScan[i]->iDC].bThere)
			|| (bNeedsAC && !p->AC[pScan[i]->iAC].bThere))
		{
			return IMAGE_ERROR_DAMAGED;
		}
		if(!pScan[i]->bScanned)
		{
			if(!p->bDivisors[pScan[i]->iTable])
			{
				return IMAGE_ERROR_DAMAGED;
			}
			memcpy(pScan[i]->uDivisors, p->uDivisors[pScan[i]->iTable], sizeof(pScan[i]->uDivisors));
			pScan[i]->bScanned = true;
		}
	}

	//A scan of one component has only the blocks that have pixels of it, one by one. One of several has units of the picture, with
	//	all blocks of each component in it.
	const bool bAlone = iCount == 1;
	const int iUnitsX = bAlone ? pScan[0]->iOwnX : p->iUnitsX;
	const int iUnitsY = bAlone ? pScan[0]->iOwnY : p->iUnitsY;
	uint uUnit = 0;
	StartBits(p);
	for(int iY = 0; iY < iUnitsY; iY++)
	{
		for(int iX = 0; iX < iUnitsX; iX++, uUnit++)
		{
			if(p->uRestart && uUnit && uUnit % p->uRestart == 0)
			{
				//The bits start again after a marker RST0 to RST7.
				while(p->pAt + 1 < p->pEnd && !(p->pAt[0] == 0xFF && p->pAt[1] >= 0xD0 && p->pAt[1] <= 0xD7))
				{
					p->pAt++;
				}
				p->pAt += (p->pAt + 1 < p->pEnd) ? 2 : 0;
				StartBits(p);
			}
			for(int i = 0; i < iCount; i++)
			{
				JPGCOMPONENT *pOne = pScan[i];
				const int iAcross = bAlone ? 1 : pOne->iH;
				const int iDown = bAlone ? 1 : pOne->iV;
				for(int iV = 0; iV < iDown; iV++)
				{
					for(int iH = 0; iH < iAcross; iH++)
					{
						const int iBlockX = iX * iAcross + iH;
						const int iBlockY = iY * iDown + iV;
						short *pBlock = pOne->pCoefficients + ((uint)iBlockY * pOne->iBlocksX + iBlockX) * 64;
						bool bOk = true;
						if(!p->bProgressive)
						{
							bOk = ReadBlock(p, pOne, pBlock);
						}
						else if(iFirst)
						{
							bOk = uHigh ? ReadBandRefine(p, &p->AC[pOne->iAC], pBlock, iFirst, iLast, uLow)
								: ReadBandFirst(p, &p->AC[pOne->iAC], pBlock, iFirst, iLast, uLow);
						}
						else if(!uHigh)
						{
							const int iSize = TakeSymbol(p, &p->DC[pOne->iDC]);
							bOk = iSize >= 0 && iSize <= 15;
							if(bOk)
							{
								pOne->iPrevious = (short)(pOne->iPrevious + TakeValue(p, iSize));
								pBlock[0] = (short)(pOne->iPrevious * (1 << uLow));
							}
						}
						else if(TakeBits(p, 1))
						{
							pBlock[0] = (short)(pBlock[0] | (1 << uLow));
						}
						if(!bOk)
						{
							return IMAGE_ERROR_DAMAGED;
						}
					}
				}
			}
		}
	}
	return IMAGE_OK;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////

static byte Clamp(long long iValue)
{
	return (byte)((iValue < 0) ? 0 : (iValue > 255) ? 255 : iValue);
}

//The 8 values of one column or row, as the inverse cosine transform of Loeffler, Ligtenberg and Moschytz. The factors are
//	times 8192. pOut gets them before they are made smaller again.
static void Transform(const long long *pIn, int iStep, long long *pOut)
{
	const long long i0 = pIn[0], i1 = pIn[iStep], i2 = pIn[2 * iStep], i3 = pIn[3 * iStep];
	const long long i4 = pIn[4 * iStep], i5 = pIn[5 * iStep], i6 = pIn[6 * iStep], i7 = pIn[7 * iStep];

	const long long iRotate = (i2 + i6) * 4433;
	const long long iEven2 = iRotate - i6 * 15137;
	const long long iEven3 = iRotate + i2 * 6270;
	const long long iEven0 = (i0 + i4) * 8192;
	const long long iEven1 = (i0 - i4) * 8192;
	const long long a = iEven0 + iEven3, b = iEven1 + iEven2, c = iEven1 - iEven2, d = iEven0 - iEven3;

	const long long z5 = (i7 + i3 + i5 + i1) * 9633;
	const long long z1 = (i7 + i1) * -7373;
	const long long z2 = (i5 + i3) * -20995;
	const long long z3 = (i7 + i3) * -16069 + z5;
	const long long z4 = (i5 + i1) * -3196 + z5;
	const long long e = i7 * 2446 + z1 + z3;
	const long long f = i5 * 16819 + z2 + z4;
	const long long g = i3 * 25172 + z2 + z3;
	const long long h = i1 * 12299 + z1 + z4;

	pOut[0] = a + h;
	pOut[7] = a - h;
	pOut[1] = b + g;
	pOut[6] = b - g;
	pOut[2] = c + f;
	pOut[5] = c - f;
	pOut[3] = d + e;
	pOut[4] = d - e;
}

//The coefficients of one block to its 8 x 8 pixels.
static void MakeBlock(const short *pCoefficients, const ushort *pDivisors, byte *pOut, int iStride)
{
	long long iValues[64];
	long long iColumns[64];
	long long iLine[8];
	for(int i = 0; i < 64; i++)
	{
		iValues[i] = (long long)pCoefficients[i] * pDivisors[i];
	}
	for(int iX = 0; iX < 8; iX++)
	{
		Transform(iValues + iX, 8, iLine);
		for(int iY = 0; iY < 8; iY++)
		{
			iColumns[iY * 8 + iX] = (iLine[iY] + (1 << 10)) >> 11;
		}
	}
	for(int iY = 0; iY < 8; iY++)
	{
		Transform(iColumns + iY * 8, 1, iLine);
		for(int iX = 0; iX < 8; iX++)
		{
			pOut[iY * iStride + iX] = Clamp(((iLine[iX] + (1 << 17)) >> 18) + 128);
		}
	}
}

//Where a pixel of the picture is in a component, on one side: the two of its pixels around it, and how much of the second one
//	(of 256).
typedef struct _tag_Jpg_Place {
	ushort uFirst;
	ushort uSecond;
	ushort uPart;
} JPGPLACE;

static void Places(JPGPLACE *pOut, int iCount, int iFactor, int iMaximum, int iSize)
{
	for(int i = 0; i < iCount; i++)
	{
		int iAt = (2 * i + 1) * iFactor * 128 / iMaximum - 128;
		iAt = (iAt < 0) ? 0 : iAt;
		const int iFirst = (iAt >> 8 < iSize) ? iAt >> 8 : iSize - 1;
		pOut[i].uFirst = (ushort)iFirst;
		pOut[i].uSecond = (ushort)((iFirst + 1 < iSize) ? iFirst + 1 : iFirst);
		pOut[i].uPart = (ushort)(iAt & 0xFF);
	}
}

//The pixels, from the planes. pRows has room for one row of each component, of the width of the picture.
static void MakePixels(JPG *p, Image *pImage, byte *pRows, JPGPLACE *pAcross, JPGPLACE *pDown)
{
	const int iWidth = p->iWidth;
	const int iHeight = p->iHeight;
	for(int i = 0; i < p->iComponents; i++)
	{
		const JPGCOMPONENT *pOne = &p->Components[i];
		Places(pAcross + i * iWidth, iWidth, pOne->iH, p->iMaxH, pOne->iWidth);
		Places(pDown + i * iHeight, iHeight, pOne->iV, p->iMaxV, pOne->iHeight);
	}
	//Three components are brightness and color, unless the file says that they are red, green and blue.
	const bool bRGB = p->iComponents == 3 && (p->iAdobe == 0
		|| (p->Components[0].uId == 'R' && p->Components[1].uId == 'G' && p->Components[2].uId == 'B'));
	uint *pPixels = pImage->Pixels();
	const int iOutWidth = pImage->Width();
	for(int iY = 0; iY < iHeight; iY++)
	{
		for(int i = 0; i < p->iComponents; i++)
		{
			const JPGCOMPONENT *pOne = &p->Components[i];
			const JPGPLACE *pRow = &pDown[i * iHeight + iY];
			const byte *pTop = pOne->pPlane + (uint)pRow->uFirst * pOne->iBlocksX * 8;
			const byte *pBottom = pOne->pPlane + (uint)pRow->uSecond * pOne->iBlocksX * 8;
			byte *pLine = pRows + i * iWidth;
			if(pOne->iH == p->iMaxH && pOne->iV == p->iMaxV)
			{
				memcpy(pLine, pTop, iWidth);
				continue;
			}
			const JPGPLACE *pPlace = pAcross + i * iWidth;
			const uint uDown = pRow->uPart;
			for(int iX = 0; iX < iWidth; iX++, pPlace++)
			{
				const uint uAcross = pPlace->uPart;
				const uint uAbove = pTop[pPlace->uFirst] * (256 - uAcross) + pTop[pPlace->uSecond] * uAcross;
				const uint uBelow = pBottom[pPlace->uFirst] * (256 - uAcross) + pBottom[pPlace->uSecond] * uAcross;
				pLine[iX] = (byte)((uAbove * (256 - uDown) + uBelow * uDown + 32768) >> 16);
			}
		}
		for(int iX = 0; iX < iWidth; iX++)
		{
			uint uRed, uGreen, uBlue;
			if(p->iComponents == 1)
			{
				uRed = uGreen = uBlue = pRows[iX];
			}
			else if(bRGB)
			{
				uRed = pRows[iX];
				uGreen = pRows[iWidth + iX];
				uBlue = pRows[2 * iWidth + iX];
			}
			else{
				const int iLight = pRows[iX];
				const int iBlue = pRows[iWidth + iX] - 128;
				const int iRed = pRows[2 * iWidth + iX] - 128;
				uRed = Clamp(iLight + ((91881 * iRed + 32768) >> 16));
				uGreen = Clamp(iLight + ((32768 - 22554 * iBlue - 46802 * iRed) >> 16));
				uBlue = Clamp(iLight + ((116130 * iBlue + 32768) >> 16));
				if(p->iComponents == 4 && p->iAdobe != 2)
				{
					uRed = pRows[iX];
					uGreen = pRows[iWidth + iX];
					uBlue = pRows[2 * iWidth + iX];
				}
			}
			if(p->iComponents == 4)
			{
				//CMYK. Adobe, who writes them, stores 255 for no ink, others store 0.
				const uint uBlack = pRows[3 * iWidth + iX];
				if(p->iAdobe < 0)
				{
					uRed = (255 - uRed) * (255 - uBlack) / 255;
					uGreen = (255 - uGreen) * (255 - uBlack) / 255;
					uBlue = (255 - uBlue) * (255 - uBlack) / 255;
				}
				else{
					if(p->iAdobe == 2)	//YCCK: what came out of the colors is cyan, magenta and yellow the other way around.
					{
						uRed = 255 - uRed;
						uGreen = 255 - uGreen;
						uBlue = 255 - uBlue;
					}
					uRed = uRed * uBlack / 255;
					uGreen = uGreen * uBlack / 255;
					uBlue = uBlue * uBlack / 255;
				}
			}

			//Turned and mirrored, as the camera was held.
			const int iRight = iWidth - 1 - iX;
			const int iUp = iHeight - 1 - iY;
			int iToX = iX, iToY = iY;
			switch(p->uOrientation)
			{
				case 2: iToX = iRight; break;
				case 3: iToX = iRight; iToY = iUp; break;
				case 4: iToY = iUp; break;
				case 5: iToX = iY; iToY = iX; break;
				case 6: iToX = iUp; iToY = iX; break;
				case 7: iToX = iUp; iToY = iRight; break;
				case 8: iToX = iY; iToY = iRight; break;
			}
			pPixels[(uint)iToY * iOutWidth + iToX] = 0xFF000000u | (uRed << 16) | (uGreen << 8) | uBlue;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////

//All segments, until the end of the picture. A file that was cut off displays what is there.
static uint ReadSegments(JPG *p)
{
	uint uScans = 0;
	for(;;)
	{
		//To the next marker. Also past what is left of a scan.
		while(p->pAt + 1 < p->pEnd && !(p->pAt[0] == 0xFF && p->pAt[1] != 0 && p->pAt[1] != 0xFF
			&& !(p->pAt[1] >= 0xD0 && p->pAt[1] <= 0xD7)))
		{
			p->pAt++;
		}
		if(p->pAt + 1 >= p->pEnd || p->pAt[1] == 0xD9)
		{
			return uScans ? IMAGE_OK : IMAGE_ERROR_DAMAGED;
		}
		const byte uMarker = p->pAt[1];
		p->pAt += 2;
		if(uMarker == 0xD8 || uMarker == 0x01)
		{
			continue;	//Without a length.
		}
		const uint uLength = (p->pAt + 2 <= p->pEnd) ? (uint)((p->pAt[0] << 8) | p->pAt[1]) : 0;
		if(uLength < 2 || uLength > (uint)(p->pEnd - p->pAt))
		{
			return uScans ? IMAGE_OK : IMAGE_ERROR_DAMAGED;
		}
		const byte *pData = p->pAt + 2;
		const uint uSize = uLength - 2;
		p->pAt += uLength;

		uint uError = IMAGE_OK;
		if(uMarker == 0xC0 || uMarker == 0xC1 || uMarker == 0xC2)
		{
			p->bProgressive = uMarker == 0xC2;
			uError = ReadFrame(p, pData, uSize);
		}
		else if(uMarker == 0xC4)
		{
			uError = ReadHuffman(p, pData, uSize) ? IMAGE_OK : IMAGE_ERROR_DAMAGED;
		}
		else if(uMarker >= 0xC0 && uMarker <= 0xCF && uMarker != 0xC8)
		{
			uError = IMAGE_ERROR_UNSUPPORTED;	//Lossless, differential or arithmetic.
		}
		else if(uMarker == 0xDB)
		{
			uError = ReadDivisors(p, pData, uSize) ? IMAGE_OK : IMAGE_ERROR_DAMAGED;
		}
		else if(uMarker == 0xDD && uSize >= 2)
		{
			p->uRestart = (pData[0] << 8) | pData[1];
		}
		else if(uMarker == 0xE1 && p->uOrientation == 1)
		{
			p->uOrientation = ReadOrientation(pData, uSize);
		}
		else if(uMarker == 0xEE && uSize >= 12 && memcmp(pData, "Adobe", 5) == 0)
		{
			p->iAdobe = pData[11];
		}
		else if(uMarker == 0xDA)
		{
			if(++uScans > MAX_SCANS)
			{
				return IMAGE_ERROR_DAMAGED;
			}
			uError = ReadScan(p, pData, uSize);
		}
		if(uError != IMAGE_OK)
		{
			return uError;
		}
	}
}

uint DecodeJPG(const byte *pData, uint uSize, Image *pImage)
{
	pImage->Clear();
	JPG *p = (JPG *)malloc(sizeof(JPG));
	if(!p)
	{
		pImage->uError = IMAGE_ERROR_MEMORY;
		return IMAGE_ERROR_MEMORY;
	}
	memset(p, 0, sizeof(JPG));
	p->pAt = pData;
	p->pEnd = pData + uSize;
	p->iAdobe = -1;
	p->uOrientation = 1;

	uint uError = IsJPG(pData, uSize) ? ReadSegments(p) : IMAGE_ERROR_FORMAT;
	for(int i = 0; i < p->iComponents && uError == IMAGE_OK; i++)
	{
		JPGCOMPONENT *pOne = &p->Components[i];
		pOne->pPlane = (byte *)malloc((uint)pOne->iBlocksX * pOne->iBlocksY * 64);
		if(!pOne->pPlane)
		{
			uError = IMAGE_ERROR_MEMORY;
			break;
		}
		for(int iY = 0; iY < pOne->iBlocksY; iY++)
		{
			for(int iX = 0; iX < pOne->iBlocksX; iX++)
			{
				MakeBlock(pOne->pCoefficients + ((uint)iY * pOne->iBlocksX + iX) * 64, pOne->uDivisors,
					pOne->pPlane + (uint)iY * 8 * pOne->iBlocksX * 8 + iX * 8, pOne->iBlocksX * 8);
			}
		}
		//Not needed anymore, and the largest part of the memory.
		free(pOne->pCoefficients);
		pOne->pCoefficients = NULL;
	}

	if(uError == IMAGE_OK)
	{
		const bool bOnSide = p->uOrientation >= 5;
		byte *pRows = (byte *)malloc((uint)p->iWidth * p->iComponents);
		JPGPLACE *pAcross = (JPGPLACE *)malloc((uint)p->iWidth * p->iComponents * sizeof(JPGPLACE));
		JPGPLACE *pDown = (JPGPLACE *)malloc((uint)p->iHeight * p->iComponents * sizeof(JPGPLACE));
		if(!pRows || !pAcross || !pDown)
		{
			uError = IMAGE_ERROR_MEMORY;
		}
		else if(!pImage->Allocate(bOnSide ? p->iHeight : p->iWidth, bOnSide ? p->iWidth : p->iHeight))
		{
			uError = pImage->Error();
		}
		else{
			MakePixels(p, pImage, pRows, pAcross, pDown);
		}
		free(pRows);
		free(pAcross);
		free(pDown);
	}

	for(int i = 0; i < MAX_COMPONENTS; i++)
	{
		free(p->Components[i].pCoefficients);
		free(p->Components[i].pPlane);
	}
	free(p);
	pImage->uError = uError;
	return uError;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
