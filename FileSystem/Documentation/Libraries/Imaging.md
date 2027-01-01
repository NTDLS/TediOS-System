# Imaging: pictures and icons

`Source/Common/Imaging` reads PNG, JPEG and BMP files into an `Image`, the icons of applications, and unpacks deflate data.
`Source/Common/ImageWriter` saves an `Image`. The Forms library uses Imaging, so an application with forms always names it:

```json
"linker": { "libraries": ["Forms", "Imaging"] }
```

| To display a picture | Use |
|---|---|
| In a form | [Picture](../Controls/Picture.md) |
| A large one, with scroll bars and zoom | [ImageBox](../Controls/ImageBox.md) |
| In a control of your own | [Painter::DrawImage()](../Forms/Painter.md#pictures) |
| On a button, or an item of a menu | `SetImage()` of [Button](../Controls/Button.md) and [MenuItem](../Controls/Menu.md) |

## Image

`Width()` x `Height()` pixels of `0xAARRGGBB`, a row at a time from the top. Alpha 255 is opaque and 0 is transparent. The colors are not
multiplied by the alpha, like in a PNG file.

```cpp
#include "Common/Application/API.h"
#include "Common/Imaging/Imaging.h"
#include "Common/ImageWriter/ImageWriter.h"
#include "Common/sprintf.H"

//Makes a picture gray, and saves it under another name.
extern "C" int ApplicationMain(void)
{
	Image Photo;
	if(!Photo.Load("C:\\Pictures\\Photo.png"))
	{
		printf("\n%s", Photo.ErrorText());
		return 1;
	}
	uint *pPixels = Photo.Pixels();
	for(int iPixel = 0; iPixel < Photo.Width() * Photo.Height(); iPixel++)
	{
		const uint uColor = pPixels[iPixel];
		const uint uGray = (((uColor >> 16) & 0xFF) * 3 + ((uColor >> 8) & 0xFF) * 6 + (uColor & 0xFF)) / 10;
		pPixels[iPixel] = ARGB(ARGB_ALPHA(uColor), uGray, uGray, uGray);
	}

	const char *sError;
	if(!ImageWriter::Save(&Photo, "C:\\Pictures\\Gray.png", &sError))
	{
		printf("\n%s", sError);
		return 1;
	}
	return 0;
}
```

| Member | What it does |
|---|---|
| `bool Load(const char *sPath)` | Reads a PNG, JPEG or BMP file. `false` if it failed, and the image is empty |
| `bool LoadMemory(const void *pData, uint uSize)` | The same from the bytes of a file, like one built into an application |
| `bool Create(int iWidth, int iHeight, uint uColor = 0)` | Makes one to draw on. 0 is transparent |
| `void Clear()`<br>`bool IsEmpty() const` | Frees the pixels |
| `int Width() const`<br>`int Height() const` | Its size |
| `uint *Pixels()`<br>`const uint *Pixels() const` | All pixels, `NULL` when it is empty |
| `uint GetPixel(int iX, int iY) const`<br>`void SetPixel(int iX, int iY, uint uColor)` | One pixel. 0, or nothing, outside of it |
| `uint Error() const`<br>`const char *ErrorText() const` | Why the last `Load()`, `LoadMemory()` or `Create()` failed |
| `static const char *Image::ErrorText(uint uError)` | A message for an error |

An `Image` owns its pixels and frees them when it is destroyed. It can not be copied: pass a pointer. After changing the pixels of an image that
a control displays, call `Invalidate()` of the control.

| Name | What it is |
|---|---|
| `ARGB(uAlpha, uRed, uGreen, uBlue)` | Makes a color |
| `ARGB_ALPHA(uColor)` | Its alpha |
| `ARGB_OPAQUE(uRgb)` | A color `0x00RRGGBB` as an opaque pixel. One of the theme is `ARGB_OPAQUE(Theme::Color(COLOR_SELECT))` |
| `IMAGE_MAX_SIZE` | 16384, the most pixels on a side |
| `IMAGE_MAX_PIXELS` | 16 M, the most pixels in all. That is 64 MB |
| `IMAGE_MAX_FILE` | 64 MB, the largest file |

## Errors

| Error | Value | Meaning |
|---|---|---|
| `IMAGE_OK` | 0 | It worked |
| `IMAGE_ERROR_FILE` | 1 | The file could not be opened or read |
| `IMAGE_ERROR_FORMAT` | 2 | It is not a PNG, JPEG or BMP file |
| `IMAGE_ERROR_DAMAGED` | 3 | It is one, but something in it is wrong or missing |
| `IMAGE_ERROR_UNSUPPORTED` | 4 | It uses something that is not read |
| `IMAGE_ERROR_SIZE` | 5 | It has no pixels, or too many |
| `IMAGE_ERROR_MEMORY` | 6 | There is not enough memory |

## Formats

`Load()` looks at the contents of the file, and not at its name.

**PNG**: every standard kind. Gray, gray with alpha, a palette, RGB and RGBA, 1 to 16 bits per sample, interlaced or not, and transparency from
`tRNS`. 16 bits are cut to 8. The checksums are checked. Chunks that only add something, like gamma, color profiles and text, are skipped,
so colors are taken as they are. A 640 x 480 RGBA picture takes about 60 ms.

**BMP**: 1, 4 and 8 bits with a palette, and 16, 24 and 32 bits, also with masks and alpha, from the bottom up or the top down. Not the
compressed ones (RLE).

**JPEG**: baseline, extended and progressive ones with 8 bits, in color, gray or CMYK. The orientation that a camera writes into the file is applied. Not those
with arithmetic coding, lossless ones or with 12 bits. A file that was cut off displays what is there. A 4000 x 3000 photo takes about 0.2 seconds on a
fast processor. Writing JPEG is not there: applications with [Newlib](Newlib.md) have [libjpeg-turbo](Graphics.md).

There is no GIF. `IsPNG()`, `DecodePNG()`, `IsJPG()`, `DecodeJPG()`, `IsBMP()` and `DecodeBMP()` are the readers themselves. `Load()` calls them.

PNG and BMP were checked against files of every kind with known pixels, also from .NET and Pillow, and against damaged files, and fuzzed with
AddressSanitizer.
JPEG was compared with Pillow on 368 pictures, never more than 2 of 255 apart, and given 1500 damaged files.

## Saving

| Function | What it does |
|---|---|
| `bool ImageWriter::Save(const Image *pImage, const char *sPath, const char **sError)` | Saves it. The path must be complete. `false` with the reason in `sError` |
| `byte *ImageWriter::MakePNG(const Image *pImage, uint *pBytes, const char **sError)` | The bytes of a PNG file, to send them. Release them with `free()`. `NULL` with the reason in `sError` |
| `bool ImageWriter::CanSave(const char *sPath)` | The name ends in `.png` or `.bmp` |

The extension says which kind it is. PNG files are RGB, or RGBA when something is transparent. BMP files have 24 bits and no alpha: what is
transparent gets mixed with white. The file is written under another name first, so the old one stays when the disk is full.

It is a library of its own because it needs zlib, which only a few applications use: name `Imaging ImageWriter Zip Zlib`, with `Forms` in front if
the application has forms.

`OUTPUT_SIZE` (32768) in `ImageWriter.cpp` is how much is written at once, and `PNG_FILTERS` (5) how many filters it tries for each row.

## The icon package

An application has [its own copy](../Guide/Resources.md#the-icons-of-a-project) of the icons that it uses, compiled into it, and no library looks for
icons anywhere else. `System\Icons` is only a directory of pictures to choose from, in 16 and 32 pixels: files like `Folder_16.png` and
`Folder_32.png`. A [shortcut](../Guide/Desktop.md#shortcuts) or [Associations.yaml](Associations.md#the-icons-of-files) can name them by their path,
and `ApplicationIcon::GetNamed()` reads what such a file names. To use one in an application, copy it to the `Icons` of the project.

To see which there are, look in `FileSystem\System\Icons` of the source. To add one, put both sizes there, named `Name_16.png` and
`Name_32.png`. The next build puts them on the disks.

## Resources

`Resource` is a file that was compiled into the application. [Resources](../Guide/Resources.md) says how it gets there.

| Member | What it does |
|---|---|
| `const byte *Data() const`<br>`uint Size() const` | The bytes of the file |
| `const char *Text() const` | The same as text. There is always a 0 after the last byte |
| `Image *GetImage()` | The picture in it, `NULL` if it is none. Read once and kept until the process exits. All callers get the same `Image`: do not change or delete it |
| `const byte *pData`<br>`uint uSize`<br>`Image *pImage`<br>`bool bNoImage` | For the code that Visual Dev makes. Applications use the functions |

## The icon of an application

An application can have an [icon in its own file](../Guide/Resources.md#the-icon-of-the-application). `ApplicationIcon` reads it without starting the application:

| Function | What it does |
|---|---|
| `bool ApplicationIcon::Load(const char *sPath, int iSize, Image *pOut)` | The icon in `iSize` pixels, made smaller from the next larger one if that size is not there. `false` if the application has none. A PNG file is an icon itself |
| `const Image *ApplicationIcon::Get(const char *sPath, int iSize)` | The same for lists: it is only read again when the file has changed. `NULL` if there is none. Do not change or delete it |
| `const Image *ApplicationIcon::GetNamed(const char *sSmall, const char *sLarge, const char *sNamedIn, int iSize)` | The PNG files that the file `sNamedIn` names, the one that is best for `iSize`. `sLarge` is `""` for none. A path that starts with `\` is on the disk of `sNamedIn` |

In the file it is the section `.tightos.icon` (`APPLICATIONICON_SECTION`), which is not loaded into memory with the application. It has a PNG file for each size, each after
its size in bytes as a `uint`. Each of them starts at a multiple of 8 (`APPLICATIONICON_ALIGNMENT`).

## Inflate

`Inflate.h` unpacks deflate data, which PNG uses. The output does not grow: give it as much room as the result can need. Zip files use
[zlib](Zip.md#zlib) instead, which unpacks in pieces.

| Function | What it does |
|---|---|
| `uint Inflate(const byte *pIn, uint uInSize, byte *pOut, uint uOutSize, uint *pWritten)` | Raw deflate data (RFC 1951) |
| `uint ZlibInflate(const byte *pIn, uint uInSize, byte *pOut, uint uOutSize, uint *pWritten)` | The same in the zlib format (RFC 1950), and checks the checksum |
| `uint Adler32(uint uAdler, const byte *pData, uint uSize)` | The checksum of the zlib format. Start with 1 |

| Result | Value | Meaning |
|---|---|---|
| `INFLATE_OK` | 0 | It worked |
| `INFLATE_DAMAGED` | 1 | It is not deflate data, or the checksum is wrong |
| `INFLATE_TOO_SMALL` | 2 | The result needs more room |
| `INFLATE_TRUNCATED` | 3 | The input ends too early |
| `INFLATE_NO_MEMORY` | 4 | |
