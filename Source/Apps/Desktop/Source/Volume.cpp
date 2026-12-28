////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DESKTOP_VOLUME_CPP_
#define _DESKTOP_VOLUME_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The volume on the taskbar, see Desktop.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/sprintf.H"
#include "Resources.h"
#include "Desktop.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FORM_WIDTH			256
#define FORM_HEIGHT			76
#define VOLUME_STEP			5

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

VolumeForm::VolumeForm(void)
{
	this->Level.SetRange(0, SOUND_MAX_VOLUME);
}

//Above this place of the taskbar.
void VolumeForm::Open(int iRight, int iBottom)
{
	this->Update();
	this->SetLocation(iRight - FORM_WIDTH, iBottom - FORM_HEIGHT);
	this->Show();
	this->Level.Focus();
}

//What it is now. Another application can change it too.
void VolumeForm::Update(void)
{
	SYSSOUNDSTATE State;
	Sound::GetState(&State);
	if(!this->Level.IsDragging())
	{
		this->Level.SetValue((int)State.uVolume);
	}
	this->Mute.SetChecked(State.bMuted);
	char sText[16];
	snprintf(sText, sizeof(sText), "%u%%", State.uVolume);
	this->Percent.SetText(sText);
}

void VolumeForm::OnPaint(Painter *pPainter)
{
	pPainter->FillRect(0, 0, this->iWidth, this->iHeight, COLOR_FACE);
	pPainter->DrawRect(0, 0, this->iWidth, this->iHeight, COLOR_FRAME);
}

bool VolumeForm::OnKeyDown(const KEYPRESS *pKey)
{
	if(pKey->uKey == KEY_ESCAPE)
	{
		this->Close();
		return true;
	}
	return Form::OnKeyDown(pKey);
}

//Somebody who moves the slider wants to hear something.
void VolumeForm::OnLevel(Component *pSender)
{
	Sound::SetVolume((uint)this->Level.Value(), false);
	this->Update();
	this->Changed.Raise(this);
}

void VolumeForm::OnMute(Component *pSender)
{
	SYSSOUNDSTATE State;
	Sound::GetState(&State);
	if((State.bMuted != 0) != this->Mute.Checked())
	{
		Sound::SetVolume(State.uVolume, this->Mute.Checked());
		this->Changed.Raise(this);
	}
}

void VolumeForm::OnDeactivated(Component *pSender)
{
	this->Close();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

VolumeButton::VolumeButton(void)
{
	this->uVolume = 0;
	this->bMuted = false;
	this->uSavedVolume = 0;
	this->bSavedMuted = false;
	this->SetText("Volume");
	this->SetIcon(this->StateIcon());
}

//As it was when it was saved.
void VolumeButton::Restore(void)
{
	SYSSOUNDSTATE State;
	Sound::GetState(&State);
	this->uSavedVolume = State.uVolume;
	this->bSavedMuted = State.bMuted != 0;
	DesktopFiles::Volume(&this->uSavedVolume, &this->bSavedMuted);
	Sound::SetVolume(this->uSavedVolume, this->bSavedMuted);
	this->Update();
}

bool VolumeButton::Update(void)
{
	SYSSOUNDSTATE State;
	Sound::GetState(&State);
	const bool bChanged = this->uVolume != State.uVolume || this->bMuted != (State.bMuted != 0);
	if(bChanged)
	{
		this->uVolume = State.uVolume;
		this->bMuted = State.bMuted != 0;
		this->SetIcon(this->StateIcon());
	}
	return bChanged;
}

//When it does not change any more: not for each step of the slider.
void VolumeButton::Check(void)
{
	if(!this->Update())
	{
		this->Save();
	}
}

void VolumeButton::Save(void)
{
	if(this->uVolume != this->uSavedVolume || this->bMuted != this->bSavedMuted)
	{
		(void)DesktopFiles::SaveVolume(this->uVolume, this->bMuted); //On a CD it can not be kept.
		this->uSavedVolume = this->uVolume;
		this->bSavedMuted = this->bMuted;
	}
}

bool VolumeButton::OnMouseWheel(const MOUSEEVENT *pMouse)
{
	const int iNew = (int)this->uVolume - pMouse->iWheel * VOLUME_STEP;
	Sound::SetVolume((iNew < 0) ? 0 : (iNew > (int)SOUND_MAX_VOLUME) ? SOUND_MAX_VOLUME : (uint)iNew, this->bMuted);
	this->Update();
	this->Changed.Raise(this);
	return true;
}

//A loudspeaker, with more waves when it is louder, or a cross.
const Image *VolumeButton::StateIcon(void)
{
	if(this->bMuted)
	{
		return Resources::VolumeMuted.GetImage();
	}
	switch((this->uVolume * 3 + SOUND_MAX_VOLUME - 1) / SOUND_MAX_VOLUME)	//The waves.
	{
		case 0: return Resources::Volume0.GetImage();
		case 1: return Resources::Volume1.GetImage();
		case 2: return Resources::Volume2.GetImage();
		default: return Resources::Volume3.GetImage();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
