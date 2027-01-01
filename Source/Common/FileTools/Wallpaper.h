////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETOOLS_WALLPAPER_H_
#define _FILETOOLS_WALLPAPER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The wallpaper of the desktop: a picture over its color. Desktop draws it and Preferences chooses it, both with this:

        WALLPAPER Chosen;
        Wallpaper::Load(&Chosen);
        Image Screen;
        if(Wallpaper::Render(&Screen, iWidth, iHeight, &Chosen, uColor, iWidth))
        {
            pPainter->DrawPixels(Rect(0, 0, iWidth, iHeight), Screen.Pixels(), iWidth, iHeight);
        }

    What is transparent in the picture displays the color of the desktop, so a PNG with transparency is a watermark.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Application/API.h"
#include "../Imaging/Image.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////

//Where the picture goes.
#define WALLPAPER_FILL			0	//Covers the whole desktop, what is too much is cut off. Its shape stays.
#define WALLPAPER_FIT			1	//All of it, as large as fits. Its shape stays.
#define WALLPAPER_STRETCH		2	//The size of the desktop.
#define WALLPAPER_CENTER		3	//Its own size, in the middle.
#define WALLPAPER_TILE			4	//Its own size, again and again from the top left.
#define WALLPAPER_BOTTOMRIGHT	5	//Its own size, in the corner, like a watermark.
#define WALLPAPER_MODES			6

typedef struct _tag_Wallpaper {
	char sPath[APPLICATION_MAX_PATH];	//Of a PNG, JPEG or BMP file, "" for none.
	uint uMode;							//WALLPAPER_*
	uint uOpacity;						//1 to 100 percent.
} WALLPAPER;

namespace Wallpaper {
	//From Settings.yaml of the desktop. Without them: none, WALLPAPER_FILL and 100.
	void Load(WALLPAPER *pOut);
	bool Save(const WALLPAPER *pWallpaper);		//False with FileSystem::LastErrorText().

	//What the user reads, like "Bottom right". "" for a number that is none.
	const char *ModeName(uint uMode);

	//The desktop of iWidth x iHeight pixels with the color and the wallpaper, in pOut as 0x00RRGGBB for Painter::DrawPixels().
	//iScreenWidth is the width of the real desktop: pass a smaller iWidth than that for a preview, and pictures that have their own
	//size are made smaller with it. False if there is no wallpaper or it can not be read, pOut is empty then.
	bool Render(Image *pOut, int iWidth, int iHeight, const WALLPAPER *pWallpaper, uint uColor, int iScreenWidth);
	//The same with a picture that is read already.
	bool Render(Image *pOut, int iWidth, int iHeight, const Image *pPicture, uint uMode, uint uOpacity, uint uColor, int iScreenWidth);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
