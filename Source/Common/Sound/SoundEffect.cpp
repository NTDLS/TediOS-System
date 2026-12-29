////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SOUND_SOUNDEFFECT_CPP_
#define _SOUND_SOUNDEFFECT_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of SoundEffect.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "SoundEffect.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SoundEffect::Take(WaveFile *pWave)
{
	free(this->pSamples);
	this->pSamples = NULL;
	this->uFrames = 0;
	if(!pWave->Frames())
	{
		return false;
	}
	const uint uWanted = (pWave->Frames() > SOUND_MAX_BUFFER) ? SOUND_MAX_BUFFER : pWave->Frames();
	this->pSamples = (short *)malloc(uWanted * SOUND_FRAME_BYTES);
	this->uFrames = this->pSamples ? pWave->Read(this->pSamples, uWanted) : 0;
	return this->uFrames > 0;
}

//When it fails, there are no frames: then the old sound is gone too.
bool SoundEffect::Load(const char *sPath)
{
	WaveFile Wave;
	(void)Wave.Open(sPath);
	return this->Take(&Wave);
}

bool SoundEffect::LoadMemory(const void *pData, uint uBytes)
{
	WaveFile Wave;
	(void)Wave.OpenMemory(pData, uBytes);
	return this->Take(&Wave);
}

bool SoundEffect::Load(const char *sApplicationName, const char *sFile)
{
	char sPath[APPLICATION_MAX_PATH];
	AppSettings::GetPath(sApplicationName, sFile, sPath);
	return this->Load(sPath);
}

void SoundEffect::Play(uint uVolume) const
{
	SoundStream Stream;
	if(this->uFrames && Stream.OpenFrames(this->uFrames))
	{
		Stream.SetVolume(uVolume);
		Stream.TryWrite(this->pSamples, this->uFrames);
		Stream.CloseLater();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Not in the class, so that applications do not have a copy of it: a later version can have more members to set.
SoundEffect::SoundEffect(void) : pSamples(NULL), uFrames(0)
{
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
