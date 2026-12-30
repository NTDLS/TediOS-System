////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETOOLS_VIEWSETTINGS_CPP_
#define _FILETOOLS_VIEWSETTINGS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    How files are displayed and handled, see ViewSettings.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../Text/Text.h"

#include "ViewSettings.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static const char * const gNames[VIEW_SETTINGS] = { "hideExtensions", "showHiddenFiles", "singleClick", "confirmTrash", "newFormPerDirectory",
	"startInLastDirectory", "showDirectoryTree", "showStatusBar", "rememberTypedPaths" };
static const bool gDefaults[VIEW_SETTINGS] = { true, false, false, false, false, false, true, true, true };

//As they were read the last time.
static bool gValues[VIEW_SETTINGS];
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
	bool bChanged = false;
	for(uint uSetting = 0; uSetting < VIEW_SETTINGS; uSetting++)
	{
		const bool bValue = bLoaded ? Settings.GetBool(gNames[uSetting], gDefaults[uSetting]) : gDefaults[uSetting];
		bChanged = bChanged || bValue != gValues[uSetting];
		gValues[uSetting] = bValue;
	}
	gRead = true;
	gSettingsSize = Info.uSize;
	gSettingsTime = Info.Modified;
	return bChanged;
}

bool ViewSettings::Get(uint uSetting)
{
	if(!gRead)
	{
		(void)Check();
	}
	return uSetting < VIEW_SETTINGS && gValues[uSetting];
}

bool ViewSettings::Set(uint uSetting, bool bValue)
{
	if(uSetting >= VIEW_SETTINGS)
	{
		return false;
	}
	char sPath[APPLICATION_MAX_PATH];
	AppSettings::GetPath("Desktop", "Settings.yaml", sPath);
	const SETTING Setting = { gNames[uSetting], bValue ? "true" : "false" };
	if(!SettingsFile::Write(sPath, &Setting, 1))
	{
		return false;
	}
	gRead = false;
	(void)Check();
	//Nobody wants them kept then.
	return uSetting != VIEW_REMEMBER_PATHS || bValue || ClearTypedPaths();
}

bool ViewSettings::IsHidden(const SYSFILEINFO *pInfo)
{
	return (pInfo->uAttributes & FILEATTRIB_HIDDEN) != 0;
}

bool ViewSettings::IsDisplayed(const SYSFILEINFO *pInfo)
{
	return !IsHidden(pInfo) || ShowHidden();
}

bool ViewSettings::ClearTypedPaths(void)
{
	char sPath[APPLICATION_MAX_PATH];
	AppSettings::GetPath("Explore", TYPED_PATHS_FILE, sPath);
	SYSFILEINFO Info;
	return !FileSystem::GetFileInfo(sPath, &Info) || FileSystem::DeleteFile(sPath);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
