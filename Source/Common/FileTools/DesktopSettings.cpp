////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETOOLS_DESKTOPSETTINGS_CPP_
#define _FILETOOLS_DESKTOPSETTINGS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Settings.yaml of the desktop, in Apps\Explore, and opening Preferences, see DesktopSettings.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"
#include "../Text/Text.h"
#include "../Forms/Forms.h"

#include "DesktopSettings.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MIN_DESKTOP_WIDTH	640
#define MIN_DESKTOP_HEIGHT	480

static const char * const gPages[PREFERENCES_PAGES] = { "Appearance", "Display", "Mouse", "Clock", "Task menu", "Files", "Wallpaper" };

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void SettingsPath(char *sOut)
{
	AppSettings::GetPath("Explore", "Settings.yaml", sOut);
}

//Reads a number of up to 4 digits, and moves behind it and the spaces after it.
static uint TakeNumber(const char **psText)
{
	const char *sText = *psText;
	uint uNumber = 0;
	for(uint uDigit = 0; uDigit < 4 && *sText >= '0' && *sText <= '9'; uDigit++)
	{
		uNumber = uNumber * 10 + (*sText++ - '0');
	}
	while(*sText == ' ')
	{
		sText++;
	}
	*psText = sText;
	return uNumber;
}

//"1920x1080", also with spaces. False if it is something else, or smaller than any screen.
static bool ParseResolution(const char *sText, uint *pWidth, uint *pHeight)
{
	const uint uWidth = TakeNumber(&sText);
	if((*sText | 0x20) != 'x')
	{
		return false;
	}
	sText++;
	while(*sText == ' ')
	{
		sText++;
	}
	const uint uHeight = TakeNumber(&sText);
	if(*sText || uWidth < MIN_DESKTOP_WIDTH || uHeight < MIN_DESKTOP_HEIGHT)
	{
		return false;
	}
	*pWidth = uWidth;
	*pHeight = uHeight;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint DesktopSettings::Color(void)
{
	char sPath[APPLICATION_MAX_PATH];
	SettingsPath(sPath);
	DataDocument Settings;
	uint uColor = COLOR_DESKTOP;
	if(Settings.Load(sPath))
	{
		SettingsFile::ParseColor(Settings.GetText("color", ""), &uColor); //Anything else leaves the default.
	}
	return uColor;
}

bool DesktopSettings::Save(const char *sName, const char *sValue)
{
	char sPath[APPLICATION_MAX_PATH];
	SettingsPath(sPath);
	const SETTING Setting = { sName, sValue };
	return SettingsFile::Write(sPath, &Setting, 1);
}

bool DesktopSettings::SaveColor(uint uColor)
{
	char sValue[12];
	snprintf(sValue, sizeof(sValue), "#%06X", uColor);
	return Save("color", sValue);
}

void DesktopSettings::Resolution(uint *pWidth, uint *pHeight)
{
	char sPath[APPLICATION_MAX_PATH];
	SettingsPath(sPath);
	DataDocument Settings;
	if(!Settings.Load(sPath) || !ParseResolution(Settings.GetText("resolution", ""), pWidth, pHeight))
	{
		*pWidth = DESKTOP_WIDTH;
		*pHeight = DESKTOP_HEIGHT;
	}
}

bool DesktopSettings::SaveResolution(uint uWidth, uint uHeight)
{
	char sValue[32];
	snprintf(sValue, sizeof(sValue), "%ux%u", uWidth, uHeight);
	return Save("resolution", sValue);
}

const char *DesktopSettings::PageName(int iPage)
{
	return (iPage >= 0 && iPage < PREFERENCES_PAGES) ? gPages[iPage] : "";
}

int DesktopSettings::PageOf(const char *sName)
{
	for(int iPage = 0; iPage < PREFERENCES_PAGES; iPage++)
	{
		const char *sOne = gPages[iPage];
		const char *sOther = sName;
		while(*sOne && (ToUpper(*sOne) == ToUpper(*sOther) || *sOne == ' '))
		{
			sOther += (ToUpper(*sOne) == ToUpper(*sOther)) ? 1 : 0;
			sOne++;
		}
		if(!*sOne && !*sOther)
		{
			return iPage;
		}
	}
	return -1;
}

uint DesktopSettings::OpenPreferences(int iPage, uint *pId)
{
	char sPath[APPLICATION_MAX_PATH];
	if(!FindInstalledApplication("Preferences", sPath))
	{
		return PROCESS_NOT_FOUND;
	}
	return StartApplication(sPath, PageName(iPage), pId);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
