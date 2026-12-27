////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETOOLS_VIEWSETTINGS_CPP_
#define _FILETOOLS_VIEWSETTINGS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What the user wants to see of files, see ViewSettings.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../Text/Text.h"

#include "ViewSettings.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define EXTENSION_SETTING	"showShortcutExtensions"
#define HIDDEN_SETTING		"showHiddenFiles"

//As they were read the last time.
static bool gShowExtensions;
static bool gShowHidden;
static bool gRead;
static ui64 gSettingsSize;
static SYSFILETIME gSettingsTime;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool ViewSettings::Check(void)
{
	char sPath[APPLICATION_MAX_PATH];
	SYSFILEINFO Info;
	AppSettings::GetPath("Desktop", "Settings.yaml", sPath);
	if(!FileSystem::GetFileInfo(sPath, &Info))
	{
		memset(&Info, 0, sizeof(Info));
	}
	if(gRead && Info.uSize == gSettingsSize && memcmp(&Info.Modified, &gSettingsTime, sizeof(gSettingsTime)) == 0)
	{
		return false;
	}
	DataDocument Settings;
	const bool bLoaded = Info.uSize && Settings.Load(sPath);
	const bool bExtensions = bLoaded && Settings.GetBool(EXTENSION_SETTING, false);
	const bool bHidden = bLoaded && Settings.GetBool(HIDDEN_SETTING, false);
	const bool bChanged = bExtensions != gShowExtensions || bHidden != gShowHidden;
	gShowExtensions = bExtensions;
	gShowHidden = bHidden;
	gRead = true;
	gSettingsSize = Info.uSize;
	gSettingsTime = Info.Modified;
	return bChanged;
}

bool ViewSettings::ShowExtensions(void)
{
	if(!gRead)
	{
		(void)Check();
	}
	return gShowExtensions;
}

bool ViewSettings::ShowHidden(void)
{
	if(!gRead)
	{
		(void)Check();
	}
	return gShowHidden;
}

static bool Set(const char *sName, bool bShow)
{
	char sPath[APPLICATION_MAX_PATH];
	AppSettings::GetPath("Desktop", "Settings.yaml", sPath);
	const SETTING Setting = { sName, bShow ? "true" : "false" };
	if(!SettingsFile::Write(sPath, &Setting, 1))
	{
		return false;
	}
	gRead = false;
	(void)ViewSettings::Check();
	return true;
}

bool ViewSettings::SetShowExtensions(bool bShow)
{
	return Set(EXTENSION_SETTING, bShow);
}

bool ViewSettings::SetShowHidden(bool bShow)
{
	return Set(HIDDEN_SETTING, bShow);
}

bool ViewSettings::IsHidden(const SYSFILEINFO *pInfo)
{
	return (pInfo->uAttributes & FILEATTRIB_HIDDEN) != 0;
}

bool ViewSettings::IsDisplayed(const SYSFILEINFO *pInfo)
{
	return !IsHidden(pInfo) || ShowHidden();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
