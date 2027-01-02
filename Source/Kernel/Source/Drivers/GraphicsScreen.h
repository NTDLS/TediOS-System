////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GRAPHICSSCREEN_H_
#define _GRAPHICSSCREEN_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Graphics mode, on any screen: the display driver (Display.h) finds and sets the modes, this draws the pictures and the pointer.
        The screen is normally in text mode, a process can ask for graphics while it runs. Only the process on
        the console in front can, see Consoles.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Types.H"
#include "../../../Common/SysCall.H"
#include "Display.h"
#include "PointerShapes.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//All of it needs gDisplayLock, see Consoles.h. Only the pointer also moves in the interrupt of the mouse, so that has gInputLock.
class GraphicsScreen {
public:
	bool GetMode(uint uIndex, GRAPHICSMODE *pOut);	//Returns false if there are no more modes.

	//Only for the console in front, see Consoles.h: it takes the text console off and on the screen. Start() also
	//	changes the size, it returns false if the size is not available.
	bool Start(uint uWidth, uint uHeight);
	//Any other size too, for a desktop that somebody at another system looks at. Without a mode for it, the picture is in the middle of a larger one,
	//	or it is made smaller for the largest one.
	bool StartAny(uint uWidth, uint uHeight);
	void SetTextMode(void);

	//Returns the console of the current process to text mode, with everything that was printed in the meantime. Does
	//	nothing in text mode.
	void Stop(void);

	//For a console that goes to the background: the whole screen, as the card has it.
	uint ScreenBytes(void);
	void SaveScreen(byte *pOut);
	void RestoreScreen(const byte *pIn);
	void ReadPixels(uint *pOut);	//The whole screen as 0x00RRGGBB, without a pointer on it. Slow.
	void Changed(uint uX, uint uY, uint uWidth, uint uHeight);	//Something was drawn there, for Hyper-V.
	bool IsPointerShown(void) { return this->bPointerVisible; }
	uint PointerShape(void) { return this->uPointerShape; }	//POINTER_*

	bool GetCurrentMode(GRAPHICSMODE *pOut);		//Returns false in text mode.
	bool IsValid(const GRAPHICSIMAGE *pImage);		//Is this a part of the screen, and are we in graphics mode?

	//Copies a part of an image to the same place on the screen. Check it with IsValid() first.
	void Draw(const GRAPHICSIMAGE *pImage);

	//The pointer of the mouse. Every process starts without it.
	void ShowPointer(bool bShow);
	//For reading the memory: takes away a pointer that is drawn into it. True if it did, then ShowPointer(true) brings it back.
	bool HidePointerInMemory(void);
	void MovePointer(int iX, int iY);				//With gInputLock.
	void SetPointerShape(uint uShape);				//POINTER_*
	void ReplacePointerShape(POINTERSHAPE *pShape, const POINTERSHAPE *pNew); //For PointerShapes: it can be the one on the screen.

	bool GetFont(void *pOut);						//Gets the font of the text mode, GRAPHICS_FONT_BYTES in size.

private:
	void FindModes(void);
	VIDEOMODE *FindMode(uint uWidth, uint uHeight);
	VIDEOMODE *MakeMode(uint uWidth, uint uHeight);
	bool SetMode(VIDEOMODE *pMode);

	DISPLAYMODES Modes;		//Of the driver that pListed is.
	const DISPLAYDEVICE *pListed;
	VIDEOMODE MadeModes[2];	//By MakeMode(): the current one, and the next one.

	uint GetPixelValue(uint uColor);				//Translates 0x00RRGGBB to what the card wants.
	uint GetColor(uint uValue);						//And back.
	void DrawPointer(void);
	void ErasePointer(void);
	bool IsUnderPointer(const GRAPHICSIMAGE *pImage);
	void ToShown(const GRAPHICSIMAGE *pImage, GRAPHICSIMAGE *pOut);
	uint PointerX(void) { return this->iPointerX * this->pCurrent->uShownWidth / this->pCurrent->Size.uWidth; }		//On the screen.
	uint PointerY(void) { return this->iPointerY * this->pCurrent->uShownHeight / this->pCurrent->Size.uHeight; }

	//The interrupt of the mouse also uses these, with gInputLock. It only remembers the new position while Draw() is busy.
	volatile bool bPointerVisible;
	volatile bool bDrawing;
	int iPointerX;
	int iPointerY;
	uint uPointerShape;
	bool bPointerStale;		//The shape on the screen is not the current one any more.

	//The pointer that is on the screen now, and the pixels that were there before.
	volatile bool bPointerDrawn;
	uint uDrawnPointerX;	//Where the hot spot was.
	uint uDrawnPointerY;
	uint uDrawnX;
	uint uDrawnY;
	uint uDrawnWidth;		//Less than the whole pointer at the edges of the screen.
	uint uDrawnHeight;
	byte uSavedPixels[POINTER_MAX_SIZE * POINTER_MAX_SIZE * sizeof(uint)];

	VIDEOMODE *pCurrent;	//NULL in text mode.
	byte *pVideoMemory;
};

extern GraphicsScreen *Graphics;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
