////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DESKTOP_CONTROLCENTER_CPP_
#define _DESKTOP_CONTROLCENTER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The control center and its button on the taskbar, see Desktop.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/sprintf.H"
#include "Resources.h"
#include "Desktop.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ICON_STEP			26		//From one icon of the button to the next.
#define BUTTON_MARGIN		5

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

StatusButton::StatusButton(void)
{
	memset(&this->Power, 0, sizeof(this->Power));
	memset(&this->Sound, 0, sizeof(this->Sound));
	memset(this->pShown, 0, sizeof(this->pShown));
	this->uShown = 0;
	this->SetText("Control center");
	(void)this->Update();
}

uint StatusButton::Icons(const Image **pOut)
{
	uint uCount = 0;
	pOut[uCount++] = this->Network.Icon();
	if(VolumeSetting::Present(&this->Sound))
	{
		pOut[uCount++] = VolumeSetting::Icon(&this->Sound);
	}
	if(this->Power.uFlags & POWER_BATTERY)
	{
		pOut[uCount++] = PowerView::Icon(&this->Power);
	}
	return uCount;
}

bool StatusButton::Update(void)
{
	this->Network.Read();
	::Sound::GetState(&this->Sound);
	(void)PowerStatus::GetInfo(&this->Power);
	const Image *pIcons[3] = { NULL, NULL, NULL };
	const uint uCount = this->Icons(pIcons);
	const bool bWider = uCount != this->uShown;
	if(bWider || pIcons[0] != this->pShown[0] || pIcons[1] != this->pShown[1] || pIcons[2] != this->pShown[2])
	{
		memcpy(this->pShown, pIcons, sizeof(pIcons));
		this->uShown = uCount;
		this->Invalidate();
	}
	return bWider;
}

int StatusButton::NeededWidth(void)
{
	return (int)this->uShown * ICON_STEP + 2 * BUTTON_MARGIN;
}

void StatusButton::OnPaint(Painter *pPainter)
{
	const bool bHot = this->IsMouseOver();
	pPainter->FillRect(0, 0, this->iWidth, this->iHeight, this->IsPressed() ? COLOR_TASKBAR_PRESSED : bHot ? COLOR_TASKBAR_HOT : COLOR_TASKBAR);
	for(uint uIcon = 0; uIcon < this->uShown; uIcon++)
	{
		const Image *pIcon = this->pShown[uIcon];
		pPainter->DrawImage(BUTTON_MARGIN + (int)uIcon * ICON_STEP + (ICON_STEP - pIcon->Width()) / 2, (this->iHeight - pIcon->Height()) / 2,
			pIcon);
	}
}

void StatusButton::OnMouseDown(const MOUSEEVENT *pMouse)
{
	this->Invalidate();
}

//Over the whole button, not only over the loudspeaker.
bool StatusButton::OnMouseWheel(const MOUSEEVENT *pMouse)
{
	this->Volume.Step(-pMouse->iWheel);
	if(this->Update())
	{
		this->Invalidate();
	}
	this->Changed.Raise(this);
	return true;
}

ContextMenu *StatusButton::ClickMenu(void)
{
	this->MenuWanted.Raise(this);
	return Button::ClickMenu();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

QuickTile::QuickTile(void)
{
	this->pIcon = NULL;
	this->bOn = false;
}

void QuickTile::Set(const Image *pIcon, bool bOn)
{
	if(pIcon != this->pIcon || bOn != this->bOn)
	{
		this->pIcon = pIcon;
		this->bOn = bOn;
		this->Invalidate();
	}
}

//Without an icon it shows its text.
void QuickTile::OnPaint(Painter *pPainter)
{
	const Rect rArea(0, 0, this->iWidth, this->iHeight);
	const bool bHot = this->IsMouseOver();
	pPainter->FillRect(rArea, COLOR_TASKBAR);
	if(this->bOn || bHot || this->IsPressed())
	{
		pPainter->FillRoundRect(rArea, 5, this->bOn ? COLOR_SELECT : this->IsPressed() ? COLOR_TASKBAR_PRESSED : COLOR_TASKBAR_HOT);
	}
	if(this->bOn ? bHot : !bHot)
	{
		pPainter->DrawRoundRect(rArea, 5, this->bOn ? COLOR_TASKBAR_TEXT : COLOR_TASKBAR_LINE);
	}
	if(this->pIcon)
	{
		pPainter->DrawImage((this->iWidth - this->pIcon->Width()) / 2, (this->iHeight - this->pIcon->Height()) / 2, this->pIcon);
	}
	else{
		pPainter->DrawTextAligned(rArea, this->Text(), COLOR_TASKBAR_TEXT, TEXTALIGN_CENTER);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Of the taskbar.

//A click on the taskbar does not take the keys from the form, so a second click finds it open.
void Taskbar::OnStatus(Component *pSender)
{
	if(this->Center.IsOpen())
	{
		this->Center.Close();
	}
	else{
		this->Center.Open(this->Left() + this->Status.Left() + this->Status.Width(), this->Top());
	}
}

void Taskbar::OnStatusChanged(Component *pSender)
{
	this->UpdateStatus();
}

void Taskbar::UpdateStatus(void)
{
	if(this->Status.Update())
	{
		this->PlaceRight();
		this->PlaceButtons();
	}
	if(this->Center.IsOpen())
	{
		this->Center.Update();
	}
}

//The battery appears when the system has found it, a moment after it has started.
void Taskbar::OnPowerChanged(void)
{
	this->UpdateStatus();
}

//The details of the network in use.
void Taskbar::OnStatusDetails(Component *pSender)
{
	this->NetworkPopup.Open(this->Left() + this->Status.Left() + this->Status.Width(), this->Top());
}

void Taskbar::OnStatusMute(Component *pSender)
{
	this->Status.Volume.ToggleMute();
	this->UpdateStatus();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
