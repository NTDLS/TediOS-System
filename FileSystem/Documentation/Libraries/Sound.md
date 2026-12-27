# Sound

WAV files, on top of [`SoundStream`](../API/Sound.md). Name `Sound` in the [project](../Guide/Building.md#the-project-of-an-application).

## SoundEffect

`Sound/SoundEffect.h`. A short sound that is read once and played often, like in a game. `Play()` does not wait, and the same sound can play several times at once.

```cpp
#include "Common/Application/API.h"
#include "Common/Sound/SoundEffect.h"

extern "C" int ApplicationMain(void)
{
	SoundEffect Won;
	Won.Load("Minesweeper", "Won.wav");		//Apps\Minesweeper\Won.wav
	Won.Play();
	Sleep(2000);							//It ends with the application.
	return 0;
}
```

| Function | What it does |
|---|---|
| `bool Load(const char *sApplicationName, const char *sFile)` | [A file of the application](../API/Settings.md#where-the-files-are) |
| `bool Load(const char *sPath)` | A complete path. `false` if it can not be read. Of a long file, only the first 5 seconds are taken |
| `bool LoadMemory(const void *pData, uint uBytes)` | The bytes of a WAV file, like those of a [resource](../Guide/Resources.md). They are copied |
| `void Play(uint uVolume = SOUND_MAX_VOLUME) const` | 0 to 100, 100 by default. Without a file, or with too many sounds, there is just nothing to hear |

A game does not have to check anything: without its files it is silent.

## WaveFile

`Sound/WaveFile.h`. Reads a WAV file of any length a piece at a time, as `SoundStream` needs it: any number of samples in a second becomes 44,100, and
one channel becomes two.

```cpp
#include "Common/Application/API.h"
#include "Common/Sound/WaveFile.h"

extern "C" int ApplicationMain(void)
{
	WaveFile Wave;
	SoundStream Stream;
	short Samples[1024 * SOUND_CHANNELS];
	uint uFrames;
	if(!Wave.Open("C:\\Apps\\Minesweeper\\Won.wav") || !Stream.Open())
	{
		return 1;
	}
	while((uFrames = Wave.Read(Samples, 1024)) != 0 && Stream.Write(Samples, uFrames)) { }
	Stream.Finish();
	return 0;
}
```

| Function | What it does |
|---|---|
| `bool Open(const char *sPath)` | A complete path. `false`: `ErrorText()` says why |
| `bool OpenMemory(const void *pData, uint uBytes)` | The same with the bytes of a WAV file, like those of a [resource](../Guide/Resources.md). They are not copied: they have to stay until `Close()` |
| `const char *ErrorText() const` | Why the last `Open()` or `OpenMemory()` failed |
| `uint Read(short *pOut, uint uFrames)` | The next frames. Fewer only at the end, then 0 |
| `bool Seek(uint uFrame)`<br>`uint Position() const`<br>`uint Frames() const` | The place, and how many there are, as they are played |
| `uint Rate() const`<br>`uint Channels() const`<br>`uint Bits() const` | What is in the file |
| `void Close()` | The destructor does it too |

It knows samples of 8, 16, 24 and 32 bits, and 32 bits with a floating point. Compressed files are not supported, and neither are MP3 files.
