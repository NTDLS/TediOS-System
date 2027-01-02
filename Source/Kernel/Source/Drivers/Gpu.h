////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _GPU_H_
#define _GPU_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The graphics processor, when there is a driver for it (DRIVERKIND_GRAPHICS). It is not the display driver (Display.h), which says what the screen
        shows: this one works on pictures in memory by itself. See Documentation/Kernel/Graphics.md.

    The processor sees memory at addresses of its own. Memory is mapped there first, and what fills and copies takes those addresses. Pictures
        have 32 bits per pixel, and their lines are uPitch bytes apart.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Types.H"
#include "../Core/BootInfo.h"
#include "Display.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define GPU_MAX_COORDINATE		32767
#define GPU_MAX_PITCH			32764

//A rectangle of a picture in the memory of the graphics processor.
typedef struct _tag_Gpu_Picture {
	uint uAddress;		//Of the processor, from Map().
	uint uPitch;		//Bytes from one line to the next, a multiple of 4, up to GPU_MAX_PITCH.
	uint uLeft;
	uint uTop;
} GPUPICTURE;

//What a driver can do. Fill() and Copy() return when it is done, and false if it was not. Not in an interrupt.
typedef struct _tag_Gpu_Device {
	const char *sName;		//For people.
	//Makes memory of the kernel, which starts at a page, visible to the processor. The memory stays where it is until Unmap().
	bool (*Map)(const void *pMemory, uint uBytes, uint *pAddress);
	void (*Unmap)(uint uAddress, uint uBytes);
	bool (*Fill)(const GPUPICTURE *pTo, uint uWidth, uint uHeight, uint uColor);
	//The two rectangles must not overlap.
	bool (*Copy)(const GPUPICTURE *pTo, const GPUPICTURE *pFrom, uint uWidth, uint uHeight);
	//The display driver that uses it, NULL without one. It takes over once the fills and copies have proven right.
	const DISPLAYDEVICE *pDisplay;
} GPUDEVICE;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

namespace Gpu {
	//Starts the driver, if there is one, and checks what it draws. After DriverLoader::Find().
	bool Initialize(BootStatusMsg bootStatusMsg);
	const GPUDEVICE *Device(void);	//NULL without one that works.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
