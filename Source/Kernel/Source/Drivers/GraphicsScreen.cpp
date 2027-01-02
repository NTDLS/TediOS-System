////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GRAPHICSSCREEN_CPP_
#define _GRAPHICSSCREEN_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See GraphicsScreen.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"

#include "GraphicsScreen.h"
#include "Consoles.h"
#include "Mouse.h"
#include "PS2Controller.h"
#include "SerialPort.h"
#include "TextScreen.h"

#include "../Core/BIOS.H"
#include "../Core/Efi.h"
#include "../Core/Paging.H"
#include "../Core/System.h"
#include "../Desktop/RemoteScreen.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static GraphicsScreen gGraphics;
GraphicsScreen *Graphics = &gGraphics;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The list of another driver, when one was registered since. Not while a picture is on the screen: the current mode can be in the list.
void GraphicsScreen::FindModes(void)
{
	const DISPLAYDEVICE *pDevice = Display::Device();
	if(this->pListed != pDevice && !this->pCurrent)
	{
		this->pListed = pDevice;
		this->Modes.uCount = 0;
		pDevice->ListModes(&this->Modes);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool GraphicsScreen::GetMode(uint uIndex, GRAPHICSMODE *pOut)
{
	this->FindModes();
	if(uIndex >= this->Modes.uCount)
	{
		return false;
	}
	memcpy(pOut, &this->Modes.Modes[uIndex].Size, sizeof(GRAPHICSMODE));
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void GraphicsScreen::SetTextMode(void)
{
	Mouse->Stop();
	const uint uFlags = KLock_Acquire(&gInputLock);
	this->bPointerVisible = false;
	this->bPointerDrawn = false; //It disappears together with everything else.
	this->bDrawing = false; //A process can have crashed in Draw().
	this->uPointerShape = POINTER_ARROW;
	KLock_Release(&gInputLock, uFlags);

	const DISPLAYDEVICE *pDevice = Display::Device();
	if(pDevice->SetTextMode)
	{
		pDevice->SetTextMode();
	}
	this->pCurrent = NULL;
	if(TextScreen::IsUsed())
	{
		TextScreen::Clear();
	}
	RemoteScreen::SizeChanged(0, 0);
	Serial->Log("Text mode");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//NULL if there is none with this size.
VIDEOMODE *GraphicsScreen::FindMode(uint uWidth, uint uHeight)
{
	this->FindModes();
	for(uint uIndex = 0; uIndex < this->Modes.uCount; uIndex++)
	{
		if(this->Modes.Modes[uIndex].Size.uWidth == uWidth && this->Modes.Modes[uIndex].Size.uHeight == uHeight)
		{
			return &this->Modes.Modes[uIndex];
		}
	}
	return NULL;
}

//A mode for a size that is not in the list. NULL if there is no graphics mode at all.
VIDEOMODE *GraphicsScreen::MakeMode(uint uWidth, uint uHeight)
{
	if(this->Modes.uCount == 0 || uWidth == 0 || uHeight == 0)
	{
		return NULL;
	}
	VIDEOMODE *pMade = &this->MadeModes[this->pCurrent == &this->MadeModes[0] ? 1 : 0];
	const DISPLAYDEVICE *pDevice = Display::Device();
	if(pDevice->MakeMode && pDevice->MakeMode(uWidth, uHeight, &this->Modes.Modes[0], pMade))
	{
		return pMade;
	}

	//The smallest one that it fits in, or else the largest one.
	const VIDEOMODE *pBest = NULL;
	bool bBestFits = false;
	for(uint uIndex = 0; uIndex < this->Modes.uCount; uIndex++)
	{
		const VIDEOMODE *pMode = &this->Modes.Modes[uIndex];
		const bool bFits = pMode->Size.uWidth >= uWidth && pMode->Size.uHeight >= uHeight;
		const uint uPixels = pMode->Size.uWidth * pMode->Size.uHeight;
		const uint uBestPixels = pBest ? pBest->Size.uWidth * pBest->Size.uHeight : 0;
		if(!pBest || (bFits && !bBestFits) || (bFits == bBestFits && (bFits ? uPixels < uBestPixels : uPixels > uBestPixels)))
		{
			pBest = pMode;
			bBestFits = bFits;
		}
	}
	memcpy(pMade, pBest, sizeof(VIDEOMODE));
	const uint uScreenWidth = pBest->Size.uWidth;
	const uint uScreenHeight = pBest->Size.uHeight;
	pMade->Size.uWidth = uWidth;
	pMade->Size.uHeight = uHeight;
	pMade->uShownWidth = uWidth;
	pMade->uShownHeight = uHeight;
	if(!bBestFits)
	{
		const bool bWide = uWidth * uScreenHeight > uHeight * uScreenWidth; //As high as it is wide, still.
		pMade->uShownWidth = bWide ? uScreenWidth : uWidth * uScreenHeight / uHeight;
		pMade->uShownHeight = bWide ? uHeight * uScreenWidth / uWidth : uScreenHeight;
		pMade->uShownWidth = pMade->uShownWidth ? pMade->uShownWidth : 1;
		pMade->uShownHeight = pMade->uShownHeight ? pMade->uShownHeight : 1;
	}
	const uint uLeft = (uScreenWidth - pMade->uShownWidth) / 2;
	const uint uTop = (uScreenHeight - pMade->uShownHeight) / 2;
	pMade->uOffset = uTop * pMade->uBytesPerLine + uLeft * ((pMade->Size.uBitsPerPixel + 7) / 8);
	pMade->uLeft += uLeft;
	pMade->uTop += uTop;
	return pMade;
}

bool GraphicsScreen::Start(uint uWidth, uint uHeight)
{
	VIDEOMODE *pMode = this->FindMode(uWidth, uHeight);
	return pMode && this->SetMode(pMode);
}

bool GraphicsScreen::StartAny(uint uWidth, uint uHeight)
{
	VIDEOMODE *pMode = this->FindMode(uWidth, uHeight);
	pMode = pMode ? pMode : this->MakeMode(uWidth, uHeight);
	return pMode && this->SetMode(pMode);
}

bool GraphicsScreen::SetMode(VIDEOMODE *pMode)
{
	const uint uWidth = pMode->Size.uWidth;
	const uint uHeight = pMode->Size.uHeight;
	this->ShowPointer(false);

	if(TextScreen::IsUsed())
	{
		TextScreen::Clear();
	}
	byte *pMemory = Display::Device()->SetMode(pMode);
	if(!pMemory)
	{
		this->SetTextMode(); //There is no way to know what state the failed call has left.
		return false;
	}

	this->pCurrent = pMode;
	this->pVideoMemory = pMemory + pMode->uOffset;
	Mouse->Start(uWidth, uHeight);
	RemoteScreen::SizeChanged(uWidth, uHeight);
	Serial->Log("Graphics mode: %u x %u, %u bits per pixel", uWidth, uHeight, pMode->Size.uBitsPerPixel);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void GraphicsScreen::Stop(void)
{
	Consoles::StopGraphics(Consoles::Current());
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint GraphicsScreen::ScreenBytes(void)
{
	return this->pCurrent ? this->pCurrent->Size.uWidth * ((this->pCurrent->Size.uBitsPerPixel + 7) / 8) * this->pCurrent->Size.uHeight : 0;
}

//A mode does not have to start at the first pixel of the screen.
void GraphicsScreen::Changed(uint uX, uint uY, uint uWidth, uint uHeight)
{
	Display::Changed(this->pCurrent->uLeft + uX, this->pCurrent->uTop + uY, uWidth, uHeight);
}

//The pointer must be hidden.
void GraphicsScreen::SaveScreen(byte *pOut)
{
	const uint uBytes = this->ScreenBytes() / this->pCurrent->Size.uHeight;
	for(uint uLine = 0; uLine < this->pCurrent->Size.uHeight; uLine++)
	{
		memcpy(pOut + uLine * uBytes, this->pVideoMemory + uLine * this->pCurrent->uBytesPerLine, uBytes);
	}
}

void GraphicsScreen::RestoreScreen(const byte *pIn)
{
	const uint uBytes = this->ScreenBytes() / this->pCurrent->Size.uHeight;
	for(uint uLine = 0; uLine < this->pCurrent->Size.uHeight; uLine++)
	{
		memcpy(this->pVideoMemory + uLine * this->pCurrent->uBytesPerLine, pIn + uLine * uBytes, uBytes);
	}
	this->Changed(0, 0, this->pCurrent->Size.uWidth, this->pCurrent->Size.uHeight);
	RemoteScreen::Restored();
}

void GraphicsScreen::ReadPixels(uint *pOut)
{
	const uint uPixelBytes = (this->pCurrent->Size.uBitsPerPixel + 7) / 8;
	for(uint uLine = 0; uLine < this->pCurrent->Size.uHeight; uLine++)
	{
		const byte *pIn = this->pVideoMemory + uLine * this->pCurrent->uBytesPerLine;
		for(uint uPixel = 0; uPixel < this->pCurrent->Size.uWidth; uPixel++)
		{
			uint uValue = 0;
			memcpy(&uValue, pIn, uPixelBytes);
			pIn += uPixelBytes;
			*pOut++ = this->GetColor(uValue);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool GraphicsScreen::GetCurrentMode(GRAPHICSMODE *pOut)
{
	if(!this->pCurrent)
	{
		return false;
	}
	memcpy(pOut, &this->pCurrent->Size, sizeof(GRAPHICSMODE));
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool GraphicsScreen::IsValid(const GRAPHICSIMAGE *pImage)
{
	return this->pCurrent
		&& pImage->uWidth > 0 && pImage->uWidth <= this->pCurrent->Size.uWidth
		&& pImage->uHeight > 0 && pImage->uHeight <= this->pCurrent->Size.uHeight
		&& pImage->uX <= this->pCurrent->Size.uWidth - pImage->uWidth
		&& pImage->uY <= this->pCurrent->Size.uHeight - pImage->uHeight;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Takes the highest bits of a color, and puts them where the card wants them.
static inline uint ConvertColor(uint uColor, const BOOTCOLOR *pColor)
{
	return ((uColor & 0xFF) >> (8 - pColor->uBits)) << pColor->uPosition;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint GraphicsScreen::GetPixelValue(uint uColor)
{
	return ConvertColor(uColor >> 16, &this->pCurrent->Red)
		| ConvertColor(uColor >> 8, &this->pCurrent->Green)
		| ConvertColor(uColor, &this->pCurrent->Blue);
}

//The other way around. The bits that the card does not have are those at the top again, so that white stays white.
static inline uint ColorPart(uint uValue, const BOOTCOLOR *pColor)
{
	uint uPart = ((uValue >> pColor->uPosition) << (8 - pColor->uBits)) & 0xFF;
	for(uint uBits = pColor->uBits; uBits < 8; uBits *= 2)
	{
		uPart |= uPart >> uBits;
	}
	return uPart;
}

uint GraphicsScreen::GetColor(uint uValue)
{
	return (ColorPart(uValue, &this->pCurrent->Red) << 16) | (ColorPart(uValue, &this->pCurrent->Green) << 8)
		| ColorPart(uValue, &this->pCurrent->Blue);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void GraphicsScreen::ErasePointer(void)
{
	if(!this->bPointerDrawn)
	{
		return;
	}
	this->bPointerDrawn = false;
	if(Display::Device()->MovePointer)
	{
		Display::Device()->MovePointer(false, 0, 0);
		return;
	}

	const uint uPixelBytes = (this->pCurrent->Size.uBitsPerPixel + 7) / 8;
	for(uint uLine = 0; uLine < this->uDrawnHeight; uLine++)
	{
		byte *pOut = this->pVideoMemory + ((this->uDrawnY + uLine) * this->pCurrent->uBytesPerLine) + (this->uDrawnX * uPixelBytes);
		memcpy(pOut, this->uSavedPixels + (uLine * POINTER_MAX_SIZE * uPixelBytes), this->uDrawnWidth * uPixelBytes);
	}
	this->Changed(this->uDrawnX, this->uDrawnY, this->uDrawnWidth, this->uDrawnHeight);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void GraphicsScreen::DrawPointer(void)
{
	const uint uPixelBytes = (this->pCurrent->Size.uBitsPerPixel + 7) / 8;
	const POINTERSHAPE *pShape = PointerShapes::Get(this->uPointerShape);

	this->uDrawnPointerX = this->PointerX();
	this->uDrawnPointerY = this->PointerY();
	const bool bNewShape = this->bPointerStale || !this->bPointerDrawn;
	this->bPointerStale = false;

	const DISPLAYDEVICE *pDevice = Display::Device();
	if(pDevice->MovePointer)
	{
		if(bNewShape)
		{
			pDevice->SetPointerShape(pShape);
		}
		pDevice->MovePointer(true, (int)(this->pCurrent->uLeft + this->uDrawnPointerX) - (int)pShape->uHotX,
			(int)(this->pCurrent->uTop + this->uDrawnPointerY) - (int)pShape->uHotY);
		this->bPointerDrawn = true;
		return;
	}

	//At the left and the top, a part of the shape can be off the screen.
	const uint uSkipX = (this->uDrawnPointerX < pShape->uHotX) ? pShape->uHotX - this->uDrawnPointerX : 0;
	const uint uSkipY = (this->uDrawnPointerY < pShape->uHotY) ? pShape->uHotY - this->uDrawnPointerY : 0;
	this->uDrawnX = this->uDrawnPointerX + uSkipX - pShape->uHotX;
	this->uDrawnY = this->uDrawnPointerY + uSkipY - pShape->uHotY;
	this->uDrawnWidth = this->pCurrent->uShownWidth - this->uDrawnX;
	this->uDrawnHeight = this->pCurrent->uShownHeight - this->uDrawnY;
	if(this->uDrawnWidth > pShape->uWidth - uSkipX)
	{
		this->uDrawnWidth = pShape->uWidth - uSkipX;
	}
	if(this->uDrawnHeight > pShape->uHeight - uSkipY)
	{
		this->uDrawnHeight = pShape->uHeight - uSkipY;
	}

	for(uint uLine = 0; uLine < this->uDrawnHeight; uLine++)
	{
		byte *pOut = this->pVideoMemory + ((this->uDrawnY + uLine) * this->pCurrent->uBytesPerLine) + (this->uDrawnX * uPixelBytes);
		byte *pSaved = this->uSavedPixels + (uLine * POINTER_MAX_SIZE * uPixelBytes);
		memcpy(pSaved, pOut, this->uDrawnWidth * uPixelBytes);

		const uint *pIn = pShape->uPixels + ((uLine + uSkipY) * pShape->uWidth) + uSkipX;
		for(uint uPixel = 0; uPixel < this->uDrawnWidth; uPixel++)
		{
			uint uColor = pIn[uPixel];
			const uint uAlpha = uColor >> 24;
			if(uAlpha == 0)
			{
				continue;
			}
			if(uAlpha < 255)
			{
				uint uBelow = 0;
				memcpy(&uBelow, pSaved + (uPixel * uPixelBytes), uPixelBytes);
				uBelow = this->GetColor(uBelow);
				uint uMixed = 0;
				for(uint uShift = 0; uShift < 24; uShift += 8)
				{
					uMixed |= ((((uColor >> uShift) & 0xFF) * uAlpha + ((uBelow >> uShift) & 0xFF) * (255 - uAlpha)) / 255) << uShift;
				}
				uColor = uMixed;
			}
			const uint uValue = this->GetPixelValue(uColor & 0x00FFFFFF);
			memcpy(pOut + (uPixel * uPixelBytes), &uValue, uPixelBytes);
		}
	}
	this->bPointerDrawn = true;
	this->Changed(this->uDrawnX, this->uDrawnY, this->uDrawnWidth, this->uDrawnHeight);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void GraphicsScreen::MovePointer(int iX, int iY)
{
	this->iPointerX = iX;
	this->iPointerY = iY;

	//One that the screen draws is not in the memory: it moves also while something is drawn there, and does not have to be erased first.
	const bool bBySelf = Display::Device()->MovePointer != NULL;
	if(this->bPointerVisible && (bBySelf || !this->bDrawing))
	{
		if(!bBySelf)
		{
			this->ErasePointer();
		}
		this->DrawPointer();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void GraphicsScreen::SetPointerShape(uint uShape)
{
	if(uShape >= POINTER_COUNT || uShape == this->uPointerShape)
	{
		return;
	}
	const uint uFlags = KLock_Acquire(&gInputLock);
	this->uPointerShape = uShape;
	this->bPointerStale = true;
	if(this->bPointerVisible)
	{
		this->MovePointer(this->iPointerX, this->iPointerY);
	}
	KLock_Release(&gInputLock, uFlags);
}

void GraphicsScreen::ReplacePointerShape(POINTERSHAPE *pShape, const POINTERSHAPE *pNew)
{
	const uint uFlags = KLock_Acquire(&gInputLock);
	memcpy(pShape, pNew, sizeof(POINTERSHAPE));
	this->bPointerStale = true;
	if(this->bPointerVisible)
	{
		this->MovePointer(this->iPointerX, this->iPointerY);
	}
	KLock_Release(&gInputLock, uFlags);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void GraphicsScreen::ShowPointer(bool bShow)
{
	if(!this->pCurrent || bShow == this->bPointerVisible)
	{
		return;
	}

	const uint uFlags = KLock_Acquire(&gInputLock);
	this->bPointerVisible = bShow;
	if(bShow)
	{
		this->DrawPointer();
	}
	else{
		this->ErasePointer();
	}
	KLock_Release(&gInputLock, uFlags);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool GraphicsScreen::HidePointerInMemory(void)
{
	if(!this->bPointerVisible || Display::Device()->MovePointer)
	{
		return false;
	}
	this->ShowPointer(false);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool GraphicsScreen::IsUnderPointer(const GRAPHICSIMAGE *pImage)
{
	return this->bPointerDrawn && !Display::Device()->MovePointer
		&& pImage->uX < this->uDrawnX + this->uDrawnWidth && this->uDrawnX < pImage->uX + pImage->uWidth
		&& pImage->uY < this->uDrawnY + this->uDrawnHeight && this->uDrawnY < pImage->uY + pImage->uHeight;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Where a part of the picture is on the screen: at the same place, unless the picture is made smaller.
void GraphicsScreen::ToShown(const GRAPHICSIMAGE *pImage, GRAPHICSIMAGE *pOut)
{
	const uint uWidth = this->pCurrent->Size.uWidth;
	const uint uHeight = this->pCurrent->Size.uHeight;
	const uint uShownWidth = this->pCurrent->uShownWidth;
	const uint uShownHeight = this->pCurrent->uShownHeight;
	pOut->pPixels = pImage->pPixels;
	pOut->uX = pImage->uX * uShownWidth / uWidth;
	pOut->uY = pImage->uY * uShownHeight / uHeight;
	pOut->uWidth = ((pImage->uX + pImage->uWidth) * uShownWidth + uWidth - 1) / uWidth - pOut->uX;
	pOut->uHeight = ((pImage->uY + pImage->uHeight) * uShownHeight + uHeight - 1) / uHeight - pOut->uY;
}

void GraphicsScreen::Draw(const GRAPHICSIMAGE *pImage)
{
	GRAPHICSIMAGE Shown;
	this->ToShown(pImage, &Shown);

	//The pointer stays where it is until this is done, so that it does not save or overwrite half finished pixels.
	uint uFlags = KLock_Acquire(&gInputLock);
	this->bDrawing = true;
	if(this->IsUnderPointer(&Shown))
	{
		this->ErasePointer();
	}
	KLock_Release(&gInputLock, uFlags);

	const uint uPixelBytes = (this->pCurrent->Size.uBitsPerPixel + 7) / 8;
	const bool bSameFormat = uPixelBytes == 4
		&& this->pCurrent->Red.uBits == 8 && this->pCurrent->Red.uPosition == 16
		&& this->pCurrent->Green.uBits == 8 && this->pCurrent->Green.uPosition == 8
		&& this->pCurrent->Blue.uBits == 8 && this->pCurrent->Blue.uPosition == 0;

	const uint uWidth = this->pCurrent->Size.uWidth;
	const uint uShownWidth = this->pCurrent->uShownWidth;
	const bool bSmaller = uShownWidth != uWidth || this->pCurrent->uShownHeight != this->pCurrent->Size.uHeight;
	for(uint uLine = Shown.uY; uLine < Shown.uY + Shown.uHeight; uLine++)
	{
		const uint uFrom = bSmaller ? uLine * this->pCurrent->Size.uHeight / this->pCurrent->uShownHeight : uLine;
		const uint *pIn = pImage->pPixels + (uFrom * uWidth);
		byte *pOut = this->pVideoMemory + (uLine * this->pCurrent->uBytesPerLine) + (Shown.uX * uPixelBytes);

		if(bSameFormat && !bSmaller)
		{
			memcpy(pOut, pIn + Shown.uX, Shown.uWidth * sizeof(uint));
			continue;
		}

		for(uint uPixel = Shown.uX; uPixel < Shown.uX + Shown.uWidth; uPixel++)
		{
			uint uValue = this->GetPixelValue(pIn[bSmaller ? uPixel * uWidth / uShownWidth : uPixel]);

			for(uint uByte = 0; uByte < uPixelBytes; uByte++)
			{
				*pOut++ = (byte)uValue;
				uValue >>= 8;
			}
		}
	}

	this->Changed(Shown.uX, Shown.uY, Shown.uWidth, Shown.uHeight);
	RemoteScreen::Drawn(pImage);

	uFlags = KLock_Acquire(&gInputLock);
	this->bDrawing = false;
	if(this->bPointerVisible && (!this->bPointerDrawn
		|| this->bPointerStale || this->uDrawnPointerX != this->PointerX() || this->uDrawnPointerY != this->PointerY()))
	{
		this->MovePointer(this->iPointerX, this->iPointerY);
	}
	KLock_Release(&gInputLock, uFlags);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool GraphicsScreen::GetFont(void *pOut)
{
	if(Efi::Info())
	{
		memcpy(pOut, TextScreen::Font(), GRAPHICS_FONT_BYTES);
		return true;
	}

	BIOSREGS Regs;
	memset(&Regs, 0, sizeof(Regs));
	Regs.eax = 0x1130;	//Get information about a font,
	Regs.ebx = 0x0600;	//	the one of 8 x 16 pixels.
	CallBIOS(BIOS_INT_VIDEO, &Regs);

	const uint uAddress = BIOS_LINEAR(Regs.es, Regs.ebp & 0xFFFF);
	if(uAddress < MEMORY_PAGE_SIZE || uAddress > 0x100000u - GRAPHICS_FONT_BYTES)
	{
		return false;
	}
	memcpy(pOut, PhysicalToPointer(uAddress), GRAPHICS_FONT_BYTES);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
