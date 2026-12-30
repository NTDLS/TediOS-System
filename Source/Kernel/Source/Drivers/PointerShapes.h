////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _POINTERSHAPES_H_
#define _POINTERSHAPES_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What the mouse pointer can look like. The shapes are the .cur files in Pointers, which are part of the kernel. A .cur file with the same name,
        in the directory that "pointers:" of System\Preferences.yaml says, is used instead.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Types.H"
#include "../../../Common/SysCall.H"

#define POINTER_MAX_SIZE		32		//Width and height.

typedef struct _tag_Pointer_Shape {
	uint uWidth;
	uint uHeight;
	uint uHotX;							//The pixel that points.
	uint uHotY;
	uint uPixels[POINTER_MAX_SIZE * POINTER_MAX_SIZE];	//0xAARRGGBB, line by line, uWidth in each.
} POINTERSHAPE;

namespace PointerShapes {
	void Load(void);					//At the start, and when the preferences have changed.
	const POINTERSHAPE *Get(uint uShape);	//POINTER_*
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
