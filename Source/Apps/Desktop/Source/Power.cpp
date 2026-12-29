////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DESKTOP_POWER_CPP_
#define _DESKTOP_POWER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The battery and the brightness on the taskbar, see Desktop.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/sprintf.H"
#include "Resources.h"
#include "Desktop.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FORM_WIDTH			256
#define FORM_HEIGHT			76
#define FORM_HEIGHT_PLAIN	44		//Without the brightness.
#define BRIGHTNESS_STEP		10

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//"Battery 73%, 2 h 10 min left", or what there is to say without one.
static void DescribePower(const SYSPOWERINFO *pInfo, char *sOut, uint uMaxSize)
{
	if(!(pInfo->uFlags & POWER_BATTERY))
	{
		snprintf(sOut, uMaxSize, "Brightness");
		return;
	}
	const char *sState = (pInfo->uFlags & POWER_CHARGING) ? "charging" : (pInfo->uFlags & POWER_MAINS) ? "plugged in" : "on battery";
	if(pInfo->uMinutes && !(pInfo->uFlags & POWER_CHARGING))
	{
		snprintf(sOut, uMaxSize, "Battery %u%%, %u h %u min left", pInfo->uPercent, pInfo->uMinutes / 60, pInfo->uMinutes % 60);
	}
	else{
		snprintf(sOut, uMaxSize, "Battery %u%%, %s", pInfo->uPercent, sState);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

PowerForm::PowerForm(void)
{
	this->Level.SetRange(POWER_DIMMEST, 100);
}

//Above this place of the taskbar.
void PowerForm::Open(int iRight, int iBottom)
{
	this->Update();
	SYSPOWERINFO Info;
	const int iHeight = (PowerStatus::GetInfo(&Info) && (Info.uFlags & POWER_BRIGHTNESS)) ? FORM_HEIGHT : FORM_HEIGHT_PLAIN;
	this->SetClientSize(FORM_WIDTH, iHeight);
	this->SetLocation(iRight - FORM_WIDTH, iBottom - iHeight);
	this->Show();
	this->Level.Focus();
}

//What it is now. The keys of the laptop change the brightness too.
void PowerForm::Update(void)
{
	SYSPOWERINFO Info;
	if(!PowerStatus::GetInfo(&Info))
	{
		return;
	}
	char sText[64];
	DescribePower(&Info, sText, sizeof(sText));
	this->Status.SetText(sText);
	const bool bBrightness = (Info.uFlags & POWER_BRIGHTNESS) != 0;
	this->Level.SetVisible(bBrightness);
	if(bBrightness && !this->Level.IsDragging())
	{
		this->Level.SetValue((int)Info.uBrightness);
	}
	snprintf(sText, sizeof(sText), "%u%%", Info.uBrightness);
	this->Percent.SetText(bBrightness ? sText : "");
}

void PowerForm::OnPaint(Painter *pPainter)
{
	pPainter->FillRect(0, 0, this->iWidth, this->iHeight, COLOR_FACE);
	pPainter->DrawRect(0, 0, this->iWidth, this->iHeight, COLOR_FRAME);
}

bool PowerForm::OnKeyDown(const KEYPRESS *pKey)
{
	if(pKey->uKey == KEY_ESCAPE)
	{
		this->Close();
		return true;
	}
	return Form::OnKeyDown(pKey);
}

void PowerForm::OnPowerChanged(void)
{
	this->Update();
}

void PowerForm::OnBrightness(Component *pSender)
{
	(void)PowerStatus::SetBrightness((uint)this->Level.Value());
	this->Update();
}

void PowerForm::OnDeactivated(Component *pSender)
{
	this->Close();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

PowerButton::PowerButton(void)
{
	memset(&this->Info, 0, sizeof(this->Info));
	this->SetText("Power");
}

bool PowerButton::Update(void)
{
	SYSPOWERINFO Now;
	if(!PowerStatus::GetInfo(&Now))
	{
		return false;
	}
	const bool bVisible = (Now.uFlags & (POWER_BATTERY | POWER_BRIGHTNESS)) != 0;
	if(memcmp((const char *)&Now, (const char *)&this->Info, sizeof(Now)) != 0)
	{
		this->Info = Now;
		this->SetIcon(this->StateIcon());
	}
	if(bVisible == this->Visible())
	{
		return false;
	}
	this->SetVisible(bVisible);
	return true;
}

bool PowerButton::OnMouseWheel(const MOUSEEVENT *pMouse)
{
	if(this->Info.uFlags & POWER_BRIGHTNESS)
	{
		const int iNew = (int)this->Info.uBrightness - pMouse->iWheel * BRIGHTNESS_STEP;
		(void)PowerStatus::SetBrightness((iNew < 0) ? 0 : (uint)iNew);
		(void)this->Update();
	}
	return true;
}

//How full it is, in quarters. Without a battery it is full.
const Image *PowerButton::StateIcon(void)
{
	if(this->Info.uFlags & POWER_CHARGING)
	{
		return Resources::BatteryCharging.GetImage();
	}
	switch((this->Info.uFlags & POWER_BATTERY) ? (this->Info.uPercent + 12) / 25 : 4)
	{
		case 0: return Resources::Battery0.GetImage();
		case 1: return Resources::Battery1.GetImage();
		case 2: return Resources::Battery2.GetImage();
		case 3: return Resources::Battery3.GetImage();
		default: return Resources::Battery4.GetImage();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The battery icon appears when the system has found the battery, a moment after it has started.
void Taskbar::OnPowerChanged(void)
{
	if(this->Battery.Update())
	{
		this->PlaceRight();
		this->PlaceButtons();
	}
}

//Like OnVolume(): a second click closes it.
void Taskbar::OnPower(Component *pSender)
{
	if(this->PowerPopup.IsOpen())
	{
		this->PowerPopup.Close();
	}
	else{
		this->PowerPopup.Open(this->Left() + this->Battery.Left() + this->Battery.Width(), this->Top());
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
