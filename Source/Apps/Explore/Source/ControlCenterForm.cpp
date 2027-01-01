////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _EXPLORE_CONTROLCENTERFORM_CPP_
#define _EXPLORE_CONTROLCENTERFORM_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ControlCenterForm, see ControlCenterForm.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/sprintf.H"
#include "Resources.h"
#include "Desktop.h"
#include "Common/String.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FORM_WIDTH			320
#define MARGIN				12
#define TILE_HEIGHT			52
#define TILE_WIDTH			94
#define WIFI_PART			68		//Of the tile of Wi-Fi, the rest is the ">".
#define TILE_GAP			8
#define ROW_HEIGHT			40
#define SLIDER_LEFT			50
#define BOTTOM_HEIGHT		44

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ControlCenterForm::ControlCenterForm(Taskbar *pTaskbar, StatusButton *pStatus)
{
	this->pTaskbar = pTaskbar;
	this->pStatus = pStatus;
	this->iRight = 0;
	this->iBottom = 0;
	this->iSoundLine = -1;
	this->iBottomLine = -1;
	this->SetBackColor(COLOR_TASKBAR);
	this->WifiName.SetForeColor(COLOR_TASKBAR_TEXT);
	this->EthernetName.SetForeColor(COLOR_TASKBAR_TEXT);
	this->BrightnessValue.SetForeColor(COLOR_TASKBAR_TEXT);
	this->SoundValue.SetForeColor(COLOR_TASKBAR_TEXT);
	this->Battery.SetForeColor(COLOR_TASKBAR_TEXT);
	this->BrightnessLevel.SetRange(POWER_DIMMEST, 100);
	this->SoundLevel.SetRange(0, SOUND_MAX_VOLUME);

	this->Wifi.SetText("Wi-Fi");
	this->Wifi.Click.Add(this, &ControlCenterForm::OnWifi);
	this->WifiMore.SetText(">");
	this->WifiMore.Click.Add(this, &ControlCenterForm::OnWifiSettings);
	this->Ethernet.SetText("Ethernet");
	this->Ethernet.Click.Add(this, &ControlCenterForm::OnEthernet);
	this->Mute.SetText("Mute");
	this->Mute.Click.Add(this, &ControlCenterForm::OnMute);
	this->Gear.SetText("Settings");
	this->Gear.Set(Resources::Gear.GetImage(), false);
	this->Gear.Click.Add(this, &ControlCenterForm::OnSettings);
	this->Add(&this->Wifi);
	this->Add(&this->WifiMore);
	this->Add(&this->Ethernet);
	this->Add(&this->Mute);
	this->Add(&this->Gear);
}

//Above this place of the taskbar.
void ControlCenterForm::Open(int iRight, int iBottom)
{
	this->iRight = iRight;
	this->iBottom = iBottom;
	this->Update();
	this->Show();
}

//What there is now, and places it from the top down. The height follows, with the bottom where it was.
void ControlCenterForm::Update(void)
{
	(void)this->pStatus->Update();
	const NetworkState &Network = this->pStatus->Network;
	const SYSSOUNDSTATE &Sound = this->pStatus->Sound;
	const SYSPOWERINFO &Power = this->pStatus->Power;
	const bool bWifi = Network.bAdapter;
	const bool bEthernet = Network.bCard && Network.Info.bWired;
	const bool bBrightness = (Power.uFlags & POWER_BRIGHTNESS) != 0;
	const bool bSound = VolumeSetting::Present(&Sound);
	char sText[64];
	int iY = MARGIN;

	this->Wifi.SetVisible(bWifi);
	this->WifiMore.SetVisible(bWifi);
	this->WifiName.SetVisible(bWifi);
	this->Ethernet.SetVisible(bEthernet);
	this->EthernetName.SetVisible(bEthernet);
	if(bWifi)
	{
		const bool bOn = Network.bWireless && Network.bConnected;
		this->Wifi.Set(Network.WifiIcon(), bOn);
		this->WifiMore.Set(NULL, bOn);
		this->Wifi.SetBounds(MARGIN, iY, WIFI_PART, TILE_HEIGHT);
		this->WifiMore.SetBounds(MARGIN + WIFI_PART + 1, iY, TILE_WIDTH - WIFI_PART - 1, TILE_HEIGHT);
		this->WifiName.SetBounds(MARGIN - TILE_GAP, iY + TILE_HEIGHT + 4, TILE_WIDTH + 2 * TILE_GAP, 18);
		this->WifiName.SetText((bOn && Network.Status.sName[0]) ? Network.Status.sName : "Wi-Fi");
	}
	if(bEthernet)
	{
		const int iX = MARGIN + (bWifi ? TILE_WIDTH + TILE_GAP : 0);
		const bool bOn = !Network.bWireless && Network.bConnected;
		this->Ethernet.Set(bOn ? Resources::NetworkWired.GetImage() : Resources::NetworkWiredOff.GetImage(), bOn);
		this->Ethernet.SetBounds(iX, iY, TILE_WIDTH, TILE_HEIGHT);
		this->EthernetName.SetBounds(iX, iY + TILE_HEIGHT + 4, TILE_WIDTH, 18);
	}
	if(bWifi || bEthernet)
	{
		iY += TILE_HEIGHT + 30;
	}

	this->iSoundLine = -1;
	if((bBrightness || bSound) && iY > MARGIN)
	{
		this->iSoundLine = iY;
		iY += 8;
	}
	this->BrightnessLevel.SetVisible(bBrightness);
	this->BrightnessValue.SetVisible(bBrightness);
	if(bBrightness)
	{
		this->BrightnessLevel.SetBounds(SLIDER_LEFT, iY + 8, 206, 24);
		if(!this->BrightnessLevel.IsDragging())
		{
			this->BrightnessLevel.SetValue((int)Power.uBrightness);
		}
		snprintf(sText, sizeof(sText), "%u%%", Power.uBrightness);
		this->BrightnessValue.SetText(sText);
		this->BrightnessValue.SetBounds(FORM_WIDTH - MARGIN - 44, iY + 10, 44, 20);
		iY += ROW_HEIGHT;
	}
	this->Mute.SetVisible(bSound);
	this->SoundLevel.SetVisible(bSound);
	this->SoundValue.SetVisible(bSound);
	if(bSound)
	{
		this->Mute.Set(VolumeSetting::Icon(&Sound), false);
		this->Mute.SetBounds(MARGIN, iY + 4, 32, 32);
		this->SoundLevel.SetBounds(SLIDER_LEFT, iY + 8, 206, 24);
		if(!this->SoundLevel.IsDragging())
		{
			this->SoundLevel.SetValue((int)Sound.uVolume);
		}
		snprintf(sText, sizeof(sText), "%u%%", Sound.uVolume);
		this->SoundValue.SetText(sText);
		this->SoundValue.SetBounds(FORM_WIDTH - MARGIN - 44, iY + 10, 44, 20);
		iY += ROW_HEIGHT;
	}

	iY += 8;
	this->iBottomLine = iY;
	const bool bBattery = (Power.uFlags & POWER_BATTERY) != 0;
	this->Battery.SetVisible(bBattery);
	if(bBattery)
	{
		PowerView::Describe(&Power, sText, sizeof(sText));
		this->Battery.SetText(sText);
		this->Battery.SetBounds(46, iY + 12, 220, 20);
	}
	this->Gear.SetBounds(FORM_WIDTH - MARGIN - 32, iY + 6, 32, 32);
	iY += BOTTOM_HEIGHT;

	if(this->Height() != iY || !this->IsOpen())
	{
		this->SetClientSize(FORM_WIDTH, iY);
		this->SetLocation(this->iRight - FORM_WIDTH, this->iBottom - iY);
		this->Invalidate();
	}
}

void ControlCenterForm::OnPaint(Painter *pPainter)
{
	pPainter->FillRect(0, 0, this->iWidth, this->iHeight, COLOR_TASKBAR);
	pPainter->DrawRect(0, 0, this->iWidth, this->iHeight, COLOR_TASKBAR_LINE);
	if(this->iSoundLine >= 0)
	{
		pPainter->FillRect(1, this->iSoundLine, this->iWidth - 2, 1, COLOR_TASKBAR_LINE);
	}
	pPainter->FillRect(1, this->iBottomLine, this->iWidth - 2, 1, COLOR_TASKBAR_LINE);
	if(this->pStatus->Power.uFlags & POWER_BRIGHTNESS)
	{
		pPainter->DrawImage(16, this->BrightnessLevel.Top(), Resources::Brightness.GetImage());
	}
	if(this->pStatus->Power.uFlags & POWER_BATTERY)
	{
		pPainter->DrawImage(16, this->iBottomLine + 10, PowerView::Icon(&this->pStatus->Power));
	}
}

bool ControlCenterForm::OnKeyDown(const KEYPRESS *pKey)
{
	if(pKey->uKey == KEY_ESCAPE)
	{
		this->Close();
		return true;
	}
	return Form::OnKeyDown(pKey);
}

//The keys of the laptop change the brightness, the lid and the adapter the rest.
void ControlCenterForm::OnPowerChanged(void)
{
	this->Update();
	this->Invalidate();
}

void ControlCenterForm::OnBrightness(Component *pSender)
{
	(void)PowerStatus::SetBrightness((uint)this->BrightnessLevel.Value());
	this->Update();
}

//Somebody who moves the slider wants to hear something.
void ControlCenterForm::OnLevel(Component *pSender)
{
	::Sound::SetVolume((uint)this->SoundLevel.Value(), false);
	this->Update();
}

void ControlCenterForm::OnMute(Component *pSender)
{
	this->pStatus->Volume.ToggleMute();
	this->Update();
}

void ControlCenterForm::OnWifi(Component *pSender)
{
	this->Close();
	this->pTaskbar->OpenWireless();
}

void ControlCenterForm::OnWifiSettings(Component *pSender)
{
	this->Close();
	this->pTaskbar->OpenNetworkProperties();
}

void ControlCenterForm::OnEthernet(Component *pSender)
{
	this->Close();
	this->pTaskbar->OpenNetworkProperties();
}

void ControlCenterForm::OnSettings(Component *pSender)
{
	this->Close();
	this->pTaskbar->OpenPreferences();
}

void ControlCenterForm::OnDeactivated(Component *pSender)
{
	this->Close();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
