////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _EXPLORE_DESKTOP_CPP_
#define _EXPLORE_DESKTOP_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Desktop: the desktop with icons and a taskbar, see Desktop.h. Start it from the shell: "\apps\desktop\desktop". Task, End Session, Exit ends it,
        and the applications on its desktop with it.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/sprintf.H"
#include "Desktop.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Does the screen have this size? When somebody at another system looks at it, the desktop can have another one than it asked for.
static bool HasSize(uint uWidth, uint uHeight)
{
	GRAPHICSMODE Mode;
	for(uint uIndex = 0; Graphics::GetMode(uIndex, &Mode); uIndex++)
	{
		if(Mode.uWidth == uWidth && Mode.uHeight == uHeight)
		{
			return true;
		}
	}
	return false;
}

int DesktopMain(void)
{
	SYSDESKTOPINFO Info;
	if(Desktop::GetInfo(&Info))
	{
		printf("Desktop is running already: start applications with Task, Run...\n");
		return 1;
	}
	uint uWidth, uHeight;
	DesktopSettings::Resolution(&uWidth, &uHeight);
	if(!Application::CreateDesktop(DesktopSettings::Color(), uWidth, uHeight))
	{
		return 1;
	}

	const int iWidth = Application::DesktopWidth();
	const int iHeight = Application::DesktopHeight();
	if(!HasSize(uWidth, uHeight))
	{
		printf("The desktop is %d x %d: this screen has no %u x %u. \"VidTest Modes\" lists the sizes that it has.\n", iWidth, iHeight, uWidth, uHeight);
	}
	Desktop::SetWorkArea(0, 0, iWidth, iHeight - TASKBAR_HEIGHT);

	Taskbar Bar;
	Background Back(&Bar);
	Bar.SetBounds(0, iHeight - TASKBAR_HEIGHT, iWidth, TASKBAR_HEIGHT);
	Back.SetBounds(0, 0, iWidth, iHeight - TASKBAR_HEIGHT);
	Back.View.Reload();
	if(!Bar.Show())
	{
		return 1;
	}
	const int iResult = Application::Run(&Back);
	//printf("Desktop: ended\n");
	return iResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
