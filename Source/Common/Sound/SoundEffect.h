////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SOUND_SOUNDEFFECT_H_
#define _SOUND_SOUNDEFFECT_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    SoundEffect: a short sound, like for a game. It is kept in memory, and Play() returns at once. It can be played again before it has ended, then
        both are heard.

            SoundEffect Bang;
            Bang.LoadMemory(Resources::Explosion.Data(), Resources::Explosion.Size());	//See Imaging/Resource.h
            Bang.Play();

    Without the file, or with too many sounds, there is just nothing to hear.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "WaveFile.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class SoundEffect {
public:
	SoundEffect(void);
	~SoundEffect(void) { free(this->pSamples); }

	bool Load(const char *sPath);								//At most SOUND_MAX_BUFFER frames of it, 5 seconds.
	bool LoadMemory(const void *pData, uint uBytes);			//The same from a file in memory, like a Resource. It is copied.
	bool Load(const char *sApplicationName, const char *sFile);	//One of its files, see AppSettings.h.
	void Play(uint uVolume = SOUND_MAX_VOLUME) const;

private:
	//Not copied: two objects would free the same samples.
	SoundEffect(const SoundEffect &);
	SoundEffect &operator=(const SoundEffect &);

	bool Take(WaveFile *pWave);	//What is open there.
	short *pSamples;
	uint uFrames;

private:
	void *pReserved[2];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
