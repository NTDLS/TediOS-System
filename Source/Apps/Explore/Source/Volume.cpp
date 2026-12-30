////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DESKTOP_VOLUME_CPP_
#define _DESKTOP_VOLUME_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The volume of the system, see Desktop.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Resources.h"
#include "Desktop.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define VOLUME_STEP			5

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

VolumeSetting::VolumeSetting(void)
{
	this->uVolume = 0;
	this->bMuted = false;
	this->uSavedVolume = 0;
	this->bSavedMuted = false;
}

//As it was when it was saved.
void VolumeSetting::Restore(void)
{
	SYSSOUNDSTATE State;
	Sound::GetState(&State);
	this->uSavedVolume = State.uVolume;
	this->bSavedMuted = State.bMuted != 0;
	DesktopFiles::Volume(&this->uSavedVolume, &this->bSavedMuted);
	Sound::SetVolume(this->uSavedVolume, this->bSavedMuted);
	(void)this->Read();
}

bool VolumeSetting::Read(void)
{
	SYSSOUNDSTATE State;
	Sound::GetState(&State);
	const bool bChanged = this->uVolume != State.uVolume || this->bMuted != (State.bMuted != 0);
	this->uVolume = State.uVolume;
	this->bMuted = State.bMuted != 0;
	return bChanged;
}

//When it does not change any more: not for each step of the slider.
void VolumeSetting::Check(void)
{
	if(!this->Read())
	{
		this->Save();
	}
}

void VolumeSetting::Save(void)
{
	(void)this->Read();
	if(this->uVolume != this->uSavedVolume || this->bMuted != this->bSavedMuted)
	{
		(void)DesktopFiles::SaveVolume(this->uVolume, this->bMuted); //On a CD it can not be kept.
		this->uSavedVolume = this->uVolume;
		this->bSavedMuted = this->bMuted;
	}
}

void VolumeSetting::Step(int iSteps)
{
	(void)this->Read();
	const int iNew = (int)this->uVolume + iSteps * VOLUME_STEP;
	Sound::SetVolume((iNew < 0) ? 0 : (iNew > (int)SOUND_MAX_VOLUME) ? SOUND_MAX_VOLUME : (uint)iNew, this->bMuted);
}

void VolumeSetting::ToggleMute(void)
{
	(void)this->Read();
	Sound::SetVolume(this->uVolume, !this->bMuted);
}

//A card with a driver, or a PC that listens through rdpserv.
bool VolumeSetting::Present(const SYSSOUNDSTATE *pState)
{
	return pState->sCard[0] || pState->uListener;
}

//A loudspeaker, with more waves when it is louder, or a cross.
const Image *VolumeSetting::Icon(const SYSSOUNDSTATE *pState)
{
	if(pState->bMuted)
	{
		return Resources::VolumeMuted.GetImage();
	}
	switch((pState->uVolume * 3 + SOUND_MAX_VOLUME - 1) / SOUND_MAX_VOLUME)	//The waves.
	{
		case 0: return Resources::Volume0.GetImage();
		case 1: return Resources::Volume1.GetImage();
		case 2: return Resources::Volume2.GetImage();
		default: return Resources::Volume3.GetImage();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
