////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETOOLS_TASKMENUSETTINGS_CPP_
#define _FILETOOLS_TASKMENUSETTINGS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The settings of the Task menu, see TaskMenuSettings.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"
#include "../Forms/RecentItems.h"
#include "../Text/Text.h"
#include "TaskMenuSettings.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SWITCHES	(TASKMENU_PLACES + 6)	//The settings that are true or false.

//The names of the lines in the file, in the order of Switches().
static const char * const gNames[SWITCHES] = {
	"taskMenuComputer", "taskMenuDesktop", "taskMenuTrashBin", "taskMenuPreferences", "taskMenuTaskManager", "taskMenuRun", "taskMenuHelp",
	"taskMenuSmallIcons", "taskMenuMarkNew", "taskMenuSearchAll", "taskMenuSearchRecent", "taskMenuSearchPlaces", "taskMenuSearchMore"
};
static const char * const gShutdown[] = { "shutdown", "restart", "exit" };	//From TASKMENU_SHUTDOWN on.

static void Switches(TaskMenuSettings *pSettings, bool **pOut)
{
	for(int iPlace = 0; iPlace < TASKMENU_PLACES; iPlace++)
	{
		pOut[iPlace] = &pSettings->bShow[iPlace];
	}
	pOut[TASKMENU_PLACES] = &pSettings->bSmallIcons;
	pOut[TASKMENU_PLACES + 1] = &pSettings->bMarkNew;
	pOut[TASKMENU_PLACES + 2] = &pSettings->bSearchAll;
	pOut[TASKMENU_PLACES + 3] = &pSettings->bSearchRecent;
	pOut[TASKMENU_PLACES + 4] = &pSettings->bSearchPlaces;
	pOut[TASKMENU_PLACES + 5] = &pSettings->bSearchMore;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////

TaskMenuSettings::TaskMenuSettings(void)
{
	this->uRecent = RECENT_DEFAULT;
	this->bSmallIcons = false;
	this->bMarkNew = true;
	for(int iPlace = 0; iPlace < TASKMENU_PLACES; iPlace++)
	{
		this->bShow[iPlace] = true;
	}
	this->bSearchAll = true;
	this->bSearchRecent = true;
	this->bSearchPlaces = true;
	this->uShutdown = TASKMENU_SHUTDOWN;
	this->bSearchMore = true;
	strcpy(this->sFolders, "Contents;\\Files");
}

void TaskMenuSettings::Load(void)
{
	*this = TaskMenuSettings();
	this->uRecent = RecentItems::Limit();
	char sFile[APPLICATION_MAX_PATH];
	AppSettings::GetPath("Desktop", "Settings.yaml", sFile);
	char *sText = SettingsFile::Read(sFile);
	if(!sText)
	{
		return;
	}
	bool *pSwitches[SWITCHES];
	Switches(this, pSwitches);
	char *pNext = sText;
	char *sName;
	char *sValue;
	while(SettingsFile::Next(&pNext, &sName, &sValue))
	{
		for(int iSwitch = 0; iSwitch < SWITCHES; iSwitch++)
		{
			if(strcmpi(sName, gNames[iSwitch]) == 0)
			{
				*pSwitches[iSwitch] = strcmpi(sValue, "false") != 0;
			}
		}
		if(strcmpi(sName, "taskMenuSearchFolders") == 0)
		{
			snprintf(this->sFolders, sizeof(this->sFolders), "%s", sValue);
		}
		for(uint uChoice = 0; uChoice < 3 && strcmpi(sName, "taskMenuShutdown") == 0; uChoice++)
		{
			if(strcmpi(sValue, gShutdown[uChoice]) == 0)
			{
				this->uShutdown = TASKMENU_SHUTDOWN + uChoice;
			}
		}
	}
	delete[] sText;
}

bool TaskMenuSettings::Save(void) const
{
	bool *pSwitches[SWITCHES];
	Switches(const_cast<TaskMenuSettings *>(this), pSwitches);
	SETTING Settings[SWITCHES + 3];
	Settings[SWITCHES + 2].sName = "taskMenuSearchFolders";
	Settings[SWITCHES + 2].sValue = this->sFolders;
	for(int iSwitch = 0; iSwitch < SWITCHES; iSwitch++)
	{
		Settings[iSwitch].sName = gNames[iSwitch];
		Settings[iSwitch].sValue = *pSwitches[iSwitch] ? "true" : "false";
	}
	char sRecent[12];
	snprintf(sRecent, sizeof(sRecent), "%u", this->uRecent);
	Settings[SWITCHES].sName = RECENT_SETTING;
	Settings[SWITCHES].sValue = sRecent;
	Settings[SWITCHES + 1].sName = "taskMenuShutdown";
	Settings[SWITCHES + 1].sValue = gShutdown[this->uShutdown - TASKMENU_SHUTDOWN];
	char sFile[APPLICATION_MAX_PATH];
	AppSettings::GetPath("Desktop", "Settings.yaml", sFile);
	return SettingsFile::Write(sFile, Settings, SWITCHES + 3);
}

const char *TaskMenuSettings::Text(uint uCommand)
{
	static const char * const sTexts[] = { "Computer", "Desktop", "Trash Bin", "Preferences", "Task Manager", "Run...", "Help", "Shutdown",
		"Restart", "Exit to shell" };
	return sTexts[uCommand - TASKMENU_COMPUTER];
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
