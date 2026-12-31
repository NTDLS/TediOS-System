////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _INSTALLSCREEN_CPP_
#define _INSTALLSCREEN_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/Application/API.h"

#include "Common/DiskTools/Installer.h"

#include "InstallScreen.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TITLE			"TightOS Setup"
#define STATUS_ROW		6
#define FILE_ROW		8
#define FORMAT_SHARE	10	//Percent of the bar for the formatting, the copying has the rest.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The parts of the progress bar that the callbacks of the formatting and the copying fill.
static void FormatCallback(float fPercent, void *pUserData)
{
	((InstallScreen *)pUserData)->OnFormat(fPercent);
}

static void CopyCallback(uint uPercent, const char *sWhat, void *pUserData)
{
	((InstallScreen *)pUserData)->OnCopy(uPercent, sWhat);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

InstallScreen::InstallScreen(void)
{
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Gives the screen back to the console, with the colors and the cursor of a command line.
void InstallScreen::Leave(void)
{
	Console::SetColor(LIGHTGRAY, BLACK);
	Console::Clear();
	Console::GotoXY(0, 0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Displays what is going on in a line, above the bar.
void InstallScreen::DrawStatus(const char *sText)
{
	this->DrawText(STATUS_ROW, WHITE, sText);
	this->DrawText(FILE_ROW, LIGHTGRAY, "");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void InstallScreen::OnFormat(float fPercent)
{
	this->DrawProgress((uint)(fPercent * FORMAT_SHARE / 100.0f));
}

void InstallScreen::OnCopy(uint uPercent, const char *sWhat)
{
	this->DrawProgress(FORMAT_SHARE + uPercent * (100 - FORMAT_SHARE) / 100);
	this->DrawText(FILE_ROW, LIGHTGRAY, sWhat ? sWhat : "");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Shows a message that the user closes.
void InstallScreen::ShowMessage(const char *sTitle, const char *sText)
{
	this->ClearButtons();
	this->AddButton("OK");
	this->ShowBox(sTitle, sText, NULL, true);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Lets the user choose a disk from the hard disks that this application does not run from. Returns the number of the disk in the list,
//	or BUTTON_CANCEL when the user goes back.
uint InstallScreen::ChooseDisk(PHYSICALDISK *pOut)
{
	PHYSICALDISK Disks[PHYSICALDISK_MAX];
	char sTexts[PHYSICALDISK_MAX][TEXTSCREEN_BOX_WIDTH];
	const char *sItems[PHYSICALDISK_MAX];
	uint uIndexes[PHYSICALDISK_MAX];
	uint uCount = 0;

	const uint uAll = PhysicalDisks::List(Disks, PHYSICALDISK_MAX);
	for(uint uDisk = 0; uDisk < uAll; uDisk++)
	{
		if(!Disks[uDisk].bSystem)
		{
			char sDescription[96];
			PhysicalDisks::Describe(&Disks[uDisk], sDescription, sizeof(sDescription));
			snprintf(sTexts[uCount], sizeof(sTexts[0]), "%u) %s", uDisk + 1, sDescription);
			sItems[uCount] = sTexts[uCount];
			uIndexes[uCount++] = uDisk;
		}
	}

	this->DrawBackground(TITLE);
	if(uCount == 0)
	{
		this->ShowMessage("No disk", "There is no hard disk to install TightOS on. A disk that TightOS runs from, like the USB stick, can not be used.");
		return BUTTON_CANCEL;
	}
	const uint uChosen = this->ShowList("Install TightOS", "Choose the disk to install TightOS on. Everything on it will be erased.", sItems, uCount);
	if(uChosen == BUTTON_CANCEL)
	{
		return BUTTON_CANCEL;
	}
	*pOut = Disks[uIndexes[uChosen]];
	return uIndexes[uChosen];
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Asks if the disk can be erased. Cancel is the choice at the start.
bool InstallScreen::Confirm(const PHYSICALDISK *pDisk)
{
	char sDescription[96];
	char sText[160];
	PhysicalDisks::Describe(pDisk, sDescription, sizeof(sDescription));
	snprintf(sText, sizeof(sText), "All files on this disk will be erased:  %s", sDescription);

	this->DrawBackground(TITLE);
	this->ClearButtons();
	this->AddButton("Install");
	this->AddButton("Cancel");
	this->uSelected = 1;
	return this->ShowBox("Erase the disk?", sText, "TightOS will be formatted and installed on it.", true) == 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Formats the disk and copies TightOS to it, with the progress. Shows the reason if it failed.
bool InstallScreen::Install(PHYSICALDISK *pDisk)
{
	char sError[160];

	this->DrawBackground(TITLE);
	this->DrawText(3, WHITE, "Please wait, TightOS is being installed. Do not turn off the PC.");
	this->DrawProgress(0);

	this->DrawStatus("Formatting the disk...");
	if(!PhysicalDisks::Format(pDisk, FormatCallback, this, sError, sizeof(sError)))
	{
		this->ShowMessage("The disk could not be formatted", sError);
		return false;
	}

	const char cSource = Installer::FindSource(pDisk->cLetter);
	this->DrawStatus("Copying files...");
	if(!Installer::Install(cSource, pDisk->cLetter, CopyCallback, this, sError, sizeof(sError)))
	{
		this->ShowMessage("TightOS could not be installed", sError);
		return false;
	}
	this->DrawProgress(100);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Tells the user that TightOS is on the disk, and restarts or leaves.
void InstallScreen::Finish(char cDisk)
{
	char sText[128];
	snprintf(sText, sizeof(sText), "TightOS is installed on disk %c: and is ready to start.", cDisk);

	this->DrawBackground(TITLE);
	this->ClearButtons();
	this->AddButton("Restart");
	this->AddButton("Exit");
	if(this->ShowBox("Setup is complete", sText, "Restart now to start TightOS from the disk, or exit to go on with this session.", true) != 0)
	{
		return;
	}

	this->DrawBackground(TITLE);
	this->ClearButtons();
	this->AddButton("OK");
	this->ShowBox("Remove the install media",
		"Remove the install media now: take out the CD, and unplug the USB stick that TightOS was started from.",
		"The PC restarts when you choose OK, and it must start from the disk that TightOS is installed on.", true);
	this->Leave();
	Reboot();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void InstallScreen::Run(void)
{
	while(true)
	{
		const char *sChoices[] = { "Install TightOS on a hard disk", "Exit" };
		this->DrawBackground(TITLE);
		this->DrawText(3, WHITE, "This installs TightOS on a hard disk, so that the PC can start from it.");
		const uint uChoice = this->ShowList("Setup", "What do you want to do?", sChoices, 2);
		if(uChoice != 0)
		{
			break;
		}

		if(!Installer::FindSource(0))
		{
			this->DrawBackground(TITLE);
			this->ShowMessage("No install media", "TightOS can not find the files to install. Put the TightOS CD in the drive, or start from the USB stick.");
			continue;
		}
		PHYSICALDISK Disk;
		if(this->ChooseDisk(&Disk) == BUTTON_CANCEL)
		{
			continue;
		}
		if(!this->Confirm(&Disk))
		{
			//Enter alone is enough to get here, and the first screen again would look as if it was done.
			this->DrawBackground(TITLE);
			this->ShowMessage("TightOS was not installed", "You chose Cancel. Nothing on the disk was changed. To install, choose Install when it asks to erase the disk.");
			continue;
		}
		if(this->Install(&Disk))
		{
			this->Finish(Disk.cLetter);
			break;
		}
	}
	this->Leave();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
