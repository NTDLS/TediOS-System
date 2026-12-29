////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DESKTOP_POWER_CPP_
#define _DESKTOP_POWER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What the battery looks like, see Desktop.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/sprintf.H"
#include "Resources.h"
#include "Desktop.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void PowerView::Describe(const SYSPOWERINFO *pInfo, char *sOut, uint uMaxSize)
{
	const char *sState = (pInfo->uFlags & POWER_CHARGING) ? "charging" : (pInfo->uFlags & POWER_MAINS) ? "plugged in" : "on battery";
	if(pInfo->uMinutes && !(pInfo->uFlags & POWER_CHARGING))
	{
		snprintf(sOut, uMaxSize, "%u%%, %u h %u min left", pInfo->uPercent, pInfo->uMinutes / 60, pInfo->uMinutes % 60);
	}
	else{
		snprintf(sOut, uMaxSize, "%u%%, %s", pInfo->uPercent, sState);
	}
}

//How full it is, in quarters.
const Image *PowerView::Icon(const SYSPOWERINFO *pInfo)
{
	if(pInfo->uFlags & POWER_CHARGING)
	{
		return Resources::BatteryCharging.GetImage();
	}
	switch((pInfo->uPercent + 12) / 25)
	{
		case 0: return Resources::Battery0.GetImage();
		case 1: return Resources::Battery1.GetImage();
		case 2: return Resources::Battery2.GetImage();
		case 3: return Resources::Battery3.GetImage();
		default: return Resources::Battery4.GetImage();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
