# SHA1 and CRC-32

## SHA1

`Source/Common/SHA1`. Name `SHA1` in the [project](../Guide/Building.md#the-project-of-an-application).

```cpp
#include "Common/Application/API.h"
#include "Common/SHA1/SHA1.h"
#include "Common/STDLib.H"
#include "Common/sprintf.H"

extern "C" int ApplicationMain(void)
{
	//A short text.
	const unsigned char sText[] = "abc";
	unsigned char sHash[41];
	SimpleSHA1(sText, strlen((const char *)sText), sHash);
	printf("\n%s", sHash);							//A9993E36...

	//A file, in pieces.
	File In("C:\\KERNEL.BIN", FILE_READ);
	byte uBuffer[4096];
	uint uBytes;
	SHA1_CTX Context;
	SHA1Init(&Context);
	while(In.IsOpen() && (uBytes = In.Read(uBuffer, sizeof(uBuffer))) != 0 && uBytes != FILE_ERROR)
	{
		SHA1Update(&Context, uBuffer, uBytes);
	}
	unsigned char uDigest[20];
	SHA1Final(uDigest, &Context);
	ToString(uDigest, sHash);
	printf("\n%s", sHash);
	return 0;
}
```

| Function | What it does |
|---|---|
| `void SimpleSHA1(const unsigned char *sInput, int iInputLength, unsigned char *sOutHash)` | The hash as text. `sOutHash` needs 41 characters |
| `void SHA1Init(SHA1_CTX* context)`<br>`void SHA1Update(SHA1_CTX* context, const unsigned char* data, uint len)`<br>`void SHA1Final(unsigned char digest[20], SHA1_CTX* context)` | The hash of data in pieces, 20 bytes |
| `void ToString(unsigned char *sDigest, unsigned char *sOut)` | The 20 bytes as 40 hexadecimal digits |
| `void SHA1Transform(uint state[5], const unsigned char buffer[64])` | One block of 64 bytes, for the library itself and `hashcol` |
| Member of `SHA1_CTX`, for the library itself | Meaning |
|---|---|
| `uint state[5]` | The hash until now |
| `uint count[2]` | How many bits there were |
| `unsigned char buffer[64]` | What waits until a block is full |

The data is only read, never changed.

SHA1 is not safe against someone who makes two files with the same hash on purpose. It is fine to check that a file arrived whole.

## CRC-32

`Source/Common/Crc32.h`. Every application has it, nothing has to be named.

| Function | What it does |
|---|---|
| `uint Crc32(uint uCrc, const byte *pData, uint uSize)` | The checksum of these bytes, going on from `uCrc` |

The checksum of PNG pictures and zip files. Start with 0, and pass the result again to go on with more data:

```cpp
uint uCrc = Crc32(0, pFirst, uFirstSize);
uCrc = Crc32(uCrc, pSecond, uSecondSize);
```
